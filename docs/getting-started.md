# Getting started

## 1. Install the tools (once)

1. Install [VS Code](https://code.visualstudio.com/).
2. In VS Code, open Extensions and install **PlatformIO IDE**.
3. Download this repository (green **Code** button > Download ZIP, or `git clone`) and open the folder in VS Code.
   PlatformIO downloads the ESP32 tools and libraries the first time (a few minutes).

## 2. Flash the boards

The project builds two firmwares: `start` and `finish`.

1. Plug the **finish** board into the PC using its **COM** USB-C port.
2. In the PlatformIO sidebar (ant icon) open **finish > General > Upload**.
   If the upload doesn't start, hold **BOOT**, tap **RST**, release **BOOT**, and try again.
3. Plug in the **start** board and run **start > General > Upload**.
4. Label the boards!

**Monitor** (next to Upload) shows what each board is doing at 115200 baud.

## 3. Bench test (no lasers needed)

1. Power both boards. The displays say **HELLO**, then **BEAM OK** or **NO BEAM** (one word at a time).
   Within a few seconds both RGB LEDs stop blinking blue (start gate connected).
2. On the Android phone, join the Wi-Fi **SprintTimer** (password `sprinttimer`).
   Android will say it has no internet: choose **stay connected**.
3. Open **http://192.168.4.1** in Chrome. Add it to the home screen for next time.
4. Press **BOOT** on the start board: the display shows a running clock.
   BOOT and the app's test buttons work without a session; the real beams only start the clock during one.
   Press **BOOT** on the finish board (after at least 1.5 s): the time appears on the display and the phone.
   The app's **Bench test** section has **Test start / Test finish** buttons that do the same.
5. Add a few players on the **Squad** tab, start a session on the **Session** tab and run through it with the buttons.

With a sensor wired but no reflector, the gate's LED stays **red** and the app shows "beam broken".
If the app shows the beam broken when it's clear, tick **Invert sensor** in Settings.

## 4. At the pitch

1. Set up the gates 30-60 m apart, sensors facing their reflectors across the lane (~2 m).
   Line each one up until its display says **BEAM OK** (its LED goes from red to white).
2. Switch the start gate on before or after the finish gate: it finds it automatically.
3. Runner stands about 0.5 m behind the start beam (same every time). The clock starts when they break the beam.
4. The gates re-arm 2 s after each finish; the start gate beeps when the next runner can go.

### What the start gate's display says

| Display | Meaning |
|---|---|
| BEAM OK / NO BEAM | No session yet: use it to line up the sensor |
| A name | That runner can go |
| WAIT | Someone is running |
| A time | The last run, shown for 2 s: the time to beat |
| CHECK BEAM | The start beam has been blocked for 2 s: clear it or line it up again |
| CHECK FINISH | Same, for the finish beam |
| DONE | Everyone has finished |
| NO LINK | Can't hear the finish gate |

Rules that keep times clean (change in Settings):
- Only the first break counts; legs breaking the beam again are ignored.
- A finish within 1.5 s of the start is ignored (someone wandering through).
- A run with no finish after 30 s is cancelled.
- If the start gate is knocked and its beam stays blocked, the false run is cancelled after 2 s.
- Outside a session, or once everyone has finished, beam breaks don't start the clock.
- **Delete** a run (false start) and that player is put back up next.

## 5. Try the app on a PC (optional)

`tools/sim` runs the real timing logic on a PC with fake gates (needs Node.js and g++, e.g. on Linux or WSL):

```
cd tools/sim && npm install && npm start
```

Then open http://localhost:8080.
