#!/usr/bin/env bash
set -euo pipefail
ulimit -c 0
tmp=$(mktemp -d)
trap 'rm -f "$tmp/test.o" "$tmp/test"; rmdir "$tmp"' EXIT
printf '.globl _start\n_start: mov $1, %%eax\nxor %%ebx, %%ebx\nint $0x80\n' | as --32 -o "$tmp/test.o"
ld -m elf_i386 "$tmp/test.o" -o "$tmp/test"
"$tmp/test"
echo 'i386 OK'
