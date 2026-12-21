// Unit tests for the portable timing logic. Run with test/native/run.sh
#include <ArduinoJson.h>
#include <stdio.h>

#include <map>
#include <string>
#include <vector>

#include "Brain.h"
#include "ClockSync.h"
#include "TriggerFilter.h"

static int failures = 0, checks = 0;
#define CHECK(c)                                                    \
  do {                                                              \
    checks++;                                                       \
    if (!(c)) {                                                     \
      failures++;                                                   \
      printf("  FAIL %s:%d  %s\n", __FILE__, __LINE__, #c);         \
    }                                                               \
  } while (0)
#define CHECK_EQ(a, b)                                                                    \
  do {                                                                                    \
    checks++;                                                                             \
    long long _a = (long long)(a), _b = (long long)(b);                                   \
    if (_a != _b) {                                                                       \
      failures++;                                                                         \
      printf("  FAIL %s:%d  %s == %s  (%lld vs %lld)\n", __FILE__, __LINE__, #a, #b, _a, _b); \
    }                                                                                     \
  } while (0)

static const uint64_t MS = 1000, SEC = 1000000;

// ------------------------------------------------------------------ fakes

struct MemStorage : Storage {
  std::map<std::string, std::string> files;
  bool read(const char* p, std::string& out) override {
    auto it = files.find(p);
    if (it == files.end()) return false;
    out = it->second;
    return true;
  }
  bool write(const char* p, const std::string& d) override {
    files[p] = d;
    return true;
  }
  bool append(const char* p, const std::string& d) override {
    files[p] += d;
    return true;
  }
  void remove(const char* p) override { files.erase(p); }
};

struct FakeHost : BrainHost {
  std::vector<std::string> msgs;
  std::vector<Beep> beeps;
  std::vector<bool> armed;
  DisplayInfo disp, start;
  int sims = 0, syncs = 0;
  void broadcast(const std::string& m) override { msgs.push_back(m); }
  void beep(Beep b) override { beeps.push_back(b); }
  void armedChanged(bool a) override { armed.push_back(a); }
  void display(const DisplayInfo& d) override { disp = d; }
  void startDisplay(const DisplayInfo& d) override { start = d; }
  void simulateStart() override { sims++; }
  void requestSync() override { syncs++; }
};

static JsonDocument parse(const std::string& s) {
  JsonDocument d;
  deserializeJson(d, s);
  return d;
}

static JsonDocument lastState(FakeHost& h) {
  for (auto it = h.msgs.rbegin(); it != h.msgs.rend(); ++it) {
    JsonDocument d = parse(*it);
    if (d["t"] == "state") return d;
  }
  return JsonDocument();
}

// ------------------------------------------------------------------ ClockSync

static void testClockSync() {
  printf("ClockSync\n");
  ClockSync cs;
  CHECK(!cs.valid(0));
  // Start clock runs 5 s ahead of finish clock. One-way delays vary.
  const int64_t trueOffset = 5 * (int64_t)SEC;
  uint64_t t = 10 * SEC;
  int delays[][2] = {{3000, 900}, {1200, 1300}, {800, 4000}, {2500, 2600}, {700, 750}};
  for (auto& dl : delays) {
    uint64_t t1 = t;
    uint64_t t2 = t1 + dl[0] + trueOffset;
    uint64_t t3 = t1 + dl[0] + dl[1];
    cs.addSample(t1, t2, t3);
    t += 250 * MS;
  }
  CHECK(cs.valid(t));
  int64_t err = cs.offset(t) - trueOffset;
  if (err < 0) err = -err;
  CHECK(err <= 50);  // picked the 700/750 us sample: error 25 us
  CHECK(cs.errorUs(t) <= 800);
  // A start break at start-clock time X maps to finish time X - offset.
  CHECK_EQ(cs.toLocal(20 * SEC + trueOffset, t), 20 * SEC + (trueOffset - cs.offset(t)));
  // Slow pongs are ignored.
  ClockSync slow;
  slow.addSample(0, 100, 50 * MS);
  CHECK(!slow.valid(50 * MS));
  // Old samples expire.
  CHECK(!cs.valid(t + 20 * SEC));
}

// ------------------------------------------------------------------ TriggerFilter

static void testTriggerFilter() {
  printf("TriggerFilter\n");
  TriggerFilter f;
  uint64_t at = 0;
  // A 1 ms glitch is ignored.
  f.onEdge(true, 1 * SEC);
  f.onEdge(false, 1 * SEC + 1 * MS);
  CHECK(!f.poll(1 * SEC + 10 * MS, &at));
  // A real break: time is the edge, confirmed after 3 ms.
  f.onEdge(true, 2 * SEC);
  CHECK(!f.poll(2 * SEC + 1 * MS, &at));
  CHECK(f.poll(2 * SEC + 4 * MS, &at));
  CHECK_EQ(at, 2 * SEC);
  // Legs breaking the beam again inside the lockout don't count.
  f.onEdge(false, 2 * SEC + 40 * MS);
  f.onEdge(true, 2 * SEC + 200 * MS);
  f.onEdge(false, 2 * SEC + 250 * MS);
  f.onEdge(true, 2 * SEC + 450 * MS);
  CHECK(!f.poll(2 * SEC + 600 * MS, &at));
  f.onEdge(false, 2 * SEC + 500 * MS);
  // After the lockout, a new break counts. Short break, but confirmed on the
  // clear edge even if poll() didn't run in between.
  f.onEdge(true, 5 * SEC);
  f.onEdge(false, 5 * SEC + 20 * MS);
  CHECK(f.poll(5 * SEC + 30 * MS, &at));
  CHECK_EQ(at, 5 * SEC);
  // Blocked beam.
  f.onEdge(true, 10 * SEC);
  CHECK(!f.blocked(11 * SEC));
  CHECK(f.blocked(12 * SEC + 1));
  // Injected (button) break obeys lockout.
  TriggerFilter g;
  g.inject(1 * SEC);
  bool sim = false;
  CHECK(g.poll(1 * SEC, &at, &sim));
  CHECK(sim);
  g.inject(1 * SEC + 100 * MS);
  CHECK(!g.poll(1 * SEC + 100 * MS, &at));
}

// ------------------------------------------------------------------ Brain

static uint32_t addPlayer(Brain& b, const char* name, uint64_t now) {
  std::string cmd = std::string("{\"cmd\":\"addPlayer\",\"name\":\"") + name + "\"}";
  b.handleCommand(cmd, now);
  return b.players().back().id;
}

static void run(Brain& b, uint64_t& now, uint32_t ms) {
  // The start message arrives 2 ms later. With no session, only a test break counts.
  b.onStartBreak(now, now + 2 * MS, !b.session().next);
  now += ms * MS;
  b.onFinishBreak(now, now);
  now += 4 * SEC;
  b.tick(now);  // cooldown over -> ready
}

static void testBrainBasics() {
  printf("Brain: runs and sessions\n");
  MemStorage st;
  FakeHost h;
  Brain b(st, h);
  uint64_t now = 1 * SEC;
  b.begin(now);
  CHECK(!b.armed());  // no session yet

  // Test run with no session: timed but not saved.
  run(b, now, 5123);
  CHECK(b.runs().empty());
  JsonDocument s = lastState(h);
  CHECK_EQ(s["last"]["timeMs"].as<int>(), 5123);
  CHECK(b.phase() == Brain::Ready);

  uint32_t amy = addPlayer(b, "Amy", now);
  uint32_t ben = addPlayer(b, "Ben", now);
  uint32_t cal = addPlayer(b, "Cal", now);
  CHECK(b.handleCommand("{\"cmd\":\"addPlayer\",\"name\":\"amy\"}", now).find("error") !=
        std::string::npos);

  b.handleCommand("{\"cmd\":\"hello\",\"epoch\":1765555200000}", now);
  CHECK(b.epochKnown());

  char cmd[160];
  snprintf(cmd, sizeof cmd, "{\"cmd\":\"newSession\",\"distance\":30,\"runsPer\":2,\"players\":[%u,%u,%u]}",
           amy, ben, cal);
  b.handleCommand(cmd, now);
  CHECK_EQ(b.session().next, amy);
  CHECK(h.disp.text == "Amy");

  run(b, now, 5000);  // Amy 1
  CHECK_EQ(b.session().next, ben);
  run(b, now, 5200);  // Ben 1
  run(b, now, 5300);  // Cal 1
  CHECK_EQ(b.session().next, amy);
  run(b, now, 4900);  // Amy 2 (PB)
  CHECK(h.beeps.back() == Beep::PB);
  run(b, now, 5400);  // Ben 2 (not PB)
  CHECK(h.beeps.back() == Beep::Finish);
  CHECK_EQ(b.runs().size(), 5u);
  CHECK_EQ(b.runs()[3].runNo, 2);
  CHECK(b.runs()[0].epoch >= 1765555200u);

  // False start: delete Ben's last run, he goes again.
  uint32_t benRun2 = b.runs()[4].id;
  snprintf(cmd, sizeof cmd, "{\"cmd\":\"deleteRun\",\"id\":%u}", benRun2);
  b.handleCommand(cmd, now);
  CHECK_EQ(b.runs().size(), 4u);
  CHECK_EQ(b.session().next, ben);
  run(b, now, 5100);  // Ben 2 again, PB
  CHECK(h.beeps.back() == Beep::PB);
  CHECK_EQ(b.session().next, cal);
  run(b, now, 5250);  // Cal 2
  CHECK_EQ(b.session().next, 0u);

  s = lastState(h);
  CHECK(s["session"]["complete"].as<bool>());
  JsonObject amyRow = s["session"]["rows"][0];
  CHECK_EQ(amyRow["best"].as<int>(), 4900);
  CHECK_EQ(amyRow["avg"].as<int>(), 4950);
  CHECK(h.disp.text == "DONE");

  // Coach can still give someone an extra run.
  snprintf(cmd, sizeof cmd, "{\"cmd\":\"setNext\",\"player\":%u}", cal);
  b.handleCommand(cmd, now);
  run(b, now, 5000);
  CHECK_EQ(b.runs().size(), 7u);

  // Everything survives a reboot.
  FakeHost h2;
  Brain b2(st, h2);
  b2.begin(now);
  CHECK_EQ(b2.runs().size(), 7u);
  CHECK_EQ(b2.players().size(), 3u);
  CHECK_EQ(b2.session().id, b.session().id);
  CHECK_EQ(b2.session().runsPer, 2);
  JsonDocument s2 = parse(b2.stateJson(now));
  CHECK_EQ(s2["recent"].size(), 7u);  // all session runs, the deleted one gone
  CHECK_EQ(s2["session"]["rows"][0]["best"].as<int>(), 4900);

  // Next session at the same distance: PBs compare against history.
  b2.handleCommand("{\"cmd\":\"endSession\"}", now);
  snprintf(cmd, sizeof cmd, "{\"cmd\":\"newSession\",\"distance\":30,\"runsPer\":1,\"players\":[%u]}", amy);
  b2.handleCommand(cmd, now);
  CHECK(b2.session().id > b.session().id);
  run(b2, now, 4950);
  CHECK(h2.beeps.back() == Beep::Finish);  // slower than 4.900
  s2 = lastState(h2);
  CHECK_EQ(s2["session"]["rows"][0]["prevBest"].as<int>(), 4900);
  CHECK(!s2["session"]["rows"][0]["pb"].as<bool>());

  // History for a player.
  snprintf(cmd, sizeof cmd, "{\"cmd\":\"history\",\"player\":%u}", amy);
  JsonDocument hist = parse(b2.handleCommand(cmd, now));
  CHECK_EQ(hist["runs"].size(), 3u);
}

static void testBrainTiming() {
  printf("Brain: timing rules\n");
  MemStorage st;
  FakeHost h;
  Brain b(st, h);
  uint64_t now = 1 * SEC;
  b.begin(now);

  // Finish break while ready is ignored (someone walking through).
  b.onFinishBreak(now, now);
  CHECK(b.phase() == Brain::Ready);

  // Start, then a finish break sooner than minRunMs is ignored.
  b.onStartBreak(now, now, true);
  CHECK(b.phase() == Brain::Running);
  b.onFinishBreak(now + 800 * MS, now + 800 * MS);
  CHECK(b.phase() == Brain::Running);
  // A second start break during the run is ignored.
  b.onStartBreak(now + 900 * MS, now + 900 * MS, true);
  // Real finish, rounded to the nearest ms.
  b.onFinishBreak(now + 6543499, now + 6543499);
  CHECK(b.phase() == Brain::Result);
  CHECK_EQ(lastState(h)["last"]["timeMs"].as<int>(), 6543);
  // Finish breaks during the result cooldown are ignored.
  b.onFinishBreak(now + 7 * SEC, now + 7 * SEC);
  CHECK_EQ(lastState(h)["last"]["timeMs"].as<int>(), 6543);
  b.tick(now + 8 * SEC);
  CHECK(b.phase() == Brain::Result);  // 2 s cooldown not over yet
  b.tick(now + 9 * SEC);
  CHECK(b.phase() == Brain::Ready);

  // No finish within maxRunMs: run cancelled.
  now = 100 * SEC;
  b.onStartBreak(now, now, true);
  b.tick(now + 31 * SEC);
  CHECK(b.phase() == Brain::Ready);
  CHECK(h.beeps.back() == Beep::Error);

  // Start time estimate later than now is clamped.
  now = 200 * SEC;
  b.onStartBreak(now + 5 * MS, now, true);
  b.onFinishBreak(now + 4 * SEC, now + 4 * SEC);
  CHECK_EQ(lastState(h)["last"]["timeMs"].as<int>(), 4000);
}

static void testPanels() {
  printf("Brain: start and finish panels\n");
  MemStorage st;
  FakeHost h;
  Brain b(st, h);
  uint64_t now = 100 * SEC;
  b.begin(now);
  GateStatus sg, fg;
  sg.linked = true;

  // Setting up: each panel shows its own beam. Real breaks don't start the clock.
  CHECK(h.start.text == "BEAM OK" && h.disp.text == "BEAM OK");
  sg.broken = true;
  b.setGates(sg, fg, now);
  CHECK(h.start.text == "NO BEAM" && h.disp.text == "BEAM OK");
  b.onStartBreak(now, now);
  CHECK(b.phase() == Brain::Ready);
  sg.broken = false;
  b.setGates(sg, fg, now);
  CHECK(h.start.text == "BEAM OK");

  uint32_t amy = addPlayer(b, "Amy", now), ben = addPlayer(b, "Ben", now);
  char cmd[128];
  snprintf(cmd, sizeof cmd, "{\"cmd\":\"newSession\",\"runsPer\":1,\"players\":[%u,%u]}", amy, ben);
  b.handleCommand(cmd, now);
  CHECK(h.start.text == "Amy" && h.disp.text == "Amy");
  CHECK(b.armed() && h.armed.back());

  // A quick break doesn't hide the name; a blocked beam does, until it clears.
  sg.broken = true;
  b.setGates(sg, fg, now);
  CHECK(h.start.text == "Amy");
  sg.blocked = true;
  b.setGates(sg, fg, now);
  CHECK(h.start.text == "CHECK BEAM" && h.disp.text == "Amy");
  CHECK(!b.armed() && !h.armed.back());
  sg.broken = sg.blocked = false;
  b.setGates(sg, fg, now);
  CHECK(h.start.text == "Amy" && b.armed());
  fg.broken = fg.blocked = true;
  b.setGates(sg, fg, now);
  CHECK(h.start.text == "CHECK FINISH");
  fg = GateStatus();
  b.setGates(sg, fg, now);

  // Gate knocked while ready: the false run is dropped once the beam counts as blocked.
  now += 10 * SEC;
  b.onStartBreak(now, now);
  CHECK(h.start.text == "WAIT");
  sg.broken = true;
  sg.brokenSinceUs = now + 300;  // clock sync error
  b.setGates(sg, fg, now + 1 * SEC);
  CHECK(b.phase() == Brain::Running);
  sg.blocked = true;
  b.setGates(sg, fg, now + 2 * SEC);
  CHECK(b.phase() == Brain::Ready);
  CHECK(h.start.text == "CHECK BEAM");
  CHECK_EQ(b.session().next, amy);
  sg = GateStatus();
  sg.linked = true;
  b.setGates(sg, fg, now + 3 * SEC);

  // The next runner standing in the start beam during a real run doesn't cancel it.
  now += 10 * SEC;
  b.onStartBreak(now, now);
  sg.broken = sg.blocked = true;
  sg.brokenSinceUs = now + 1 * SEC;
  b.setGates(sg, fg, now + 3 * SEC);
  CHECK(b.phase() == Brain::Running);
  sg.broken = sg.blocked = false;
  sg.brokenSinceUs = 0;
  b.setGates(sg, fg, now + 4 * SEC);

  // The time to beat shows for 2 s (no "PB!" on the start panel), then the next name.
  uint64_t end = now + 5 * SEC;
  b.onFinishBreak(end, end);
  CHECK(h.start.mode == DisplayInfo::Result && !h.start.pb && h.disp.pb);
  CHECK_EQ(h.start.timeMs, 5000);
  b.tick(end + 1900 * MS);
  CHECK(h.start.mode == DisplayInfo::Result);
  b.tick(end + 2100 * MS);
  CHECK(h.start.mode == DisplayInfo::Message && h.start.text == "Ben");
  CHECK(b.armed());

  // Everyone done: walking through the beam does nothing.
  now = end + 10 * SEC;
  run(b, now, 5500);
  CHECK(h.start.text == "DONE" && !b.armed());
  b.onStartBreak(now, now);
  CHECK(b.phase() == Brain::Ready);

  // Next time it's switched on, the finished session doesn't hide the beam check.
  FakeHost h2;
  Brain b2(st, h2);
  b2.begin(now);
  CHECK(h2.start.text == "BEAM OK");

  // A test run with the beam already blocked (bench, no reflector) isn't cancelled.
  sg.broken = sg.blocked = true;
  sg.brokenSinceUs = now - 60 * SEC;
  b2.onStartBreak(now, now, true);
  b2.setGates(sg, fg, now + 1 * SEC);
  CHECK(b2.phase() == Brain::Running);
}

static void testCooldownMigration() {
  printf("Brain: old 3 s result setting\n");
  MemStorage st;
  st.files["/settings.json"] = "{\"cooldownMs\":3000}";
  FakeHost h;
  Brain b(st, h);
  b.begin(SEC);
  CHECK_EQ(b.settings().cooldownMs, 2000u);
  b.handleCommand("{\"cmd\":\"saveSettings\",\"settings\":{\"cooldownMs\":3000}}", SEC);
  Brain b2(st, h);
  b2.begin(SEC);
  CHECK_EQ(b2.settings().cooldownMs, 3000u);  // chosen since: kept
}

static void testBrainSettingsAndSync() {
  printf("Brain: settings and sync\n");
  MemStorage st;
  FakeHost h;
  Brain b(st, h);
  uint64_t now = 1 * SEC;
  b.begin(now);

  CHECK(b.handleCommand("{\"cmd\":\"saveSettings\",\"settings\":{\"apPass\":\"short\"}}", now)
            .find("error") != std::string::npos);
  b.handleCommand(
      "{\"cmd\":\"saveSettings\",\"settings\":{\"homeSsid\":\"Home\",\"homePass\":\"secret123\","
      "\"sheetKey\":\"k1\",\"minRunMs\":2000}}",
      now);
  CHECK(b.settings().homePass == "secret123");
  CHECK_EQ(b.settings().minRunMs, 2000u);
  // The password is masked when sent to the phone, and the mask doesn't overwrite it.
  JsonDocument s = parse(b.stateJson(now));
  CHECK(s["settings"]["homePass"] == "********");
  b.handleCommand("{\"cmd\":\"saveSettings\",\"settings\":{\"homePass\":\"********\"}}", now);
  CHECK(b.settings().homePass == "secret123");

  uint32_t amy = addPlayer(b, "Amy", now);
  char cmd[128];
  snprintf(cmd, sizeof cmd, "{\"cmd\":\"newSession\",\"distance\":40,\"runsPer\":0,\"players\":[%u]}", amy);
  b.handleCommand(cmd, now);
  for (int i = 0; i < 3; i++) run(b, now, 6000 + i);
  CHECK_EQ(b.session().next, amy);  // unlimited runs
  CHECK_EQ(b.unsyncedCount(), 3u);

  JsonDocument p = parse(b.buildSyncPayload(2));
  CHECK(p["key"] == "k1");
  CHECK_EQ(p["runs"].size(), 2u);
  CHECK(p["runs"][0]["player"] == "Amy");
  CHECK_EQ(p["runs"][0]["distance"].as<int>(), 40);
  std::string err;
  CHECK(!b.applySyncResponse("{\"ok\":false,\"error\":\"bad key\"}", &err));
  CHECK(err.find("bad key") != std::string::npos);
  CHECK_EQ(b.unsyncedCount(), 3u);
  b.buildSyncPayload(2);
  CHECK(b.applySyncResponse(
      "{\"ok\":true,\"players\":[{\"name\":\"Amy\",\"active\":true},{\"name\":\"Dan\",\"active\":true}]}",
      &err));
  CHECK_EQ(b.unsyncedCount(), 1u);
  CHECK_EQ(b.players().size(), 2u);
  b.buildSyncPayload(50);
  CHECK(b.applySyncResponse("{\"ok\":true,\"players\":[]}", &err));
  CHECK_EQ(b.unsyncedCount(), 0u);

  // Survives reboot.
  FakeHost h2;
  Brain b2(st, h2);
  b2.begin(now);
  CHECK_EQ(b2.unsyncedCount(), 0u);
  CHECK_EQ(b2.settings().minRunMs, 2000u);

  // Sim and sync buttons reach the host.
  b2.handleCommand("{\"cmd\":\"simStart\"}", now);
  b2.handleCommand("{\"cmd\":\"syncNow\"}", now);
  CHECK_EQ(h2.sims, 1);
  CHECK_EQ(h2.syncs, 1);
}

int main() {
  testClockSync();
  testTriggerFilter();
  testBrainBasics();
  testBrainTiming();
  testPanels();
  testCooldownMigration();
  testBrainSettingsAndSync();
  printf("\n%d checks, %d failed\n", checks, failures);
  return failures ? 1 : 0;
}
