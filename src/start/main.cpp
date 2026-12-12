// START GATE firmware.
//
// Timestamps the moment its beam is broken and sends that time to the finish
// gate over ESP-NOW. Answers the finish gate's pings so the finish gate can
// work out the difference between the two clocks. Beeps when the finish gate
// arms for the next runner.
//
// Status LED:  blue blinking = looking for the finish gate
//              green         = ready for the next runner
//              white (dim)   = connected, waiting (run in progress / result showing)
//              red           = beam broken or sensor not lined up with reflector
#include <Arduino.h>
#include <WiFi.h>
#include <esp_timer.h>
#include <esp_wifi.h>

#include "Config.h"
#include "Hardware.h"
#include "Protocol.h"

static BeamSensor sensor;
static Buzzer buzzer;
static StatusLed led;

static uint8_t finishMac[6];
static bool haveFinish = false;
static uint64_t lastPingUs = 0;
static bool armed = false;
static bool sensorInvert = false;

static uint8_t channel = AP_CHANNEL;
static uint32_t channelSince = 0;

// The break we're still trying to deliver.
static uint32_t breakId;
static bool breakPending = false;
static uint64_t breakAt = 0;
static uint32_t breakLastSendMs = 0;

static void setChannel(uint8_t ch) {
  channel = ch;
  esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE);
  channelSince = millis();
}

static void handlePacket(const RxPacket& p) {
  const uint8_t type = ((const MsgHeader*)p.data)->type;

  if (type == MSG_PING && validMsg(p.data, p.len, MSG_PING, sizeof(PingMsg))) {
    const PingMsg* ping = (const PingMsg*)p.data;
    if (!haveFinish || memcmp(finishMac, p.mac, 6) != 0) {
      memcpy(finishMac, p.mac, 6);
      Radio::addPeer(finishMac);
      Serial.printf("Linked to finish gate on channel %u\n", channel);
    }
    haveFinish = true;
    lastPingUs = p.at;
    if (ping->armed && !armed) buzzer.play(Beep::Ready);
    armed = ping->armed;
    if ((bool)ping->sensorInvert != sensorInvert) {
      sensorInvert = ping->sensorInvert;
      sensor.setInvert(sensorInvert);
    }
    PongMsg pong = {};
    pong.h = {LINK_MAGIC, MSG_PONG};
    pong.t1 = ping->t1;
    pong.t2 = p.at;
    uint64_t now = esp_timer_get_time();
    pong.broken = sensor.broken();
    pong.blocked = sensor.blocked(now);
    Radio::send(finishMac, &pong, sizeof(pong));
  } else if (type == MSG_BREAK_ACK && validMsg(p.data, p.len, MSG_BREAK_ACK, sizeof(BreakAckMsg))) {
    if (((const BreakAckMsg*)p.data)->id == breakId) breakPending = false;
  } else if (type == MSG_SIM && validMsg(p.data, p.len, MSG_SIM, sizeof(SimMsg))) {
    Serial.println("Phone: simulated start");
    sensor.simulate(p.at);
  }
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\nSprint timer: START gate");
  buzzer.begin(PIN_BUZZER);
  led.set(0, 0, 40, true);
  led.update();
  sensor.begin(PIN_SENSOR, sensorInvert);

  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  setChannel(AP_CHANNEL);
  if (!Radio::begin(false)) Serial.println("ESP-NOW failed to start");
  breakId = esp_random();
}

void loop() {
  uint64_t now = esp_timer_get_time();

  RxPacket p;
  while (Radio::receive(&p)) handlePacket(p);

  bool linked = haveFinish && now - lastPingUs < (uint64_t)LINK_TIMEOUT_MS * 1000;
  if (!linked) {
    armed = false;
    // Search the channels for the finish gate's pings. Its hotspot is on
    // channel 1, but it moves when the finish gate joins home Wi-Fi.
    if (millis() - channelSince > 700) setChannel(channel % 13 + 1);
  }

  uint64_t t;
  if (sensor.poll(now, &t)) {
    Serial.printf("Start beam broken at %llu us\n", (unsigned long long)t);
    breakId++;
    breakAt = t;
    breakPending = true;
    breakLastSendMs = 0;
  }

  // Send the break until the finish gate acknowledges it (give up after 3 s).
  if (breakPending) {
    if (now - breakAt > 3000000ULL) {
      breakPending = false;
    } else if (linked && (breakLastSendMs == 0 || millis() - breakLastSendMs >= 30)) {
      BreakMsg m = {};
      m.h = {LINK_MAGIC, MSG_BREAK};
      m.id = breakId;
      m.t = breakAt;
      Radio::send(finishMac, &m, sizeof(m));
      breakLastSendMs = millis();
    }
  }

  if (!linked) led.set(0, 0, 40, true);
  else if (sensor.broken()) led.set(60, 0, 0);
  else if (armed) led.set(0, 60, 0);
  else led.set(15, 15, 15);
  led.update();
  buzzer.update();
}
