#!/usr/bin/env bash
set -euo pipefail
for id in dawn flight moonwake starcatch; do
    dir=build/cloud/$1-$id
    name=player
    if [[ $1 == arm ]]; then dir=dist/cloudpost/$id; name=$id.gpe; fi
    mkdir -p "$dir"
    if [[ -f samples/$id.nodes ]]; then
        read -r node source < "samples/$id.nodes"
        [[ $node == . && $(wc -l < "samples/$id.nodes") == 1 ]] || exit 1
        scripts/compile-node.sh "godot/${source#res://}" "$dir/game.vm"
    else
        vendor/dumlet/out/dumletc --verify-ir --opt=2 --regalloc=linear -o "$dir/game.vm" "samples/$id.dum"
    fi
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
