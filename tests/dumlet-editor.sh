#!/usr/bin/env bash
# Exercise actual editor controls without editing the user's project.
set -euo pipefail
source scripts/godot-env.sh
project=$(mktemp -d "$PWD/.dumlet-editor.XXXXXX")
trap 'rm -rf "$project"' EXIT
export XDG_DATA_HOME="$project/.data" XDG_CONFIG_HOME="$project/.config" XDG_CACHE_HOME="$project/.cache"
cp -r godot/{addons,scripts,project.godot,movers.tscn} "$project"
sed -i 's/dawn.tscn/movers.tscn/' "$project/project.godot"
printf '\n[audio]\ndriver/driver="Dummy"\n' >> "$project/project.godot"
timeout 90 "$bin" --headless --path "$project" --import
cp -r tests/editor "$project/addons/probe"
printf '\n[editor_plugins]\nenabled=PackedStringArray("res://addons/probe/plugin.cfg")\n' >> "$project/project.godot"
log=build/cloud/dumlet-editor.log
DUMLET_METRICS=1 timeout 120 "$bin" --editor --path "$project" --audio-driver Dummy 2>&1 | tee "$log"
grep -q '^Dumlet editor OK' "$log"
grep -q '^METRICS 0 0 0 0 ' "$log"
grep -q 'res://scripts/editor_test.dum' "$project/movers.tscn"
grep -q 'node_x + 3' "$project/scripts/editor_test.dum"
grep -q '이동' "$project/scripts/editor_test.dum"
! grep -Eq 'ERROR:|crashed with signal' "$log"
