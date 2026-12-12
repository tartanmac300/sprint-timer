# Gate enclosures

Parametric OpenSCAD enclosures for the start and finish gates, plus a reflector holder.
All three sit on top of a FORZA mini slalom pole.

![Finish unit](images/finish_assembly.png)

## Parts to print (PETG, 0.4mm nozzle, 0.2mm layers, no supports)

| File | Qty | Notes |
| --- | --- | --- |
| `stl/finish_base.stl` | 1 | LED matrix window with a drip visor |
| `stl/start_base.stl` | 1 | Same box with a plain front wall |
| `stl/lid.stl` | 2 | Already flipped for printing (top on the bed) |
| `stl/tray.stl` | 2 | Shelf for the ESP32-S3 adapter, above the power bank |
| `stl/pole_mount_25mm.stl` or `_34mm` | 2 | Pick the one that matches the poles |
| `stl/reflector_holder_25mm.stl` or `_34mm` | 2 | Holds the reflector at the sensor's beam height |

The box is about 170 x 115 x 82mm and the lid about 175 x 112mm, so a 220 x 220 bed is plenty.
Use 3–4 walls/perimeters and 25% infill on the pole mounts and reflector holders.

## Hardware

Per gate: 4x M3 x 10 bolts and nuts (pole mount to box floor) and 1x M3 x 12 bolt and nut as the
thumb screw that grips the pole. Reflector holders need one more M3 x 12 and nut each.
Cable ties hold the board on the tray.

## Layout

- **Sensor** screws through the 18.6mm hole in the sensor end wall and is clamped with its two M18 nuts.
  Point the sensor end across the lane at the reflector.
- **Power bank** lies flat on the floor against the back wall. The slot in the USB end wall lets you
  charge it, or run a cable out, without opening the box.
- **Tray** drops onto the ledges above the power bank. The ESP32-S3 adapter sits inside its fence.
- **LED matrix** (finish unit) slides down between the two posts behind the front window, LEDs facing out.
- **Buzzer** pushes into the ring behind the grille on the back wall.
- **Status LED**: the lid is only 0.6mm thick over the board's onboard RGB LED, so it glows through
  (natural or white PETG works best). Turn this off with `led_spot = false`.
- **Lid** has an overhanging skirt that sheds drizzle, and two small bumps that click into dimples on the
  long walls. Two 3mm drain holes in the floor let condensation out.

Pin assignments live in the firmware docs (`docs/wiring.md`).

## Changing sizes

All dimensions are in `config.scad`. Values marked `(MEASURE)` are guesses until the real parts are measured:
pole diameter, power bank, ESP32 adapter, LED matrix and reflector. Change them, then run:

```sh
./render.sh          # needs OpenSCAD 2021.01+; regenerates stl/ and images/
```

To preview one part, open `gate.scad` in OpenSCAD and set `part` (`base`, `lid`, `tray`, `pole_mount`,
`reflector_holder` or `assembly`) and `finish` at the top.

Beam height: the reflector holder reads `beam_above_pole` from `config.scad`, so the reflector stays level
with the sensor whenever `sensor_z` or the pole mount changes.
