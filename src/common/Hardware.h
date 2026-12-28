// Small drivers shared by both gates: beam sensor, buzzer, status LED, radio.
#pragma once
#include <Arduino.h>

#include "Brain.h"  // for Beep
#include "Protocol.h"
#include "TriggerFilter.h"

// Beam sensor on a GPIO interrupt, plus the BOOT button as a test trigger.
// Edges are timestamped in the interrupt with the microsecond timer.
class BeamSensor {
 public:
  void begin(uint8_t pin, bool invert);
  void setInvert(bool invert);
  // Call every loop. Returns true with the break time when the beam is broken.
  // *simulated is set for the BOOT button and simulate().
  bool poll(uint64_t now, uint64_t* breakAt, bool* simulated = nullptr);
  void simulate(uint64_t t) { filter_.inject(t); }
  bool broken() const { return filter_.broken(); }
  bool blocked(uint64_t now) const { return filter_.blocked(now); }
  uint64_t brokenSince() const { return filter_.brokenSince(); }

 private:
  bool levelIsBroken(int level) const { return (level == SENSOR_BROKEN_LEVEL) != invert_; }
  TriggerFilter filter_;
  uint8_t pin_ = 0;
  bool invert_ = false;
  bool buttonDown_ = false;
  uint32_t buttonChangedMs_ = 0;
};

// Active buzzer module (low level = sound) playing short patterns.
class Buzzer {
 public:
  void begin(uint8_t pin);
  void play(Beep b);
  void update();

 private:
  void set(bool on) { digitalWrite(pin_, on ? LOW : HIGH); }
  uint8_t pin_ = 0;
  const uint16_t* pattern_ = nullptr;  // on, off, on, off ... 0-terminated (ms)
  uint8_t step_ = 0;
  uint32_t stepAt_ = 0;
};

// The board's RGB LED.
class StatusLed {
 public:
  void set(uint8_t r, uint8_t g, uint8_t b, bool blink = false);
  void update();

 private:
  uint8_t r_ = 0, g_ = 0, b_ = 0;
  bool blink_ = false, lit_ = false, dirty_ = true;
  uint32_t lastToggle_ = 0;
};

// ESP-NOW wrapper. Received packets are timestamped in the callback and
// queued for loop().
namespace Radio {
bool begin(bool apInterface);  // finish uses the hotspot interface, start the station one
bool receive(RxPacket* out);
void addPeer(const uint8_t* mac);
bool send(const uint8_t* mac, const void* data, size_t len);  // mac = nullptr: broadcast
}  // namespace Radio
