#!/usr/bin/env bash
set -euo pipefail
for id in dawn flight moonwake starcatch; do
    dir=build/cloud/$1-$id
    name=player
    if [[ $1 == arm ]]; then dir=dist/cloudpost/$id; name=$id.gpe; fi
    mkdir -p "$dir"
    vendor/dumlet/out/dumletc --verify-ir -o "$dir/game.vm" "samples/$id.dum"
    cp "samples/$id.level" "$dir/scene.level"
    # A previous player may still be running in the editor.
    cp "build/cloud/$1" "$dir/.$name.$$"
    mv "$dir/.$name.$$" "$dir/$name"
    if [[ $1 == offline && $id != starcatch ]]; then
        ticks=640; if [[ $id == flight ]]; then ticks=360; fi
        timeout 10 "$dir/player" "$ticks" --track > "$dir/motion.track"
        test "$(wc -l < "$dir/motion.track")" = "$ticks"
        cp "$dir/motion.track" "godot/$id.track"
    fi
done
