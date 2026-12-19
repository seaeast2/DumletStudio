#!/usr/bin/env bash
set -euo pipefail
dir=build/cloud
vm=vendor/dumlet
"$vm/out/dumletc" --verify-ir -o "$dir/arr.vm" "$vm/test/arr_01.dum"
test "$(timeout 5 "$vm/out/dvm" "$dir/arr.vm")" = 100
echo "Dumlet array test OK"
"$vm/out/dumletc" --verify-ir -o "$dir/types.vm" tests/types.dum
test "$(timeout 5 "$vm/out/dvm" "$dir/types.vm")" = "카누 15 1.25"
echo "Dumlet UTF-8 and numeric conversion OK"
for id in dawn flight moonwake starcatch; do
    base="$dir/offline-$id"
    for frame in 1 29; do
        timeout 10 "$base/player" "$frame" frame"$frame".ppm
        test "$(stat -c %s "$base/frame$frame.ppm")" = 230415
        perl scripts/ppm.pl < "$base/frame$frame.ppm" > "$base/frame$frame.png"
    done
    if cmp -s "$base/frame1.ppm" "$base/frame29.ppm"; then
        echo "$id motion failed" >&2; exit 1
    fi
    echo "$id: 320x240 frame 1 != frame 29"
done
timeout 10 python3 tests/starcatch.py
