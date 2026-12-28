// FINISH GATE firmware: the "brain" of the system.
//
// * Runs the "SprintTimer" Wi-Fi hotspot and serves the phone app at http://192.168.4.1
// * Times runs: start time from the start gate (converted to this clock), finish
//   time from its own beam
// * Shows times on the LED matrix and beeps; stores every run in flash
// * At home, joins your Wi-Fi and uploads new runs to Google Sheets
//
// Status LED:  blue blinking = start gate not connected
//              green         = ready for the next runner
//              white (dim)   = no session / run in progress / result showing
//              red           = this gate's beam broken / misaligned
//              purple        = syncing to Google Sheets
#include <Arduino.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <HTTPClient.h>
#include <LittleFS.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_timer.h>
#include <time.h>

#include <deque>
#include <mutex>

#include "Brain.h"
#include "ClockSync.h"
#include "Config.h"
#include "Display.h"
#include "FsStorage.h"
#include "Hardware.h"
#include "Protocol.h"
#include "web_index.h"  // generated from web/index.html by tools/embed_web.py

static BeamSensor sensor;
static Buzzer buzzer;
static StatusLed led;
static Display display;
static FsStorage storage;
static ClockSync clockSync;
static AsyncWebServer server(80);
static AsyncWebSocket ws("/ws");

// The Brain is used from loop() and from the web server's task (CSV
// download), so it is guarded by a lock.
static std::recursive_mutex brainLock;

// Messages from phones, handled in loop().
static std::mutex inboxLock;
static std::deque<std::pair<uint32_t, std::string>> inbox;

static uint8_t startMac[6];
static bool haveStart = false;
static uint64_t lastPongUs = 0;
static GateStatus startStatus;
static uint32_t lastBreakId = 0;
static bool haveBreakId = false;
static uint32_t lastPingMs = 0;
static DisplayInfo startPanel;  // what the start gate's panel should show
static bool pingNow = false;    // it changed: don't wait for the next ping
static uint32_t lastGatesMs = 0;
static bool syncRequested = false;
static bool syncing = false;

class Host : public BrainHost {
 public:
  void broadcast(const std::string& msg) override { ws.textAll(msg.c_str(), msg.size()); }
  void beep(Beep b) override { buzzer.play(b); }
  void display(const DisplayInfo& d) override { ::display.show(d); }
  void startDisplay(const DisplayInfo& d) override {
    startPanel = d;
    pingNow = true;
  }
  void simulateStart() override {
    if (!haveStart) return;
    SimMsg m = {{LINK_MAGIC, MSG_SIM}};
    Radio::send(startMac, &m, sizeof(m));
  }
  void simulateFinish() override { sensor.simulate(esp_timer_get_time()); }
  void requestSync() override { syncRequested = true; }
  void settingsChanged() override;
};
static Host host;
static Brain brain(storage, host);

void Host::settingsChanged() {
  sensor.setInvert(brain.settings().sensorInvert);
  ::display.setBrightness(brain.settings().brightness);
}

// ---------------------------------------------------------------- web

static void onWsEvent(AsyncWebSocket*, AsyncWebSocketClient* client, AwsEventType type, void* arg,
                      uint8_t* data, size_t len) {
  if (type != WS_EVT_DATA) return;
  AwsFrameInfo* info = (AwsFrameInfo*)arg;
  if (!info->final || info->index != 0 || info->len != len || info->opcode != WS_TEXT) return;
  std::lock_guard<std::mutex> g(inboxLock);
  if (inbox.size() < 32) inbox.emplace_back(client->id(), std::string((const char*)data, len));
}

static void setupWeb() {
  ws.onEvent(onWsEvent);
  server.addHandler(&ws);
  server.on("/", HTTP_GET, [](AsyncWebServerRequest* req) {
    AsyncWebServerResponse* res = req->beginResponse(200, "text/html", INDEX_HTML_GZ, INDEX_HTML_GZ_LEN);
    res->addHeader("Content-Encoding", "gzip");
    res->addHeader("Cache-Control", "no-cache");
    req->send(res);
  });
  server.on("/runs.csv", HTTP_GET, [](AsyncWebServerRequest* req) {
    std::string csv;
    {
      std::lock_guard<std::recursive_mutex> g(brainLock);
      csv = brain.exportCsv();
    }
    AsyncWebServerResponse* res = req->beginResponse(200, "text/csv", String(csv.c_str()));
    res->addHeader("Content-Disposition", "attachment; filename=sprint-runs.csv");
    req->send(res);
  });
  server.onNotFound([](AsyncWebServerRequest* req) { req->redirect("/"); });
  server.begin();
}

// ---------------------------------------------------------------- Google Sheets sync

