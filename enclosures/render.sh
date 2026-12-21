#!/usr/bin/env bash
# Export every printable part to stl/ and preview images to images/.
# Needs OpenSCAD 2021.01 or newer on the PATH.
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p stl images
run() { echo "  $1"; openscad -q "${@:2}" -o "$1" gate.scad; }

for unit in start finish; do
  f=$([ "$unit" = finish ] && echo true || echo false)
  run "stl/${unit}_base.stl" -D 'part="base"' -D "finish=$f"
done
run stl/lid.stl  -D 'part="lid"'
run stl/tray.stl -D 'part="tray"'
for d in 25 34; do
  run "stl/pole_mount_${d}mm.stl"       -D 'part="pole_mount"'       -D "pole_d=$d"
  run "stl/reflector_holder_${d}mm.stl" -D 'part="reflector_holder"' -D "pole_d=$d"
done

img="--imgsize=1200,900 --colorscheme=Tomorrow --viewall --autocenter"
run images/finish_assembly.png $img -D 'part="assembly"' -D 'finish=true'  --camera=0,0,0,60,0,25,0
run images/finish_inside.png   $img -D 'part="base"'     -D 'finish=true'  --camera=0,0,0,55,0,30,0
run images/start_base.png      $img -D 'part="base"'     -D 'finish=false' --camera=0,0,0,55,0,210,0
run images/reflector_holder.png $img -D 'part="reflector_holder"' --camera=0,0,0,70,0,200,0
run images/pole_mount.png      $img -D 'part="pole_mount"' --camera=0,0,0,130,0,30,0
