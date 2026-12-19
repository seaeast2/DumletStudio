#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
cd "$(dirname "$0")"
source ./env.sh
test -x "$TOOLCHAIN/bin/$CC" || { echo 'Run bash setup.sh first'; exit 1; }
test -x /lib/ld-linux.so.2 || { echo "Missing /lib/ld-linux.so.2 (libc6-i386)" >&2; exit 1; }
test -f "$SYSROOT/usr/lib/libSDL.so"
"$CC" --version
test "$("$CC" -dumpmachine)" = arm-gph-linux-gnueabi
tmp=$(mktemp -d)
trap 'rm -f "$tmp/minimal" "$tmp/Screen.gpe" "$tmp/report.txt"; rmdir "$tmp"' EXIT
printf 'int main(void){return 0;}\n' | "$CC" --sysroot="$SYSROOT" -mcpu=arm926ej-s -msoft-float -x c - -o "$tmp/minimal"
lib="$SYSROOT/usr/lib"
"$CC" --sysroot="$SYSROOT" -mcpu=arm926ej-s -msoft-float -D_CAANOO_ -Wall -Os \
  -I"$SYSROOT/usr/include/SDL" main.c -o "$tmp/Screen.gpe" \
  -L"$lib" -Wl,-rpath-link,"$lib:$SYSROOT/lib:$GPH_SDK/DGE/lib/target:$GPH_SDK/lib/target" \
  -lSDL -s
bash verify.sh "$tmp/Screen.gpe" > "$tmp/report.txt"
mkdir -p dist
cp "$tmp/Screen.gpe" "$tmp/report.txt" dist/
echo 'Build OK: dist/Screen.gpe'