static void syncStatus(const std::string& s) {
  Serial.printf("Sync: %s\n", s.c_str());
  brain.setSyncStatus(s);
  host.broadcast(brain.stateJson(esp_timer_get_time()));
}

static bool postToSheet(const std::string& payload, std::string& reply, std::string& err) {
  WiFiClientSecure client;
  client.setInsecure();  // Google's certificate isn't checked; the data is only run times
  HTTPClient http;
  http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);  // Apps Script answers via a redirect
  http.setTimeout(20000);
  if (!http.begin(client, brain.settings().sheetUrl.c_str())) {
    err = "Bad Sheet script URL";
    return false;
  }
  http.addHeader("Content-Type", "text/plain");
  int code = http.POST((uint8_t*)payload.data(), payload.size());
  reply = http.getString().c_str();
  http.end();
  if (code != 200) {
    err = "Sheet upload failed (HTTP " + std::to_string(code) + ")";
    return false;
  }
  return true;
}

// Join home Wi-Fi (keeping the hotspot up), upload new runs, fetch the squad.
// quiet = boot-time attempt: skip silently if home Wi-Fi isn't in range.
static void doSync(bool quiet) {
  const Settings& s = brain.settings();
  if (s.homeSsid.empty() || s.sheetUrl.empty()) {
    if (!quiet) syncStatus("Set home Wi-Fi and Sheet URL in Settings first");
    return;
  }
  if (brain.phase() == Brain::Running) {
    syncStatus("Wait for the run to finish");
    return;
  }
  syncing = true;
  led.set(40, 0, 40);
  led.update();
  WiFi.mode(WIFI_AP_STA);

  if (quiet) {
    int n = WiFi.scanNetworks();
    bool seen = false;
    for (int i = 0; i < n; i++)
      if (WiFi.SSID(i) == s.homeSsid.c_str()) seen = true;
    WiFi.scanDelete();
    if (!seen) {
      WiFi.mode(WIFI_AP);
      syncing = false;
      return;
    }
  }

  syncStatus("Joining " + s.homeSsid + "...");
  WiFi.begin(s.homeSsid.c_str(), s.homePass.c_str());
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) delay(100);
  if (WiFi.status() != WL_CONNECTED) {
    syncStatus("Couldn't join " + s.homeSsid + " (check name and password)");
  } else {
    // Set the clock from the internet while we're online.
    configTime(0, 0, "pool.ntp.org", "time.google.com");
    for (int i = 0; i < 50 && time(nullptr) < 1700000000; i++) delay(100);
    time_t nowSec = time(nullptr);
    if (nowSec > 1700000000) brain.setEpoch((uint64_t)nowSec * 1000, esp_timer_get_time());

    size_t sent = 0;
    std::string err;
    bool ok = true;
    do {  // at least once, to fetch the squad list even with nothing to upload
      size_t batch = std::min<size_t>(brain.unsyncedCount(), 100);
      std::string payload = brain.buildSyncPayload(100);
      std::string reply;
      syncStatus("Uploading... " + std::to_string(sent) + " runs done");
      if (!postToSheet(payload, reply, err) || !brain.applySyncResponse(reply, &err)) {
        ok = false;
        break;
      }
      sent += batch;
    } while (brain.unsyncedCount() > 0);

    if (ok) {
      char when[32] = "";
      struct tm tmv;
      if (getLocalTime(&tmv, 10)) strftime(when, sizeof(when), " (%d %b %H:%M UTC)", &tmv);
      syncStatus("Synced " + std::to_string(sent) + " runs" + when);
    } else {
      syncStatus(err);
    }
  }
  WiFi.disconnect(false, false);
  WiFi.mode(WIFI_AP);
  syncing = false;
}

// ---------------------------------------------------------------- radio

static void handlePacket(const RxPacket& p) {
  const uint8_t type = ((const MsgHeader*)p.data)->type;
  if (type == MSG_PONG && validMsg(p.data, p.len, MSG_PONG, sizeof(PongMsg))) {
    const PongMsg* m = (const PongMsg*)p.data;
    if (!haveStart || memcmp(startMac, p.mac, 6) != 0) {
      memcpy(startMac, p.mac, 6);
      Radio::addPeer(startMac);
      clockSync.reset();
      haveStart = true;
      Serial.println("Start gate connected");
    }
    clockSync.addSample(m->t1, m->t2, p.at);
    lastPongUs = p.at;
    startStatus.broken = m->broken;
    startStatus.blocked = m->blocked;
    startStatus.brokenSinceUs = m->brokenSince ? clockSync.toLocal(m->brokenSince, p.at) : 0;
  } else if (type == MSG_BREAK && validMsg(p.data, p.len, MSG_BREAK, sizeof(BreakMsg))) {
    const BreakMsg* m = (const BreakMsg*)p.data;
    BreakAckMsg ack = {{LINK_MAGIC, MSG_BREAK_ACK}, m->id};
    Radio::send(p.mac, &ack, sizeof(ack));
    if (haveBreakId && m->id == lastBreakId) return;  // a resend we've already handled
    haveBreakId = true;
    lastBreakId = m->id;
    uint64_t now = esp_timer_get_time();
    if (!clockSync.valid(now)) {
      Serial.println("Start break ignored: clocks not synced yet");
      return;
    }
    uint64_t t = clockSync.toLocal(m->t, now);
    Serial.printf("Start break, %lld us ago (sync error <= %u us)\n", (long long)(now - t),
                  (unsigned)clockSync.errorUs(now));
    brain.onStartBreak(t, now, m->test);
  }
}

