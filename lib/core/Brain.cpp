#include "Brain.h"

#include <ArduinoJson.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>

#include <algorithm>

namespace {

const char* kSettings = "/settings.json";
const char* kPlayers = "/players.json";
const char* kSession = "/session.json";
const char* kMeta = "/meta.json";
const char* kRuns = "/runs.csv";
const char* kMask = "********";
const size_t kRecentMax = 20;

std::string runLine(const Run& r) {
  char buf[96];
  snprintf(buf, sizeof(buf), "%u,%u,%u,%u,%u,%u,%u\n", (unsigned)r.id, (unsigned)r.epoch,
           (unsigned)r.session, (unsigned)r.player, (unsigned)r.distance, (unsigned)r.runNo,
           (unsigned)r.timeMs);
  return buf;
}

bool parseRun(const char* line, Run& r) {
  unsigned v[7];
  if (sscanf(line, "%u,%u,%u,%u,%u,%u,%u", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6]) != 7)
    return false;
  r.id = v[0];
  r.epoch = v[1];
  r.session = v[2];
  r.player = v[3];
  r.distance = (uint16_t)v[4];
  r.runNo = (uint16_t)v[5];
  r.timeMs = v[6];
  return true;
}

std::string trim(const std::string& s) {
  size_t a = s.find_first_not_of(" \t\r\n");
  if (a == std::string::npos) return "";
  size_t b = s.find_last_not_of(" \t\r\n");
  return s.substr(a, b - a + 1);
}

bool sameName(const std::string& a, const std::string& b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); i++)
    if (tolower((unsigned char)a[i]) != tolower((unsigned char)b[i])) return false;
  return true;
}

std::string toJson(const JsonDocument& doc) {
  std::string out;
  serializeJson(doc, out);
  return out;
}

std::string errorJson(const char* msg) {
  JsonDocument d;
  d["t"] = "error";
  d["msg"] = msg;
  return toJson(d);
}

}  // namespace

// ---------------------------------------------------------------- loading

void Brain::begin(uint64_t now) {
  load();
  if (session_.id && session_.next == 0 && !sessionComplete()) advanceNext(0);
  oldSession_ = session_.id && session_.next == 0;
  enterReady(now);
}

void Brain::load() {
  std::string s;
  JsonDocument d;

  if (st_.read(kSettings, s) && !deserializeJson(d, s)) {
    Settings& c = settings_;
    c.apSsid = d["apSsid"] | c.apSsid;
    c.apPass = d["apPass"] | c.apPass;
    c.homeSsid = d["homeSsid"] | c.homeSsid;
    c.homePass = d["homePass"] | c.homePass;
    c.sheetUrl = d["sheetUrl"] | c.sheetUrl;
    c.sheetKey = d["sheetKey"] | c.sheetKey;
    c.sensorInvert = d["sensorInvert"] | c.sensorInvert;
    c.minRunMs = d["minRunMs"] | c.minRunMs;
    c.maxRunMs = d["maxRunMs"] | c.maxRunMs;
    c.cooldownMs = d["cooldownMs"] | c.cooldownMs;
    // The default was 3000 before version 2: move boards that kept it to the new one.
    if ((d["v"] | 1) < 2 && c.cooldownMs == 3000) c.cooldownMs = Settings().cooldownMs;
    c.brightness = d["brightness"] | c.brightness;
    c.defaultDistance = d["defaultDistance"] | c.defaultDistance;
  }

  d.clear();
  if (st_.read(kPlayers, s) && !deserializeJson(d, s)) {
    for (JsonObject o : d.as<JsonArray>()) {
      Player p;
      p.id = o["id"] | 0;
      p.name = o["name"] | "";
      p.active = o["active"] | true;
      if (p.id) players_.push_back(p);
    }
  }

  runs_.clear();
  if (st_.read(kRuns, s)) {
    size_t pos = 0;
    while (pos < s.size()) {
      size_t nl = s.find('\n', pos);
      if (nl == std::string::npos) nl = s.size();
      Run r;
      if (parseRun(s.substr(pos, nl - pos).c_str(), r)) runs_.push_back(r);
      pos = nl + 1;
    }
  }

  d.clear();
  if (st_.read(kMeta, s) && !deserializeJson(d, s)) {
    nextRunId_ = d["nextRun"] | 1;
    nextPlayerId_ = d["nextPlayer"] | 1;
    nextSessionId_ = d["nextSession"] | 1;
    syncedTo_ = d["syncedTo"] | 0;
  }
  // Never reuse an id, even if meta.json was lost.
  for (const Run& r : runs_) {
    nextRunId_ = std::max(nextRunId_, r.id + 1);
    nextSessionId_ = std::max(nextSessionId_, r.session + 1);
  }
  for (const Player& p : players_) nextPlayerId_ = std::max(nextPlayerId_, p.id + 1);

  d.clear();
  if (st_.read(kSession, s) && !deserializeJson(d, s)) {
    session_.id = d["id"] | 0;
    session_.distance = d["distance"] | settings_.defaultDistance;
    session_.runsPer = d["runsPer"] | 1;
    session_.next = d["next"] | 0;
    session_.players.clear();
    for (uint32_t id : d["players"].as<JsonArray>()) session_.players.push_back(id);
    if (session_.id) nextSessionId_ = std::max(nextSessionId_, session_.id + 1);
  }

  // Rebuild the recent list from the active session.
  recent_.clear();
  if (session_.id) {
    for (const Run& r : runs_) {
      if (r.session != session_.id) continue;
      uint32_t before = bestTime(r.player, r.distance, session_.id);
      bool pb = true;
      for (const Recent& x : recent_)
        if (x.player == r.player && x.timeMs <= r.timeMs) pb = false;
      if (before && r.timeMs >= before) pb = false;
      recent_.push_back({r.id, r.player, r.timeMs, r.runNo, pb});
    }
    if (recent_.size() > kRecentMax) recent_.erase(recent_.begin(), recent_.end() - kRecentMax);
  }
}

