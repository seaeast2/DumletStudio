#!/usr/bin/env bash
set -euo pipefail
source scripts/godot-env.sh
for backend in worker embedded; do
    modes=(save run errors controls cache recovery)
    if [[ $backend == embedded ]]; then modes+=(budget lifetime); fi
    for mode in "${modes[@]}"; do
        log=build/cloud/godot-$backend-$mode.log
        echo "Testing $backend $mode"
        DUMLET_METRICS=1 DUMLET_BACKEND=$backend timeout 45 "$bin" --headless --path godot \
            --script res://test_dumlet.gd -- "$mode" 2>&1 | tee "$log"
        grep -q "^$mode OK" "$log"
        grep -Eq '^METRICS [0-9]+ [0-9]+ [0-9]+ 0 ' "$log"
        if grep -Eq 'SCRIPT ERROR|scene references leaked' "$log"; then exit 1; fi
        if [[ $mode == errors ]]; then
            grep -q 'broken.dum : 4:' "$log"
            if [[ $backend == worker ]]; then
                grep -q 'timed out' "$log"
            else
                grep -q 'execution limit' "$log"
            fi
            grep -q 'READY-EXIT' "$log"
        elif [[ $mode == budget ]]; then
            test "$(grep -c 'execution limit' "$log")" = 3
            grep -q 'scene instruction budget exhausted' "$log"
        elif [[ $mode == recovery ]]; then
            grep -q 'recovery.dum : 1:' "$log"
            if [[ $backend == embedded ]]; then
                grep -q 'invalid integer division' "$log"
                grep -q 'Dumlet exit: execution limit' "$log"
                test "$(grep -c 'execution limit' "$log")" = 3
            fi
        elif grep -q 'ERROR:' "$log"; then exit 1; fi
        if [[ $mode == cache && $backend == embedded ]]; then
            grep -q '^METRICS 3 0 ' "$log"
        fi
    done
done

# Use Godot's own callbacks in a project with no GDScript resources.
project=$(mktemp -d "$PWD/.dumlet-runtime.XXXXXX")
trap 'rm -rf "$project"' EXIT
cp -r godot/{addons,scripts,project.godot,movers.tscn,starcatch.tscn} "$project"
sed -i 's/dawn.tscn/starcatch.tscn/' "$project/project.godot"
test -z "$(find "$project" -name '*.gd' -print -quit)"
export DUMLET_BACKEND=embedded DUMLET_METRICS=1
export XDG_DATA_HOME="$project/.data" XDG_CONFIG_HOME="$project/.config" XDG_CACHE_HOME="$project/.cache"
timeout 90 "$bin" --headless --path "$project" --import >build/cloud/dumlet-import.log 2>&1
grep -q '^METRICS 0 0 0 0 ' build/cloud/dumlet-import.log
for scene in starcatch movers; do
    log=build/cloud/dumlet-runtime-$scene.log
    timeout 15 "$bin" --headless --path "$project" --fixed-fps 30 --quit-after 10 "res://$scene.tscn" 2>&1 | tee "$log"
    # The first process has zero delta. Movers always run, while Starcatch
    # waits for a full tick. Counts include each node's ready frame.
    steps=10
    if [[ $scene == movers ]]; then steps=22; fi
    grep -q "^METRICS 1 0 $steps 0 " "$log"
    if grep -q 'ERROR:' "$log"; then exit 1; fi
done
