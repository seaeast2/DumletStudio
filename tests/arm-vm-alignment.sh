#!/usr/bin/env bash
set -eo pipefail
cd "$(dirname "$0")/.."
source env.sh
mkdir -p build/qa
for mode in standalone embedded; do
  flags=()
  if [[ "$mode" == embedded ]]; then
      flags=(-DDVM_EMBEDDED -Ivendor/dumlet/embed -fwrapv -fPIC -fvisibility=hidden)
  fi
  for optimization in -Os -O2; do
    asm="build/qa/$mode-operands$optimization.s"
    "$CC" --sysroot="$SYSROOT" -std=gnu99 -D_GNU_SOURCE -mcpu=arm926ej-s -msoft-float \
        -fno-strict-aliasing "$optimization" -Ivendor/dumlet/dvm "${flags[@]}" "$@" \
        -S tests/arm-vm-alignment.c -o "$asm"
    for op in load_integer store_integer load_float store_float; do
        instruction=ldrb
        if [[ "$op" == store_* ]]; then instruction=strb; fi
        awk -v op="$op" -v ins="$instruction" '
            $1 == op ":" { active=1 }
            $1 == ".size" { active=0 }
            active && $1 == ins { count++ }
            END { if(count != 4) { print op ": expected 4 " ins ", got " count+0; exit 1 } }
        ' "$asm"
    done
    echo "ARM926 $mode $optimization integer and float VM operands use byte loads and stores"
  done
done
