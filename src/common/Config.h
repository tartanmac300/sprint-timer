// Pins and fixed settings shared by both gates.
// See docs/wiring.md for which screw terminal each pin is.
#pragma once

// ---- Pins (ESP32-S3-N16R8 DevKitC-1 style 44-pin board) ----
#define PIN_SENSOR 4       // E3F sensor black (signal) wire
#define PIN_BUZZER 5       // active buzzer module I/O pin (low = sound)
#define PIN_BOOT_BUTTON 0  // the board's BOOT button: press = simulated beam break
#define PIN_RGB_LED 48     // onboard RGB LED (some boards use 38: change here)

// MAX7219 4-in-1 LED matrix, wired the same on both gates (driven by software SPI).
#define PIN_MATRIX_DIN 11  // MOSI
#define PIN_MATRIX_CLK 12  // SCK
#define PIN_MATRIX_CS 10
#define MATRIX_MODULES 4
// Most blue 4-in-1 modules are FC16. If text is mirrored or jumbled try
// MD_MAX72XX::GENERIC_HW or MD_MAX72XX::PAROLA_HW.
#define MATRIX_HARDWARE MD_MAX72XX::FC16_HW

// ---- Sensor ----
// The E3F-R2N1 is NPN normally-open. Its signal wire sits at 12 V when the beam
// is clear, so it needs a diode before the pin (docs/wiring.md). It pulls the signal wire to GND while
// the beam is broken, and the ESP32's internal pull-up holds it high when
// the beam is clear. If the app shows the beam the wrong way round, tick
// "Invert sensor" in the app's settings (no reflashing needed).
#define SENSOR_BROKEN_LEVEL LOW

// ---- Radio ----
#define AP_CHANNEL 1                // Wi-Fi channel of the finish unit's hotspot
#define LINK_MAGIC 0x53505431UL     // "SPT1": ignore other ESP-NOW traffic
#define PING_INTERVAL_MS 250
#define LINK_TIMEOUT_MS 1500
