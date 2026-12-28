// Brain: everything the finish unit decides, independent of the hardware.
//
// It owns the run state machine (ready -> running -> result -> ready),
// sessions, players, the run history and personal bests, settings, and the
// JSON messages exchanged with the phone web app. The firmware feeds it beam
// breaks and web socket messages; the PC simulator and the unit tests feed it
// the same way. All times are microseconds on the finish unit's clock.
#pragma once
#include <stdint.h>

#include <map>
#include <string>
#include <vector>

#include "Storage.h"

enum class Beep : uint8_t { Ready, Finish, PB, Error };

struct DisplayInfo {
  enum Mode : uint8_t { Message, Running, Result } mode = Message;
  std::string text;      // Message: what to show (e.g. next runner's name)
  uint64_t startUs = 0;  // Running: when the clock started
  uint32_t timeMs = 0;   // Result: the time
  bool pb = false;       // Result: a new personal best
  bool words = false;    // Message: too wide to fit, so flash one word at a time
  bool operator==(const DisplayInfo& o) const {
    return mode == o.mode && text == o.text && startUs == o.startUs && timeMs == o.timeMs &&
           pb == o.pb && words == o.words;
  }
};

struct GateStatus {
  bool linked = false;   // start gate only: radio link is up and clocks synced
  bool broken = false;   // beam currently broken
  bool blocked = false;  // beam broken for a long time (misaligned?)
  uint32_t syncErrUs = 0;
  uint64_t brokenSinceUs = 0;  // when the current break began (finish clock), 0 if clear
  bool operator!=(const GateStatus& o) const {
    return linked != o.linked || broken != o.broken || blocked != o.blocked;
  }
};

struct Settings {
  std::string apSsid = "SprintTimer";
  std::string apPass = "sprinttimer";
  std::string homeSsid;
  std::string homePass;
  std::string sheetUrl;
  std::string sheetKey;
  bool sensorInvert = false;  // flip if the sensor reports broken/clear the wrong way round
  uint32_t minRunMs = 1500;   // finish breaks sooner than this after the start are ignored
  uint32_t maxRunMs = 30000;  // a run with no finish after this is cancelled
  uint32_t cooldownMs = 2000; // time the result stays up before re-arming
  uint8_t brightness = 4;     // LED display 0-15
  uint16_t defaultDistance = 30;
};

struct Player {
  uint32_t id = 0;
  std::string name;
  bool active = true;
};

struct Run {
  uint32_t id = 0;
  uint32_t epoch = 0;  // seconds since 1970, 0 if the clock was not set
  uint32_t session = 0;
  uint32_t player = 0;
  uint16_t distance = 0;
  uint16_t runNo = 0;
  uint32_t timeMs = 0;
};

struct Session {
  uint32_t id = 0;  // 0 = no session
  uint16_t distance = 30;
  uint16_t runsPer = 1;  // 0 = unlimited
  std::vector<uint32_t> players;
  uint32_t next = 0;  // player id up next, 0 = none
};

class BrainHost {
 public:
  virtual ~BrainHost() {}
  virtual void broadcast(const std::string& msg) = 0;
  virtual void beep(Beep) {}
  virtual void armedChanged(bool) {}
  virtual void display(const DisplayInfo&) {}       // the finish gate's panel
  virtual void startDisplay(const DisplayInfo&) {}  // the start gate's panel
  virtual void simulateStart() {}
  virtual void simulateFinish() {}
  virtual void requestSync() {}
  virtual void settingsChanged() {}
};

class Brain {
 public:
  enum Phase : uint8_t { Ready, Running, Result };

  Brain(Storage& storage, BrainHost& host) : st_(storage), host_(host) {}

  void begin(uint64_t now);

  // A message from the phone. Returns a reply for that phone only, or "".
  std::string handleCommand(const std::string& json, uint64_t now);

  // Beam breaks only start the clock while a session has someone up next.
  // test = a simulated break (app or BOOT button), which always works.
  void onStartBreak(uint64_t t, uint64_t now, bool test = false);
  void onFinishBreak(uint64_t t, uint64_t now);
  void tick(uint64_t now);
  void setGates(const GateStatus& start, const GateStatus& finish, uint64_t now);

  std::string stateJson(uint64_t now) const;
  std::string gatesJson() const;
  std::string exportCsv() const;  // every run, for download / backup

  Phase phase() const { return phase_; }
  // The next runner can go: someone is up next and neither beam is blocked.
  bool armed() const {
    return phase_ == Ready && session_.next && !start_.blocked && !finish_.blocked;
  }
  const Settings& settings() const { return settings_; }
  const Session& session() const { return session_; }
  const std::vector<Run>& runs() const { return runs_; }
  const std::vector<Player>& players() const { return players_; }

  void setEpoch(uint64_t epochMs, uint64_t now);
  bool epochKnown() const { return epochSet_; }
  uint32_t epochNow(uint64_t now) const;

  // Google Sheets sync (the firmware does the HTTP).
  size_t unsyncedCount() const;
  std::string buildSyncPayload(size_t maxRuns);
  bool applySyncResponse(const std::string& body, std::string* err);
  void setSyncStatus(const std::string& s);

 private:
  struct Recent {
    uint32_t runId;  // 0 = test run (no session or no runner), not saved
    uint32_t player;
    uint32_t timeMs;
    uint16_t runNo;
    bool pb;
  };

  void load();
  void saveSettings();
  void savePlayers();
  void saveSession();
  void saveMeta();
  void rewriteRuns();
  void appendRun(const Run& r);

  void enterReady(uint64_t now);
  void finishRun(uint32_t timeMs, uint64_t now);
  void broadcastState(uint64_t now);
  void updateDisplay();
  DisplayInfo beamStatus(const GateStatus& gate) const;
  void advanceNext(uint32_t after);
  bool sessionComplete() const;
  int runsInSession(uint32_t player) const;
  uint32_t bestTime(uint32_t player, uint16_t distance, uint32_t excludeSession) const;
  const Player* player(uint32_t id) const;
  Player* player(uint32_t id);
  std::string playerName(uint32_t id) const;

  Storage& st_;
  BrainHost& host_;
  Settings settings_;
  std::vector<Player> players_;
  std::vector<Run> runs_;
  std::vector<Recent> recent_;
  Session session_;

  uint32_t nextRunId_ = 1;
  uint32_t nextPlayerId_ = 1;
  uint32_t nextSessionId_ = 1;
  uint32_t syncedTo_ = 0;
  uint32_t pendingSyncTo_ = 0;
  std::string syncStatus_;

  Phase phase_ = Ready;
  uint64_t startUs_ = 0;
  uint64_t resultAt_ = 0;
  uint32_t runner_ = 0;
  bool haveLast_ = false;
  Recent last_{};

  GateStatus start_, finish_;

  DisplayInfo shown_, startShown_;  // what the two panels were last told to show
  bool everShown_ = false;
  bool wasArmed_ = false;
  bool oldSession_ = false;  // finished before the last power-on: show setup, not "DONE"

  uint64_t epochMsAtSet_ = 0;
  uint64_t epochSetAtUs_ = 0;
  bool epochSet_ = false;
};
