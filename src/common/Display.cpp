#include "Display.h"

#include "Config.h"

// Bit-banged ("software") SPI rather than the hardware SPI port. The library
// drives hardware SPI at a fixed 8 MHz, which is too fast for a 5 V MAX7219
// chain fed 3.3 V signals over jumper wires: the first module works, the rest
// show garbage. Software SPI is slower with clean edges, and still updates
// the whole display in a couple of milliseconds.
static MD_Parola matrix(MATRIX_HARDWARE, PIN_MATRIX_DIN, PIN_MATRIX_CLK, PIN_MATRIX_CS, MATRIX_MODULES);

static void formatTime(char* out, size_t n, uint32_t ms, bool tenths) {
  if (tenths) snprintf(out, n, "%u.%u", (unsigned)(ms / 1000), (unsigned)(ms % 1000 / 100));
  else snprintf(out, n, "%u.%02u", (unsigned)(ms / 1000), (unsigned)(ms % 1000 / 10));
}

void Display::begin(uint8_t brightness) {
  matrix.begin();
  brightness_ = brightness;
  matrix.setIntensity(brightness);
  matrix.setTextAlignment(PA_CENTER);
  matrix.displayClear();
  shown_[0] = 0;
  showText("HELLO");
}

void Display::setBrightness(uint8_t b) {
  brightness_ = b > 15 ? 15 : b;
  matrix.setIntensity(brightness_);
}

// Re-send every MAX7219 setting and redraw. A glitch on the data wires can
// flip a module into test mode (all LEDs on), change how many rows it shows,
// or shift the picture along the chain; this puts it right within a second.
void Display::refreshConfig() {
  MD_MAX72XX* mx = matrix.getGraphicObject();
  mx->control(MD_MAX72XX::TEST, MD_MAX72XX::OFF);
  mx->control(MD_MAX72XX::DECODE, MD_MAX72XX::OFF);
  mx->control(MD_MAX72XX::SCANLIMIT, MAX_SCANLIMIT);
  mx->control(MD_MAX72XX::SHUTDOWN, MD_MAX72XX::OFF);
  mx->control(MD_MAX72XX::INTENSITY, brightness_);
  if (!scrolling_) shown_[0] = 0;  // forces a full redraw of static text
}

void Display::showText(const char* text) {
  if (strcmp(text, shown_) == 0) return;
  strncpy(shown_, text, sizeof(shown_) - 1);
  shown_[sizeof(shown_) - 1] = 0;
  matrix.displayClear();
  // Text wider than the display scrolls; otherwise it's shown centred.
  scrolling_ = matrix.getTextColumns(shown_) > MATRIX_MODULES * 8;
  if (scrolling_) {
    matrix.displayText(shown_, PA_LEFT, 40, 600, PA_SCROLL_LEFT, PA_SCROLL_LEFT);
  } else {
    matrix.setTextAlignment(PA_CENTER);
    matrix.print(shown_);
  }
}

void Display::show(const DisplayInfo& info) {
  info_ = info;
  pbPhase_ = false;
  lastMs_ = 0;
  scrolling_ = false;
  shown_[0] = 0;
  update(0);
}

void Display::update(uint64_t nowUs) {
  uint32_t ms = millis();
  if (ms - lastRefreshMs_ >= 1000) {
    lastRefreshMs_ = ms;
    refreshConfig();
  }
  switch (info_.mode) {
    case DisplayInfo::Message: {
      // Upper case reads better on an 8-pixel-high display.
      size_t i = 0;
      for (; i < sizeof(buf_) - 1 && info_.text[i]; i++) buf_[i] = toupper((unsigned char)info_.text[i]);
      buf_[i] = 0;
      char* space = info_.words ? strchr(buf_, ' ') : nullptr;
      if (space) {  // two words: flash them in turn, 0.7 s each
        if (lastMs_ == 0 || ms - lastMs_ >= 700) {
          word_ = lastMs_ == 0 ? 0 : !word_;
          lastMs_ = ms ? ms : 1;
        }
        *space = 0;
        showText(word_ ? space + 1 : buf_);
      } else {
        showText(buf_);
      }
      break;
    }
    case DisplayInfo::Running:
      if (ms - lastMs_ >= 50 && nowUs > info_.startUs) {
        lastMs_ = ms;
        formatTime(buf_, sizeof(buf_), (uint32_t)((nowUs - info_.startUs) / 1000), true);
        showText(buf_);
      }
      break;
    case DisplayInfo::Result:
      // A PB alternates the time (1.5 s) with "PB!" (0.7 s).
      if (lastMs_ == 0 || (info_.pb && ms - lastMs_ >= (pbPhase_ ? 1500u : 700u))) {
        lastMs_ = ms ? ms : 1;
        pbPhase_ = info_.pb ? !pbPhase_ : true;
      }
      if (!pbPhase_) {
        showText("PB!");
      } else {
        formatTime(buf_, sizeof(buf_), info_.timeMs, false);
        showText(buf_);
      }
      break;
  }
  if (scrolling_ && matrix.displayAnimate()) matrix.displayReset();
}
