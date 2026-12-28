#include "Hardware.h"

#include <WiFi.h>
#include <driver/gpio.h>
#include <esp_now.h>
#include <esp_timer.h>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

// ---------------------------------------------------------------- BeamSensor

namespace {
struct Edge {
  uint64_t t;
  uint8_t level;
};
const int kEdges = 64;
Edge edges[kEdges];
volatile int edgeHead = 0, edgeTail = 0;
portMUX_TYPE edgeMux = portMUX_INITIALIZER_UNLOCKED;
gpio_num_t sensorGpio;

void IRAM_ATTR onSensorEdge() {
  uint64_t t = esp_timer_get_time();
  int level = gpio_get_level(sensorGpio);
  portENTER_CRITICAL_ISR(&edgeMux);
  int next = (edgeHead + 1) % kEdges;
  if (next != edgeTail) {
    edges[edgeHead].t = t;
    edges[edgeHead].level = (uint8_t)level;
    edgeHead = next;
  }
  portEXIT_CRITICAL_ISR(&edgeMux);
}
}  // namespace

void BeamSensor::begin(uint8_t pin, bool invert) {
  pin_ = pin;
  invert_ = invert;
  sensorGpio = (gpio_num_t)pin;
  pinMode(pin, INPUT_PULLUP);
  pinMode(PIN_BOOT_BUTTON, INPUT_PULLUP);
  filter_.onEdge(levelIsBroken(digitalRead(pin)), esp_timer_get_time());
  attachInterrupt(digitalPinToInterrupt(pin), onSensorEdge, CHANGE);
}

void BeamSensor::setInvert(bool invert) {
  if (invert == invert_) return;
  invert_ = invert;
  filter_.onEdge(levelIsBroken(digitalRead(pin_)), esp_timer_get_time());
}

bool BeamSensor::poll(uint64_t now, uint64_t* breakAt, bool* simulated) {
  for (;;) {
    Edge e;
    portENTER_CRITICAL(&edgeMux);
    bool have = edgeTail != edgeHead;
    if (have) {
      e = edges[edgeTail];
      edgeTail = (edgeTail + 1) % kEdges;
    }
    portEXIT_CRITICAL(&edgeMux);
    if (!have) break;
    filter_.onEdge(levelIsBroken(e.level), e.t);
  }

  // BOOT button: a press is a simulated beam break (debounced).
  bool down = digitalRead(PIN_BOOT_BUTTON) == LOW;
  uint32_t ms = millis();
  if (down != buttonDown_ && ms - buttonChangedMs_ > 30) {
    buttonDown_ = down;
    buttonChangedMs_ = ms;
    if (down) {
      Serial.println("BOOT button: simulated beam break");
      filter_.inject(now);
    }
  }
  return filter_.poll(now, breakAt, simulated);
}

// ---------------------------------------------------------------- Buzzer

namespace {
const uint16_t kReady[] = {80, 0};
const uint16_t kFinish[] = {350, 0};
const uint16_t kPB[] = {90, 70, 90, 70, 300, 0};
const uint16_t kError[] = {500, 150, 500, 0};
}  // namespace

void Buzzer::begin(uint8_t pin) {
  pin_ = pin;
  // The module sounds when its I/O pin is low. Pull it up first so it stays
  // quiet, then switch to an output driven high (silent).
  pinMode(pin, INPUT_PULLUP);
  pinMode(pin, OUTPUT);
  set(false);
}

void Buzzer::play(Beep b) {
  switch (b) {
    case Beep::Ready: pattern_ = kReady; break;
    case Beep::Finish: pattern_ = kFinish; break;
    case Beep::PB: pattern_ = kPB; break;
    case Beep::Error: pattern_ = kError; break;
  }
  step_ = 0;
  stepAt_ = millis();
  set(true);
}

void Buzzer::update() {
  if (!pattern_) return;
  if (millis() - stepAt_ < pattern_[step_]) return;
  step_++;
  stepAt_ = millis();
  if (pattern_[step_] == 0) {
    pattern_ = nullptr;
    set(false);
    return;
  }
  set(step_ % 2 == 0);  // even steps sound, odd steps are gaps
}

// ---------------------------------------------------------------- StatusLed

void StatusLed::set(uint8_t r, uint8_t g, uint8_t b, bool blink) {
  if (r == r_ && g == g_ && b == b_ && blink == blink_) return;
  r_ = r;
  g_ = g;
  b_ = b;
  blink_ = blink;
  lit_ = true;
  dirty_ = true;
}

void StatusLed::update() {
  uint32_t ms = millis();
  if (blink_ && ms - lastToggle_ > 300) {
    lastToggle_ = ms;
    lit_ = !lit_;
    dirty_ = true;
  }
  if (!dirty_) return;
  dirty_ = false;
  if (lit_) rgbLedWrite(PIN_RGB_LED, r_, g_, b_);
  else rgbLedWrite(PIN_RGB_LED, 0, 0, 0);
}

// ---------------------------------------------------------------- Radio

namespace {
QueueHandle_t rxQueue;
wifi_interface_t radioIf;
const uint8_t kBroadcast[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

void onReceive(const esp_now_recv_info_t* info, const uint8_t* data, int len) {
  RxPacket p;
  p.at = esp_timer_get_time();  // as early as possible: used for clock sync
  if (len < (int)sizeof(MsgHeader) || len > (int)sizeof(p.data)) return;
  if (((const MsgHeader*)data)->magic != LINK_MAGIC) return;
  memcpy(p.mac, info->src_addr, 6);
  p.len = (uint8_t)len;
  memcpy(p.data, data, len);
  xQueueSend(rxQueue, &p, 0);
}
}  // namespace

namespace Radio {

bool begin(bool apInterface) {
  radioIf = apInterface ? WIFI_IF_AP : WIFI_IF_STA;
  rxQueue = xQueueCreate(16, sizeof(RxPacket));
  esp_wifi_set_ps(WIFI_PS_NONE);  // no power saving: keeps radio delay low and steady
  if (esp_now_init() != ESP_OK) return false;
  esp_now_register_recv_cb(onReceive);
  addPeer(kBroadcast);
  return true;
}

bool receive(RxPacket* out) { return xQueueReceive(rxQueue, out, 0) == pdTRUE; }

void addPeer(const uint8_t* mac) {
  if (esp_now_is_peer_exist(mac)) return;
  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, mac, 6);
  peer.channel = 0;  // follow whatever channel the radio is on
  peer.ifidx = radioIf;
  peer.encrypt = false;
  esp_now_add_peer(&peer);
}

bool send(const uint8_t* mac, const void* data, size_t len) {
  return esp_now_send(mac ? mac : kBroadcast, (const uint8_t*)data, len) == ESP_OK;
}

}  // namespace Radio
