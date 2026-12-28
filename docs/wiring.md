# Wiring

Screwdriver only: everything goes into screw terminals or onto jumper-wire pins.
The pins are set in [`src/common/Config.h`](../src/common/Config.h).
A phone-friendly version with diagrams and a power-up checklist:
https://claude.ai/artifact/PFrrHootCKQLAnpy67DL8t

Wire with the power bank unplugged. Never put more than 3.3 V on a GPIO terminal,
and never put 12 V on any board terminal.

## Before connecting the sensor's black wire

1. **Test the sensor on its own.** The E3F-R2N1s need 12 V (tested 15 Dec 2026: dark on 5 V).
   Tape up the black wire, put brown on the barrel adapter **+** and blue on **−**, and plug the
   boost cable into the power bank. The light on the back is on when the sensor can't see its
   reflector and off when it can: hold the reflector in front, then pass a hand through the beam.
2. **Fit a diode in the black wire.** Measured 25 Dec 2026, black to blue: about 0.5 V with the
   beam blocked and about **12 V with it clear**. 12 V would damage GPIO 4, so the black wire
   never goes straight to the board. Use one small Schottky diode per sensor: **BAT85**
   (1N5819 also works). Not an ordinary 1N4148 or 1N4007: they drop too much voltage for the
   board to read "blocked" reliably.
   - **Striped** end to the sensor's **black** wire (a screw connector block does it, no solder).
   - **Plain** end into **GPIO 4**. The wrong way round puts 12 V on the board.
   - Before plugging the sensor in, check the direction with a meter on diode test: red probe on
     the GPIO 4 end and black probe on the striped end shows about 0.2-0.4; swapped shows no reading.
   - With everything powered, GPIO 4 to G should read about 3.3 V clear and under 0.8 V blocked.

   The diode blocks the 12 V, and the board's own pull-up supplies the 3.3 V. This works whichever
   way the sensor makes its 12 V, which a pair of divider resistors might not.

## Both gates

| From | To (ESP32-S3 screw-terminal adapter / barrel adapter) |
|---|---|
| Sensor **brown** (+) | Barrel adapter **+** (12 V from the USB boost cable). Never a board terminal |
| Sensor **blue** (−) | Barrel adapter **−** |
| Ground link wire | Barrel adapter **−** to a **G** terminal (shared ground, needed to read the signal) |
| Sensor **black** (signal) | Diode (stripe towards the sensor), then **GPIO 4** |
| Buzzer **VCC** | **3V3** |
| Buzzer **GND** | **G** |
| Buzzer **I/O** | **GPIO 5** |
| ESP32 power | USB-C from the power bank |

No resistor is needed on the sensor signal: the firmware turns on the ESP32's internal pull-up.
The diode keeps the sensor's 12 V away from the board. Blocked reads low and clear reads high,
which is what the firmware expects. If the app shows the beam the wrong way round, tick
**Invert sensor** in the app's settings.

## LED display (MAX7219 4-in-1, 32x8), same on both gates

| Display pin | ESP32-S3 |
|---|---|
| VCC | **3V3** (the second 3V3 terminal; the buzzer has the first) |
| GND | **G** |
| DIN | **GPIO 11** |
| CS | **GPIO 10** |
| CLK | **GPIO 12** |

Use the pins on the end of the display marked DIN (the other end is DOUT).

VCC on 3V3 (not 5V) lets the MAX7219 read the ESP32's 3.3 V signals reliably; on 5V
only the first panel worked on the bench. If the display shows random dots, check the five
wires are firmly on and as short as practical.

Suggested jumper colours: red = 3V3, black = G, yellow = buzzer I/O, green = DIN,
orange = CS, purple = CLK.

## On the board itself

| | |
|---|---|
| **BOOT** button (GPIO 0) | Press = simulated beam break (bench testing) |
| RGB LED (GPIO 48) | Status, see below. Some boards use GPIO 38: change `PIN_RGB_LED` in Config.h if it stays dark |
| USB-C ports | Use the one marked **COM** / UART for uploading and the serial monitor |

### Status LED

| Colour | Start gate | Finish gate |
|---|---|---|
| Blue, blinking | Looking for the finish gate | Start gate not connected |
| Green | Ready: next runner can go | Ready |
| Dim white | No session, run in progress or result showing | No session, run in progress or result showing |
| Red | Beam broken (or sensor not lined up) | Beam broken (or sensor not lined up) |
| Purple | | Syncing to Google Sheets |

## Enclosure notes

Both boxes can be identical: sensor through the front wall, buzzer grille, USB-C slot,
power bank inside. Both boxes have a display window. A small window or light
pipe over the RGB LED is handy but optional.
