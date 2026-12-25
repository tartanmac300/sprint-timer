# Sprint timer

DIY wireless sprint timing gates for team sessions: a **start gate** and a **finish gate**,
each an ESP32-S3 with a retro-reflective beam sensor. Times show on the finish gate's LED
display, the start gate's display shows who's next, and everything is live on an Android phone, with session leaderboards, personal bests and full
history per player, synced to Google Sheets at home.

| | |
|---|---|
| Accuracy | Both gates timestamp their own beam break to the microsecond; the clocks are synced over ESP-NOW every 250 ms (typical error well under 1 ms). Times are shown to 0.01 s. |
| Live | Phone app updates instantly (WebSocket); LED display shows a running clock, then the time and "PB!" |
| Sessions | Single run, N runs per player, or unlimited; runners take turns automatically |
| History | Every run stored on the finish gate; PBs per player per distance; CSV download |
| Sheets | At home the finish gate joins your Wi-Fi and uploads new runs ([setup](docs/google-sheets.md)) |

**No lasers yet?** Everything can be tested on the bench: press the **BOOT** button on either
board to simulate a beam break, or use **Test start / Test finish** in the app.

## Docs

- [Getting started](docs/getting-started.md): flash the boards, bench test, first session
- [Wiring](docs/wiring.md): which wire goes to which terminal
- [Google Sheets](docs/google-sheets.md): one-off setup for syncing history

## Layout

```
src/start/      start gate firmware
src/finish/     finish gate firmware (hotspot, web server, Sheets sync)
src/common/     pins (Config.h), radio messages, sensor/buzzer/LED/display drivers
lib/core/       hardware-free logic: clock sync, trigger lockout, runs, sessions, history
web/index.html  the phone app (built into the finish gate firmware)
google-sheets/  Apps Script that receives runs
tools/sim/      run the app on a PC with the real logic and fake gates
test/native/    unit tests for lib/core (./test/native/run.sh)
```
