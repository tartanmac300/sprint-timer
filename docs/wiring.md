# Wiring

Screwdriver only: everything goes into screw terminals or onto jumper-wire pins.
The pins are set in [`src/common/Config.h`](../src/common/Config.h).

## Both gates

| From | To (ESP32-S3 screw-terminal adapter / barrel adapter) |
|---|---|
| Sensor **brown** (+) | Barrel adapter **+** (12 V from the USB boost cable). Try the board's **5V** terminal first: if the beam is reliable at 5 V you don't need the boost cable |
| Sensor **blue** (−) | Barrel adapter **−** **and** a **G** terminal on the ESP32 adapter (shared ground) |
| Sensor **black** (signal) | **GPIO 4** |
| Buzzer **VCC** | **3V3** |
| Buzzer **GND** | **G** |
| Buzzer **I/O** | **GPIO 5** |
| ESP32 power | USB-C from the power bank |

No resistor is needed on the sensor signal: the firmware turns on the ESP32's internal pull-up.
If the boost cable is used, the sensor's signal wire only ever pulls the pin to ground, so the
12 V never reaches the ESP32.

## LED display (MAX7219 4-in-1, 32x8), same on both gates

| Display pin | ESP32-S3 |
|---|---|
| VCC | **5V** |
| GND | **G** |
| DIN | **GPIO 11** |
| CS | **GPIO 10** |
| CLK | **GPIO 12** |

Use the pins on the end of the display marked DIN (the other end is DOUT).

If only the first panel shows text and the others show random dots:
1. Check the five wires are firmly on and as short as practical.
2. Try moving the display's **VCC** from **5V** to **3V3**. The MAX7219 then reads the ESP32's 3.3 V signals reliably; the display is a little dimmer.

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
