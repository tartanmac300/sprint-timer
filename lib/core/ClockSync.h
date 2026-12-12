// ClockSync: estimates the offset between the start unit's clock and the
// finish unit's clock, so a beam break timestamped on the start unit can be
// converted to the finish unit's timeline.
//
// The finish unit sends PING(t1) every 250 ms. The start unit replies with
// PONG(t1, t2) where t2 is its own clock when the ping arrived. The finish
// unit notes t3 when the pong arrives. Assuming the radio delay is roughly
// symmetric:
//
//     offset = t2 - (t1 + t3) / 2        (start clock minus finish clock)
//
// Radio delay varies by a millisecond or two, so we keep a window of recent
// samples and use the one with the smallest round trip: its error is at most
// half its round-trip time, typically well under 1 ms.
//
// Portable C++ (no Arduino dependencies) so it can be unit tested on a PC.
#pragma once
#include <stdint.h>

class ClockSync {
 public:
  static const int kSlots = 24;           // 24 x 250 ms = 6 s of history
  static const uint32_t kMaxRttUs = 30000;  // ignore pongs slower than 30 ms
  static const uint64_t kWindowUs = 8000000; // only trust samples < 8 s old

  // t1, t3: finish clock (us). t2: start clock (us).
  void addSample(uint64_t t1, uint64_t t2, uint64_t t3) {
    if (t3 < t1) return;
    uint64_t rtt = t3 - t1;
    if (rtt > kMaxRttUs) return;
    Sample& s = samples_[head_];
    s.offset = (int64_t)t2 - (int64_t)(t1 + rtt / 2);
    s.rtt = (uint32_t)rtt;
    s.at = t3;
    head_ = (head_ + 1) % kSlots;
    if (count_ < kSlots) count_++;
  }

  // True if there is at least one recent sample.
  bool valid(uint64_t now) const { return best(now) != nullptr; }

  // Offset (start clock minus finish clock) in microseconds.
  int64_t offset(uint64_t now) const {
    const Sample* s = best(now);
    return s ? s->offset : 0;
  }

  // Worst-case error of the current estimate (half the best round trip).
  uint32_t errorUs(uint64_t now) const {
    const Sample* s = best(now);
    return s ? s->rtt / 2 : 0xFFFFFFFF;
  }

  // Convert a start-unit timestamp into finish-unit time.
  uint64_t toLocal(uint64_t remoteUs, uint64_t now) const {
    return (uint64_t)((int64_t)remoteUs - offset(now));
  }

  void reset() { count_ = 0; head_ = 0; }

 private:
  struct Sample {
    int64_t offset;
    uint32_t rtt;
    uint64_t at;
  };

  const Sample* best(uint64_t now) const {
    const Sample* b = nullptr;
    for (int i = 0; i < count_; i++) {
      const Sample& s = samples_[i];
      if (now > s.at && now - s.at > kWindowUs) continue;
      if (!b || s.rtt < b->rtt) b = &s;
    }
    return b;
  }

  Sample samples_[kSlots];
  int head_ = 0;
  int count_ = 0;
};
