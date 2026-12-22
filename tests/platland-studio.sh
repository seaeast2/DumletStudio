#!/bin/bash
# Optional end-to-end test. The original editable project and package remain untouched.
set -eu
export STUDIO="$PWD"
p=${1:-../caanoo-projects/PlatLand/studio}
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cp -r "$p"/{addons,assets,Makefile,project.*,main.dum,levels,*.txt,scenery.tscn} "$tmp"
cd "$tmp"
export EGL_PLATFORM=surfaceless SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
mesa="$STUDIO/build/mesa22/usr/lib/i386-linux-gnu"
export LD_LIBRARY_PATH=$mesa LIBGL_DRIVERS_PATH=$mesa/dri
make editor-check
make package
cp dist/platland.zip good.zip
cp build/scenery.bin original.bin
make pc
cmp original.bin build/scenery.bin
render(){
    DUMLET_CAPTURE=1 ./build/platland --frames 1
    cp build/frame-0.ppm "$1.ppm"
}
STUDIO_ES=1 STUDIO_STATIC=array render base
STUDIO_ES=1 STUDIO_STATIC=vbo render buffers
cmp base.ppm buffers.ppm
render cpu
sed -i '/^\[node name="Plane"/a position = Vector3(0, -0.3, 0)' scenery.tscn
make pc
render shifted
if cmp -s cpu.ppm shifted.ppm;then exit 1;fi
sed -i '0,/^albedo_texture = /{ /^albedo_texture = /d; }' scenery.tscn
make pc
STUDIO_ES=1 STUDIO_STATIC=vbo render solid
render solid_cpu
if cmp -s shifted.ppm solid_cpu.ppm;then exit 1;fi
sed -i '0,/albedo_color/s//transparency = 1\nalbedo_color/' scenery.tscn
if make package >reject.log 2>&1;then exit 1;fi
grep -q 'use opaque StandardMaterial3D' reject.log
cmp good.zip dist/platland.zip
echo "PlatLand Godot import, array/VBO, transform, solid material and atomic refusal passed"