void Brain::saveSettings() {
  JsonDocument d;
  const Settings& c = settings_;
  d["v"] = 2;
  d["apSsid"] = c.apSsid;
  d["apPass"] = c.apPass;
  d["homeSsid"] = c.homeSsid;
  d["homePass"] = c.homePass;
  d["sheetUrl"] = c.sheetUrl;
  d["sheetKey"] = c.sheetKey;
  d["sensorInvert"] = c.sensorInvert;
  d["minRunMs"] = c.minRunMs;
  d["maxRunMs"] = c.maxRunMs;
  d["cooldownMs"] = c.cooldownMs;
  d["brightness"] = c.brightness;
  d["defaultDistance"] = c.defaultDistance;
  st_.write(kSettings, toJson(d));
}

void Brain::savePlayers() {
  JsonDocument d;
  JsonArray a = d.to<JsonArray>();
  for (const Player& p : players_) {
    JsonObject o = a.add<JsonObject>();
    o["id"] = p.id;
    o["name"] = p.name;
    o["active"] = p.active;
  }
  st_.write(kPlayers, toJson(d));
}

void Brain::saveSession() {
  if (!session_.id) {
    st_.remove(kSession);
    return;
  }
  JsonDocument d;
  d["id"] = session_.id;
  d["distance"] = session_.distance;
  d["runsPer"] = session_.runsPer;
  d["next"] = session_.next;
  JsonArray a = d["players"].to<JsonArray>();
  for (uint32_t id : session_.players) a.add(id);
  st_.write(kSession, toJson(d));
}

void Brain::saveMeta() {
  JsonDocument d;
  d["nextRun"] = nextRunId_;
  d["nextPlayer"] = nextPlayerId_;
  d["nextSession"] = nextSessionId_;
  d["syncedTo"] = syncedTo_;
  st_.write(kMeta, toJson(d));
}

void Brain::rewriteRuns() {
  std::string all;
  all.reserve(runs_.size() * 32);
  for (const Run& r : runs_) all += runLine(r);
  st_.write(kRuns, all);
}

void Brain::appendRun(const Run& r) { st_.append(kRuns, runLine(r)); }

// ---------------------------------------------------------------- helpers

const Player* Brain::player(uint32_t id) const {
  for (const Player& p : players_)
    if (p.id == id) return &p;
  return nullptr;
}

Player* Brain::player(uint32_t id) {
  for (Player& p : players_)
    if (p.id == id) return &p;
  return nullptr;
}

std::string Brain::playerName(uint32_t id) const {
  const Player* p = player(id);
  return p ? p->name : std::string();
}

