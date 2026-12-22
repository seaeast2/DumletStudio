#!/bin/bash
set -eu
source env.sh
q=build/scenery
mkdir -p "$q"
cp "${1:-../caanoo-projects/PlatLand/studio/build/scenery.bin}" "$q/"
src=( -std=gnu99 -O2 -fwrapv -Iruntime/renderer tests/scenery.c runtime/renderer/*.c runtime/iso/{iso,fx,gles}.c )
gcc -m32 -DSTATIC_FAULT_TEST -Ibuild/pc32/include "${src[@]}" -l:libSDL-1.2.so.0 -lGLESv1_CM -lEGL -lm -o "$q/test"
mesa="$PWD/build/mesa22/usr/lib/i386-linux-gnu"
(cd "$q"; SDL_VIDEODRIVER=dummy EGL_PLATFORM=surfaceless LD_LIBRARY_PATH="$mesa" LIBGL_DRIVERS_PATH="$mesa/dri" ./test)
"$CC" --sysroot="$SYSROOT" -mcpu=arm926ej-s -msoft-float -D_CAANOO_ "${src[@]}" -lrt -lSDL -lopengles_lite -lglport -lstdc++ -lm -Wl,-rpath-link,"$SYSROOT/usr/lib:$SYSROOT/lib" -s -o "$q/app.gpe"
python3 -m zipfile -c "$q/bench.zip" "$q/app.gpe" "$q/scenery.bin"
(cd "$q"; python3 - <<'PY'
from pathlib import Path
import subprocess, struct
src=Path('scenery.bin').read_bytes()
for data in [src,src[:-1],src+b'x',src[:32],b'BAD!'+src[4:],src[:-2]+b'\xff\xff',src[:16]+struct.pack('<f',float('nan'))+src[20:]]:
    Path('candidate.bin').write_bytes(data)
    assert subprocess.run(['./test','candidate.bin']).returncode==(0 if data==src else 2)
PY
)
