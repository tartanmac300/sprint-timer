// A gate's 32x8 LED matrix. Brain::updateDisplay() decides what each gate shows.
//   Message: a name or status (scrolls if too long, or flashes word by word)
//   Running: running clock in tenths, e.g. "4.3"
//   Result:  the time in hundredths, e.g. "4.37"; alternates with "PB!" for a personal best
#pragma once
#include <MD_MAX72xx.h>
#include <MD_Parola.h>

#include "Brain.h"

class Display {
 public:
  void begin(uint8_t brightness);
  void setBrightness(uint8_t b);
  void show(const DisplayInfo& info);
  void update(uint64_t nowUs);

 private:
  void showText(const char* text);
  void refreshConfig();
  DisplayInfo info_;
  char buf_[40];
  char shown_[40];
  bool scrolling_ = false;
  uint32_t lastMs_ = 0;
  uint32_t lastRefreshMs_ = 0;
  uint8_t brightness_ = 4;
  bool pbPhase_ = false;
  uint8_t word_ = 0;  // Message with words set: which one is showing
};