int Brain::runsInSession(uint32_t pid) const {
  int n = 0;
  for (const Run& r : runs_)
    if (r.session == session_.id && r.player == pid) n++;
  return n;
}

uint32_t Brain::bestTime(uint32_t pid, uint16_t distance, uint32_t excludeSession) const {
  uint32_t best = 0;
  for (const Run& r : runs_) {
    if (r.player != pid || r.distance != distance) continue;
    if (excludeSession && r.session == excludeSession) continue;
    if (!best || r.timeMs < best) best = r.timeMs;
  }
  return best;
}

bool Brain::sessionComplete() const {
  if (!session_.id || session_.runsPer == 0) return false;
  for (uint32_t pid : session_.players)
    if (runsInSession(pid) < session_.runsPer) return false;
  return true;
}

// Pick the next runner: the first player after `after` (in session order,
// wrapping round) who still has runs left. after = 0 starts from the top.
void Brain::advanceNext(uint32_t after) {
  session_.next = 0;
  const std::vector<uint32_t>& ps = session_.players;
  if (!session_.id || ps.empty()) return;
  size_t start = 0;
  for (size_t i = 0; i < ps.size(); i++)
    if (ps[i] == after) start = i + 1;
  // Fewest runs first keeps everyone level if the coach jumped around.
  int fewest = 1 << 30;
  for (uint32_t pid : ps) fewest = std::min(fewest, runsInSession(pid));
  if (session_.runsPer && fewest >= session_.runsPer) return;  // complete
  for (size_t k = 0; k < ps.size(); k++) {
    uint32_t pid = ps[(start + k) % ps.size()];
    if (runsInSession(pid) == fewest) {
      session_.next = pid;
      return;
    }
  }
}

void Brain::setEpoch(uint64_t epochMs, uint64_t now) {
  epochMsAtSet_ = epochMs;
  epochSetAtUs_ = now;
  epochSet_ = true;
}

uint32_t Brain::epochNow(uint64_t now) const {
  if (!epochSet_) return 0;
  return (uint32_t)((epochMsAtSet_ + (now - epochSetAtUs_) / 1000) / 1000);
}

// ---------------------------------------------------------------- run state machine

void Brain::enterReady(uint64_t now) {
  phase_ = Ready;
  runner_ = 0;
  updateDisplay();
  broadcastState(now);
}

void Brain::onStartBreak(uint64_t t, uint64_t now, bool test) {
  if (phase_ != Ready) return;
  if (!test && !session_.next) return;  // no session, or everyone has finished
  if (t > now) t = now;  // clock estimate can't put the start in the future
  phase_ = Running;
  startUs_ = t;
  runner_ = session_.id ? session_.next : 0;
  updateDisplay();
  broadcastState(now);
}

void Brain::onFinishBreak(uint64_t t, uint64_t now) {
  if (phase_ != Running) return;
  if (t <= startUs_) return;
  uint64_t us = t - startUs_;
  if (us < (uint64_t)settings_.minRunMs * 1000) return;
  // Round to the nearest millisecond.
  finishRun((uint32_t)((us + 500) / 1000), now);
}

void Brain::finishRun(uint32_t timeMs, uint64_t now) {
  phase_ = Result;
  resultAt_ = now;
  oldSession_ = false;

  Recent rec{0, runner_, timeMs, 0, false};
  if (runner_ && session_.id) {
    Run r;
    r.id = nextRunId_++;
    r.epoch = epochNow(now);
    r.session = session_.id;
    r.player = runner_;
    r.distance = session_.distance;
    r.runNo = (uint16_t)(runsInSession(runner_) + 1);
    r.timeMs = timeMs;
    uint32_t before = bestTime(runner_, r.distance, 0);
    runs_.push_back(r);
    appendRun(r);
    saveMeta();
    rec.runId = r.id;
    rec.runNo = r.runNo;
    rec.pb = before == 0 || timeMs < before;
    advanceNext(runner_);
    saveSession();
  }
  recent_.push_back(rec);
  if (recent_.size() > kRecentMax) recent_.erase(recent_.begin());
  last_ = rec;
  haveLast_ = true;

  host_.beep(rec.pb ? Beep::PB : Beep::Finish);
  updateDisplay();
  broadcastState(now);
}

