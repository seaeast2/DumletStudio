#!/usr/bin/env bash
set -eu
source scripts/godot-env.sh
if ! grep -qs dumlet.gdextension godot/.godot/extension_list.cfg; then
    "$bin" --headless --path godot --import
fi
