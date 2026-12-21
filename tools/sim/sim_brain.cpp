// PC stand-in for the finish gate, used by tools/sim/server.js.
// Runs the real Brain (lib/core) with fake gates. Talks JSON lines:
//   stdin : {"client":N,"msg":"<phone message>"}   or   {"csv":N}
//   stdout: {"client":N,"msg":"<reply>"}  (client 0 = everyone)
#include <ArduinoJson.h>
#include <poll.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

#include <chrono>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

#include "Brain.h"

static std::string dataDir = "sim-data";

static uint64_t nowUs() {
  using namespace std::chrono;
  static auto t0 = steady_clock::now();
  return 1000000 + duration_cast<microseconds>(steady_clock::now() - t0).count();
}

static void out(uint32_t client, const std::string& msg) {
  JsonDocument d;
  d["client"] = client;
  d["msg"] = msg;
  std::string s;
  serializeJson(d, s);
  std::cout << s << "\n" << std::flush;
}

struct FileStorage : Storage {
  std::string p(const char* path) { return dataDir + path; }
  bool read(const char* path, std::string& o) override {
    std::ifstream f(p(path), std::ios::binary);
    if (!f) return false;
    std::stringstream ss;
    ss << f.rdbuf();
    o = ss.str();
    return true;
  }
  bool write(const char* path, const std::string& d) override {
    std::ofstream f(p(path), std::ios::binary | std::ios::trunc);
    f << d;
    return (bool)f;
  }
  bool append(const char* path, const std::string& d) override {
    std::ofstream f(p(path), std::ios::binary | std::ios::app);
    f << d;
    return (bool)f;
  }
  void remove(const char* path) override { ::remove(p(path).c_str()); }
};

static bool pendingStart = false, pendingFinish = false;

struct SimHost : BrainHost {
  void broadcast(const std::string& m) override { out(0, m); }
  void beep(Beep b) override { std::cerr << "[buzzer] " << (int)b << "\n"; }
  void display(const DisplayInfo& d) override {
    std::cerr << "[display] mode " << (int)d.mode << " " << d.text << " " << d.timeMs << (d.pb ? " PB" : "") << "\n";
  }
  void startDisplay(const DisplayInfo& d) override {
    std::cerr << "[start display] mode " << (int)d.mode << " " << d.text << " " << d.timeMs << "\n";
  }
  void simulateStart() override { pendingStart = true; }
  void simulateFinish() override { pendingFinish = true; }
  void requestSync() override { std::cerr << "[sync] not available in the simulator\n"; }
};

int main(int argc, char** argv) {
  if (argc > 1) dataDir = argv[1];
  mkdir(dataDir.c_str(), 0755);
  FileStorage st;
  SimHost host;
  Brain brain(st, host);
  brain.begin(nowUs());
  GateStatus start, finish;
  start.linked = true;
  start.syncErrUs = 400;
  brain.setGates(start, finish, nowUs());

  std::string line;
  std::string buf;
  for (;;) {
    struct pollfd pfd = {0, POLLIN, 0};
    if (poll(&pfd, 1, 10) > 0) {
      char tmp[4096];
      ssize_t n = read(0, tmp, sizeof tmp);
      if (n <= 0) return 0;
      buf.append(tmp, n);
      size_t nl;
      while ((nl = buf.find('\n')) != std::string::npos) {
        line = buf.substr(0, nl);
        buf.erase(0, nl + 1);
        JsonDocument d;
        if (deserializeJson(d, line)) continue;
        if (d["csv"].is<uint32_t>()) {
          out(d["csv"], brain.exportCsv());
          continue;
        }
        uint32_t client = d["client"] | 0;
        std::string msg = d["msg"] | "";
        std::string reply = brain.handleCommand(msg, nowUs());
        if (!reply.empty()) out(client, reply);
        if (msg.find("\"hello\"") != std::string::npos) out(client, brain.gatesJson());
      }
    }
    uint64_t now = nowUs();
    if (pendingStart) { pendingStart = false; brain.onStartBreak(now - 2000, now, true); }
    if (pendingFinish) { pendingFinish = false; brain.onFinishBreak(now, now); }
    brain.tick(now);
  }
}