void Brain::tick(uint64_t now) {
  if (phase_ == Running && now - startUs_ > (uint64_t)settings_.maxRunMs * 1000) {
    host_.beep(Beep::Error);
    enterReady(now);
  } else if (phase_ == Result && now - resultAt_ > (uint64_t)settings_.cooldownMs * 1000) {
    enterReady(now);
  }
}

void Brain::setGates(const GateStatus& start, const GateStatus& finish, uint64_t now) {
  bool changed = start != start_ || finish != finish_;
  start_ = start;
  finish_ = finish;
  if (changed) host_.broadcast(gatesJson());

  // The break that started this run never cleared, so the gate was knocked or
  // something is in the way: a sprinter is through the beam in a moment. A
  // later break (the next runner stepping up too close) doesn't count.
  const uint64_t slack = 100000;
  if (phase_ == Running && start_.linked && start_.blocked &&
      start_.brokenSinceUs + slack >= startUs_ && start_.brokenSinceUs <= startUs_ + slack) {
    host_.beep(Beep::Error);
    enterReady(now);
  } else if (changed) {
    updateDisplay();
  }
}

DisplayInfo Brain::beamStatus(const GateStatus& gate) const {
  DisplayInfo di;
  di.text = gate.broken ? "NO BEAM" : "BEAM OK";
  di.words = true;
  return di;
}

// Works out what both panels show, and tells the host about any change.
void Brain::updateDisplay() {
  DisplayInfo fin, sta;
  switch (phase_) {
    case Ready:
      if (session_.next) {
        fin.text = sta.text = playerName(session_.next);
        // Don't send anyone off on a gate that won't trigger.
        if (start_.blocked || finish_.blocked) {
          sta.text = start_.blocked ? "CHECK BEAM" : "CHECK FINISH";
          sta.words = true;
        }
      } else if (session_.id && !oldSession_) {
        fin.text = sta.text = "DONE";
      } else {  // setting up: help line up the sensors
        fin = beamStatus(finish_);
        sta = beamStatus(start_);
      }
      break;
    case Running:
      fin.mode = DisplayInfo::Running;
      fin.startUs = startUs_;
      sta.text = "WAIT";
      break;
    case Result:
      fin.mode = sta.mode = DisplayInfo::Result;
      fin.timeMs = sta.timeMs = last_.timeMs;
      fin.pb = last_.pb && last_.runId;  // the start panel only shows the time to beat
      break;
  }
  if (!everShown_ || !(fin == shown_)) host_.display(fin);
  if (!everShown_ || !(sta == startShown_)) host_.startDisplay(sta);
  shown_ = fin;
  startShown_ = sta;
  everShown_ = true;

  if (armed() != wasArmed_) {
    wasArmed_ = armed();
    host_.armedChanged(wasArmed_);
  }
}

// ---------------------------------------------------------------- JSON out

std::string Brain::gatesJson() const {
  JsonDocument d;
  d["t"] = "gates";
  JsonObject s = d["start"].to<JsonObject>();
  s["linked"] = start_.linked;
  s["broken"] = start_.broken;
  s["blocked"] = start_.blocked;
  s["errUs"] = start_.syncErrUs;
  JsonObject f = d["finish"].to<JsonObject>();
  f["broken"] = finish_.broken;
  f["blocked"] = finish_.blocked;
  return toJson(d);
}

void Brain::broadcastState(uint64_t now) { host_.broadcast(stateJson(now)); }

