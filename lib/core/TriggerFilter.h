// TriggerFilter: turns raw beam edges into clean "beam broken" triggers.
//
// * The trigger time is the moment the beam was first broken (the edge time
//   captured in the interrupt), so filtering adds no timing error.
// * A break must last at least confirmUs to count, which rejects electrical
//   glitches. A leg blocks a beam for tens of milliseconds.
// * After a trigger, further breaks are ignored for lockoutUs: with a low
//   beam, each leg breaks it as the runner passes and only the first counts.
// * blocked() reports a beam that has been broken for a long time, which
//   usually means the sensor and reflector are out of line.
//
// Portable C++ (no Arduino dependencies) so it can be unit tested on a PC.
#pragma once
#include <stdint.h>

class TriggerFilter {
 public:
  uint32_t confirmUs = 3000;     // 3 ms
  uint32_t lockoutUs = 1500000;  // 1.5 s
  uint32_t blockedUs = 2000000;  // 2 s

  // Feed every edge in time order. broken = true when the beam is broken.
  void onEdge(bool broken, uint64_t t) {
    if (broken == broken_) return;
    broken_ = broken;
    if (broken) {
      brokenSince_ = t;
      pending_ = true;
    } else if (pending_) {
      // Beam cleared again. Keep the break only if it lasted long enough.
      if (t - brokenSince_ >= confirmUs) confirm(brokenSince_, false);
      pending_ = false;
    }
  }

  // Call often. Returns true (and the break time) when a trigger is confirmed.
  // *simulated says whether it came from inject() rather than the beam.
  bool poll(uint64_t now, uint64_t* triggerAt, bool* simulated = nullptr) {
    if (pending_ && broken_ && now - brokenSince_ >= confirmUs) {
      pending_ = false;
      confirm(brokenSince_, false);
    }
    if (ready_) {
      ready_ = false;
      *triggerAt = readyAt_;
      if (simulated) *simulated = readySim_;
      return true;
    }
    return false;
  }

  // Simulated break (test button). Still obeys the lockout.
  void inject(uint64_t t) { confirm(t, true); }

  bool broken() const { return broken_; }
  uint64_t brokenSince() const { return broken_ ? brokenSince_ : 0; }
  bool blocked(uint64_t now) const { return broken_ && now - brokenSince_ >= blockedUs; }

 private:
  void confirm(uint64_t t, bool simulated) {
    if (hasTriggered_ && t - lastTrigger_ < lockoutUs) return;
    hasTriggered_ = true;
    lastTrigger_ = t;
    ready_ = true;
    readyAt_ = t;
    readySim_ = simulated;
  }

  bool broken_ = false;
  bool pending_ = false;
  uint64_t brokenSince_ = 0;
  bool hasTriggered_ = false;
  uint64_t lastTrigger_ = 0;
  bool ready_ = false;
  uint64_t readyAt_ = 0;
  bool readySim_ = false;
};
