# Timing gate enclosure, version 2

One box design for both gates (start and finish), each with its own LED panel.
Outside size about 179 × 105 × 69 mm with the lid on (plus an 8 mm drip visor over the window).
It replaces the 12 December design.

All sizes live in `config.scad`. Change a value, then run `./render.sh` (needs OpenSCAD 2021.01+)
to re-export `stl/`, `3mf/` and `images/`. `check.scad` places stand-ins for every bought part at
its real size and checks none of them hits the box, tray or lid.

## Print files (per gate)

| File | Print it | Notes |
|---|---|---|
| `base` | open side up | No supports. The thin fins in the LED window are built-in supports: snap them out with pliers after printing. |
| `lid` | top face down | Posts and rib point up. |
| `tray` | as exported (flat, feet up) | Includes 4 spacers for the board. |
| `pole_mount` | flange down | 34 mm pole. |
| `reflector_holder` | socket down | 34 mm pole. |

Test pieces, print these first:
- `test_pole_fit`: a short pole socket. It should slide onto the pole and lock with the thumb screw.
- `test_panel_slot`: the pin end of the LED panel slot. The panel end should slide down into it snugly.

Settings (Bambu A1, 0.4 mm nozzle): **PETG**, light colour, 0.20 mm layers, 3 walls, 15–20 % gyroid.
Pole mount and reflector holder: 4 walls, 40 % gyroid.

## Hardware (per gate)

- 4 × M3 × 10 screws + nuts: pole mount to box floor (heads inside the box; push the nuts into the hex pockets on the flat face of the flange first)
- 2 × M3 × 16 thumb screws + nuts: lid (nuts slide into the slots in the two corner bosses)
- 4 × M3 × 12 screws + nuts: board onto the tray (screw, board, spacer, tray, nut in the trap underneath)
- 1 × M3 × 8 screw: buzzer onto its post on the back wall (cuts its own thread)
- 1 × M3 × 10 thumb screw + nut: pole socket (and one more for the reflector holder)
- 2 × M4 × 12 bolts + nuts: reflector tab to the holder (the slots set its height)

## Where things go

- **Power bank** flat on the floor against the back wall, ports facing the USB end. A stop at the
  sensor end and a low lip at the port end keep it in place; the tray's feet hold it down.
- **Sensor** through the sensor-end wall, low and near the front, with one nut each side. Only the
  lens end sticks out. Its cable goes back to the barrel adapter.
- **Barrel adapter** (with the 12 V booster's plug in it) lies on top of the power bank, under the tray.
- **12 V booster's USB plug** lies along the front channel, plugged into the splitter socket at the USB end.
- **Board tray** stands on the power bank on four feet; it rests on the ledge on the back wall at the
  back. Posts under the lid hold it down.
- **LED panel** slides down into the two slots either side of the window, face against the wall, pins at the USB end; the pin-end slot is open at the end for the pins.
  The 5 plugs and wires bend up and back to the board. A rib under the lid holds the panel down.
- **On/off switch** lies flat, rocker up, between a side rail and the end wall at the USB end (ends open for its cables). Lift the lid to switch.
- **Charging**: a short USB-C to USB-C cable stays in the bank; tuck its end under the lid.
- **Buzzer** screws onto the post on the back wall, buzzer facing the grille, pins towards the USB end.

Sizes still from listings or estimates: power bank (100 × 65 × 15), switch (measured 64 × 29 × 17),
Y splitter and its plugs, buzzer bolt-hole position, reflector slot spacing (28 mm).