std::string Brain::stateJson(uint64_t now) const {
  JsonDocument d;
  d["t"] = "state";
  static const char* names[] = {"ready", "running", "result"};
  d["phase"] = names[phase_];
  if (phase_ == Running) {
    d["elapsedMs"] = (uint32_t)((now - startUs_) / 1000);
    d["runner"] = runner_;
  }
  d["epochKnown"] = epochSet_;

  if (haveLast_) {
    JsonObject l = d["last"].to<JsonObject>();
    l["id"] = last_.runId;
    l["player"] = last_.player;
    l["timeMs"] = last_.timeMs;
    l["pb"] = last_.pb && last_.runId;
    l["runNo"] = last_.runNo;
  }

  JsonArray rec = d["recent"].to<JsonArray>();
  for (auto it = recent_.rbegin(); it != recent_.rend(); ++it) {
    JsonObject o = rec.add<JsonObject>();
    o["id"] = it->runId;
    o["player"] = it->player;
    o["timeMs"] = it->timeMs;
    o["runNo"] = it->runNo;
    o["pb"] = it->pb && it->runId;
  }

  if (session_.id) {
    JsonObject s = d["session"].to<JsonObject>();
    s["id"] = session_.id;
    s["distance"] = session_.distance;
    s["runsPer"] = session_.runsPer;
    s["next"] = session_.next;
    s["complete"] = sessionComplete();
    JsonArray rows = s["rows"].to<JsonArray>();
    for (uint32_t pid : session_.players) {
      JsonObject row = rows.add<JsonObject>();
      row["player"] = pid;
      JsonArray times = row["times"].to<JsonArray>();
      uint32_t best = 0;
      uint64_t sum = 0;
      int n = 0;
      for (const Run& r : runs_) {
        if (r.session != session_.id || r.player != pid) continue;
        times.add(r.timeMs);
        if (!best || r.timeMs < best) best = r.timeMs;
        sum += r.timeMs;
        n++;
      }
      if (n) {
        row["best"] = best;
        row["avg"] = (uint32_t)((sum + n / 2) / n);
      }
      uint32_t before = bestTime(pid, session_.distance, session_.id);
      if (before) row["prevBest"] = before;
      row["pb"] = n > 0 && (before == 0 || best < before);
    }
  }

  JsonArray ps = d["players"].to<JsonArray>();
  for (const Player& p : players_) {
    JsonObject o = ps.add<JsonObject>();
    o["id"] = p.id;
    o["name"] = p.name;
    o["active"] = p.active;
  }

  JsonObject c = d["settings"].to<JsonObject>();
  c["apSsid"] = settings_.apSsid;
  c["apPass"] = settings_.apPass;
  c["homeSsid"] = settings_.homeSsid;
  c["homePass"] = settings_.homePass.empty() ? "" : kMask;
  c["sheetUrl"] = settings_.sheetUrl;
  c["sheetKey"] = settings_.sheetKey;
  c["sensorInvert"] = settings_.sensorInvert;
  c["minRunMs"] = settings_.minRunMs;
  c["maxRunMs"] = settings_.maxRunMs;
  c["cooldownMs"] = settings_.cooldownMs;
  c["brightness"] = settings_.brightness;
  c["defaultDistance"] = settings_.defaultDistance;

  JsonObject sy = d["sync"].to<JsonObject>();
  sy["unsynced"] = (uint32_t)unsyncedCount();
  sy["status"] = syncStatus_;

  return toJson(d);
}

std::string Brain::exportCsv() const {
  std::string out = "run_id,epoch,session,player,distance_m,run_no,time_s\n";
  char buf[64];
  for (const Run& r : runs_) {
    std::string name = playerName(r.player);
    for (char& c : name)
      if (c == ',' || c == '"' || c == '\n') c = ' ';
    snprintf(buf, sizeof(buf), "%u,%u,%u,", (unsigned)r.id, (unsigned)r.epoch, (unsigned)r.session);
    out += buf;
    out += name;
    snprintf(buf, sizeof(buf), ",%u,%u,%u.%03u\n", (unsigned)r.distance, (unsigned)r.runNo,
             (unsigned)(r.timeMs / 1000), (unsigned)(r.timeMs % 1000));
    out += buf;
  }
  return out;
}

// ---------------------------------------------------------------- commands

