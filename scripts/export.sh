#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
source scripts/godot-env.sh
mkdir -p build/cloud
tmp=$(mktemp -d "$PWD/build/cloud/export.XXXXXX")
trap 'rm -rf "$tmp"' EXIT
"$bin" --version
run_godot() {
    timeout 60 "$bin" --headless --path godot "$@" 2>&1 | tee "$tmp/output.log"
    if grep -Eq "SCRIPT ERROR:|ERROR:" "$tmp/output.log"; then return 1; fi
}
run_godot --script res://export.gd -- "$tmp"
for scene in dawn flight moonwake starcatch; do run_godot --quit-after 4 "res://$scene.tscn"; done
for id in dawn flight moonwake starcatch; do test -s "$tmp/$id.level"; done
cp "$tmp/"*.level samples/