static void sendPing() {
  PingMsg m = {};
  m.h = {LINK_MAGIC, MSG_PING};
  m.armed = brain.armed();
  m.sensorInvert = brain.settings().sensorInvert;
  m.brightness = brain.settings().brightness;
  m.showMode = startPanel.mode;
  m.showWords = startPanel.words;
  m.showTimeMs = startPanel.timeMs;
  strncpy(m.showText, startPanel.text.c_str(), sizeof(m.showText) - 1);
  m.t1 = esp_timer_get_time();
  Radio::send(nullptr, &m, sizeof(m));
}

// ---------------------------------------------------------------- setup / loop

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\nSprint timer: FINISH gate");
  buzzer.begin(PIN_BUZZER);
  led.set(0, 0, 40, true);
  led.update();

  if (!LittleFS.begin(true)) Serial.println("LittleFS mount failed");

  {
    std::lock_guard<std::recursive_mutex> g(brainLock);
    display.begin(4);
    brain.begin(esp_timer_get_time());
    display.setBrightness(brain.settings().brightness);
  }
  sensor.begin(PIN_SENSOR, brain.settings().sensorInvert);

  const Settings& s = brain.settings();
  WiFi.mode(WIFI_AP);
  WiFi.softAP(s.apSsid.c_str(), s.apPass.c_str(), AP_CHANNEL);
  Serial.printf("Hotspot \"%s\" up. Open http://%s\n", s.apSsid.c_str(),
                WiFi.softAPIP().toString().c_str());
  if (!Radio::begin(true)) Serial.println("ESP-NOW failed to start");
  setupWeb();

  // On charge at home? Upload anything new.
  {
    std::lock_guard<std::recursive_mutex> g(brainLock);
    doSync(true);
  }
  buzzer.play(Beep::Ready);
}

void loop() {
  std::unique_lock<std::recursive_mutex> g(brainLock);
  uint64_t now = esp_timer_get_time();

  if (pingNow || millis() - lastPingMs >= PING_INTERVAL_MS) {
    pingNow = false;
    lastPingMs = millis();
    sendPing();
  }

  RxPacket p;
  while (Radio::receive(&p)) handlePacket(p);

  for (;;) {
    std::pair<uint32_t, std::string> msg;
    {
      std::lock_guard<std::mutex> ig(inboxLock);
      if (inbox.empty()) break;
      msg = std::move(inbox.front());
      inbox.pop_front();
    }
    now = esp_timer_get_time();
    std::string reply = brain.handleCommand(msg.second, now);
    if (!reply.empty()) ws.text(msg.first, reply.c_str(), reply.size());
    if (msg.second.find("\"hello\"") != std::string::npos) {
      std::string gates = brain.gatesJson();
      ws.text(msg.first, gates.c_str(), gates.size());
    }
  }

  now = esp_timer_get_time();
  uint64_t t;
  if (sensor.poll(now, &t)) {
    Serial.println("Finish beam broken");
    brain.onFinishBreak(t, now);
  }
  brain.tick(now);

  if (millis() - lastGatesMs >= 100) {
    lastGatesMs = millis();
    startStatus.linked = haveStart && now - lastPongUs < (uint64_t)LINK_TIMEOUT_MS * 1000 && clockSync.valid(now);
    startStatus.syncErrUs = clockSync.errorUs(now);
    GateStatus fin;
    fin.broken = sensor.broken();
    fin.blocked = sensor.blocked(now);
    brain.setGates(startStatus, fin, now);
  }

  if (syncRequested) {
    syncRequested = false;
    doSync(false);
  }

  if (!startStatus.linked) led.set(0, 0, 40, true);
  else if (sensor.broken()) led.set(60, 0, 0);
  else if (brain.armed()) led.set(0, 60, 0);
  else led.set(15, 15, 15);
  led.update();
  buzzer.update();
  display.update(esp_timer_get_time());

  static uint32_t lastCleanup = 0;
  if (millis() - lastCleanup > 1000) {
    lastCleanup = millis();
    ws.cleanupClients();
  }
  g.unlock();
  delay(1);
}