std::string Brain::handleCommand(const std::string& json, uint64_t now) {
  JsonDocument d;
  if (deserializeJson(d, json)) return errorJson("bad message");
  std::string cmd = d["cmd"] | "";

  if (cmd == "hello") {
    uint64_t epoch = d["epoch"] | (uint64_t)0;
    if (epoch > 1600000000000ULL) setEpoch(epoch, now);
    std::string out = stateJson(now);
    return out;  // the caller also sends gatesJson()
  }

  if (cmd == "newSession") {
    std::vector<uint32_t> ids;
    for (uint32_t id : d["players"].as<JsonArray>())
      if (player(id)) ids.push_back(id);
    if (ids.empty()) return errorJson("Pick at least one player");
    uint16_t dist = d["distance"] | settings_.defaultDistance;
    if (dist == 0 || dist > 400) return errorJson("Distance must be 1-400 m");
    session_ = Session();
    session_.id = nextSessionId_++;
    session_.distance = dist;
    session_.runsPer = d["runsPer"] | 1;
    session_.players = ids;
    oldSession_ = false;
    advanceNext(0);
    recent_.clear();
    haveLast_ = false;
    saveSession();
    saveMeta();
    if (phase_ == Ready) updateDisplay();
    broadcastState(now);
    return "";
  }

  if (cmd == "endSession") {
    session_ = Session();
    saveSession();
    recent_.clear();
    haveLast_ = false;
    if (phase_ == Ready) updateDisplay();
    broadcastState(now);
    return "";
  }

  if (cmd == "setNext") {
    uint32_t id = d["player"] | 0;
    if (!session_.id) return errorJson("No session running");
    if (!player(id)) return errorJson("Unknown player");
    if (std::find(session_.players.begin(), session_.players.end(), id) == session_.players.end())
      session_.players.push_back(id);  // late arrival joins the session
    session_.next = id;
    if (phase_ == Running && runner_ == 0) runner_ = id;  // name a test run in progress
    saveSession();
    if (phase_ == Ready) updateDisplay();
    broadcastState(now);
    return "";
  }

  if (cmd == "skip") {
    if (!session_.id) return "";
    uint32_t cur = session_.next;
    // Move to the next player in order who still has runs left.
    const std::vector<uint32_t>& ps = session_.players;
    size_t start = 0;
    for (size_t i = 0; i < ps.size(); i++)
      if (ps[i] == cur) start = i + 1;
    session_.next = 0;
    for (size_t k = 0; k < ps.size(); k++) {
      uint32_t pid = ps[(start + k) % ps.size()];
      if (session_.runsPer == 0 || runsInSession(pid) < session_.runsPer) {
        session_.next = pid;
        break;
      }
    }
    saveSession();
    if (phase_ == Ready) updateDisplay();
    broadcastState(now);
    return "";
  }

  if (cmd == "deleteRun") {
    uint32_t id = d["id"] | 0;
    auto it = std::find_if(runs_.begin(), runs_.end(), [&](const Run& r) { return r.id == id; });
    if (it == runs_.end()) return errorJson("Run not found");
    uint32_t pid = it->player;
    bool inSession = session_.id && it->session == session_.id;
    runs_.erase(it);
    rewriteRuns();
    recent_.erase(std::remove_if(recent_.begin(), recent_.end(),
                                 [&](const Recent& r) { return r.runId == id; }),
                  recent_.end());
    if (haveLast_ && last_.runId == id) haveLast_ = false;
    if (inSession) {
      session_.next = pid;  // they get to run again
      saveSession();
      if (phase_ == Ready) updateDisplay();
    }
    broadcastState(now);
    return "";
  }

  if (cmd == "cancelRun") {
    if (phase_ == Running) enterReady(now);
    return "";
  }

  if (cmd == "addPlayer") {
    std::string name = trim(d["name"] | "");
    if (name.empty() || name.size() > 24) return errorJson("Name must be 1-24 characters");
    for (const Player& p : players_)
      if (sameName(p.name, name)) return errorJson("That name is already in the squad");
    Player p;
    p.id = nextPlayerId_++;
    p.name = name;
    players_.push_back(p);
    savePlayers();
    saveMeta();
    broadcastState(now);
    return "";
  }

  if (cmd == "updatePlayer") {
    Player* p = player(d["id"] | 0);
    if (!p) return errorJson("Unknown player");
    if (d["name"].is<const char*>()) {
      std::string name = trim(d["name"].as<const char*>());
      if (name.empty() || name.size() > 24) return errorJson("Name must be 1-24 characters");
      for (const Player& q : players_)
        if (q.id != p->id && sameName(q.name, name))
          return errorJson("That name is already in the squad");
      p->name = name;
    }
    if (d["active"].is<bool>()) p->active = d["active"];
    savePlayers();
    if (phase_ == Ready) updateDisplay();
    broadcastState(now);
    return "";
  }

  if (cmd == "history") {
    uint32_t pid = d["player"] | 0;
    JsonDocument r;
    r["t"] = "history";
    r["player"] = pid;
    JsonArray a = r["runs"].to<JsonArray>();
    for (const Run& x : runs_) {
      if (x.player != pid) continue;
      JsonObject o = a.add<JsonObject>();
      o["id"] = x.id;
      o["epoch"] = x.epoch;
      o["session"] = x.session;
      o["distance"] = x.distance;
      o["runNo"] = x.runNo;
      o["timeMs"] = x.timeMs;
    }
    return toJson(r);
  }

  if (cmd == "saveSettings") {
    JsonObject n = d["settings"];
    if (n.isNull()) return errorJson("No settings");
    Settings& c = settings_;
    c.apSsid = n["apSsid"] | c.apSsid;
    std::string apPass = n["apPass"] | c.apPass;
    if (apPass.size() < 8 || apPass.size() > 63)
      return errorJson("Hotspot password must be 8-63 characters");
    c.apPass = apPass;
    c.homeSsid = n["homeSsid"] | c.homeSsid;
    std::string hp = n["homePass"] | kMask;
    if (hp != kMask) c.homePass = hp;
    c.sheetUrl = n["sheetUrl"] | c.sheetUrl;
    c.sheetKey = n["sheetKey"] | c.sheetKey;
    c.sensorInvert = n["sensorInvert"] | c.sensorInvert;
    c.minRunMs = n["minRunMs"] | c.minRunMs;
    c.maxRunMs = n["maxRunMs"] | c.maxRunMs;
    c.cooldownMs = n["cooldownMs"] | c.cooldownMs;
    c.brightness = std::min<int>(15, n["brightness"] | (int)c.brightness);
    c.defaultDistance = n["defaultDistance"] | c.defaultDistance;
    saveSettings();
    host_.settingsChanged();
    broadcastState(now);
    return "";
  }

  if (cmd == "simStart") {
    host_.simulateStart();
    return "";
  }
  if (cmd == "simFinish") {
    host_.simulateFinish();
    return "";
  }
  if (cmd == "syncNow") {
    host_.requestSync();
    return "";
  }

  return errorJson("Unknown command");
}

