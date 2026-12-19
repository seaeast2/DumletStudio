#!/usr/bin/env bash
# Experimental Linux x86 preview, independent of the ARM SDK.
set -euo pipefail
cd "$(dirname "$0")"
export LC_ALL=C
mkdir -p build/pc32
tmp=$(mktemp -d build/pc32/test.XXXXXX)
trap 'rm -f "$tmp/check.o" "$tmp/Screen"; rmdir "$tmp"' EXIT
gcc -m32 -std=c99 -x c -c -o "$tmp/check.o" - <<'C'
typedef char check_widths[sizeof(void*) == 4 && sizeof(long) == 4 ? 1 : -1];
C
file "$tmp/check.o"
gcc -m32 -std=c99 -Wall -O2 -DPC_PREVIEW -D_REENTRANT -Ibuild/pc32/include/SDL -I/usr/include/SDL main.c -o "$tmp/Screen" -l:libSDL-1.2.so.0
file "$tmp/Screen"
readelf -h "$tmp/Screen" | grep -E 'Machine:.*Intel 80386'
mv "$tmp/Screen" build/pc32/Screen
echo 'Run ./build/pc32/Screen'
