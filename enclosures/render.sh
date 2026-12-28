#!/usr/bin/env bash
# Export every printable part to stl/ (and 3mf/ when OpenSCAD supports it) and previews to images/.
# Needs OpenSCAD 2021.01 or newer on the PATH.
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p stl 3mf images
parts="base lid tray pole_mount reflector_holder test_pole_fit test_panel_slot"
for p in $parts; do
  echo "  $p"
  openscad -q -D "part=\"$p\"" -o "stl/$p.stl" gate.scad
  openscad -q -D "part=\"$p\"" -o "3mf/$p.3mf" gate.scad 2>/dev/null || rm -f "3mf/$p.3mf"
done
# Box 2 (longer LED panel, push button). Its tray, pole mount and reflector holder are the ones above.
for p in base lid push_button test_panel_length test_button; do
  echo "  box2_$p"
  openscad -q -D box=2 -D "part=\"$p\"" -o "stl/box2_$p.stl" gate.scad
  openscad -q -D box=2 -D "part=\"$p\"" -o "3mf/box2_$p.3mf" gate.scad 2>/dev/null || rm -f "3mf/box2_$p.3mf"
done
img="--imgsize=1200,900 --colorscheme=Tomorrow --viewall --autocenter"
openscad -q $img -D 'part="assembly"' --camera=0,0,0,55,0,25,0 -o images/assembly.png gate.scad
openscad -q $img -D 'part="base"' --camera=0,0,0,50,0,20,0 -o images/base_inside.png gate.scad
openscad -q $img -D 'part="base"' --camera=0,0,0,55,0,200,0 -o images/base_back.png gate.scad
openscad -q $img -D box=2 -D 'part="base"' --camera=0,0,0,50,0,20,0 -o images/box2_inside.png gate.scad
openscad -q $img -D box=2 -D 'part="base"' --camera=0,0,0,60,0,200,0 -o images/box2_back.png gate.scad
openscad -q $img -D 'part="lid"' --camera=0,0,0,40,0,30,0 -o images/lid_underside.png gate.scad
openscad -q $img -D 'part="tray"' --camera=0,0,0,55,0,30,0 -o images/tray.png gate.scad
openscad -q $img -D 'part="pole_mount"' --camera=0,0,0,60,0,30,0 -o images/pole_mount.png gate.scad
openscad -q $img -D 'part="reflector_holder"' --camera=0,0,0,70,0,200,0 -o images/reflector_holder.png gate.scad