// ---------------------------------------------------------------- Google Sheets sync

size_t Brain::unsyncedCount() const {
  size_t n = 0;
  for (const Run& r : runs_)
    if (r.id > syncedTo_) n++;
  return n;
}

std::string Brain::buildSyncPayload(size_t maxRuns) {
  JsonDocument d;
  d["key"] = settings_.sheetKey;
  JsonArray a = d["runs"].to<JsonArray>();
  uint32_t upTo = syncedTo_;
  size_t n = 0;
  for (const Run& r : runs_) {
    if (r.id <= syncedTo_) continue;
    if (n == maxRuns) break;
    JsonObject o = a.add<JsonObject>();
    o["id"] = r.id;
    o["epoch"] = r.epoch;
    o["session"] = r.session;
    o["player"] = playerName(r.player);
    o["distance"] = r.distance;
    o["runNo"] = r.runNo;
    o["time"] = r.timeMs / 1000.0;
    upTo = r.id;
    n++;
  }
  JsonArray ps = d["players"].to<JsonArray>();
  for (const Player& p : players_) {
    JsonObject o = ps.add<JsonObject>();
    o["name"] = p.name;
    o["active"] = p.active;
  }
  pendingSyncTo_ = upTo;
  return toJson(d);
}

bool Brain::applySyncResponse(const std::string& body, std::string* err) {
  JsonDocument d;
  if (deserializeJson(d, body)) {
    if (err) *err = "Sheet reply was not JSON (check the script URL)";
    return false;
  }
  if (!(d["ok"] | false)) {
    if (err) *err = std::string("Sheet said: ") + (d["error"] | "unknown error");
    return false;
  }
  syncedTo_ = pendingSyncTo_;
  // Players added in the Sheet appear here; "active" follows the Sheet.
  bool changed = false;
  for (JsonObject o : d["players"].as<JsonArray>()) {
    std::string name = trim(o["name"] | "");
    if (name.empty() || name.size() > 24) continue;
    bool active = o["active"] | true;
    Player* found = nullptr;
    for (Player& p : players_)
      if (sameName(p.name, name)) found = &p;
    if (!found) {
      Player p;
      p.id = nextPlayerId_++;
      p.name = name;
      p.active = active;
      players_.push_back(p);
      changed = true;
    } else if (found->active != active) {
      found->active = active;
      changed = true;
    }
  }
  if (changed) savePlayers();
  saveMeta();
  return true;
}

void Brain::setSyncStatus(const std::string& s) { syncStatus_ = s; }
