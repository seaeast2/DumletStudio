#!/usr/bin/env bash
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
api=$root/extensions/dumlet
options=()
opt=(--opt=2 --regalloc=linear)
if [[ ${3:-} == embedded ]]; then options=(-d --depfile "$2.deps"); opt=(); fi
exec timeout 10 "$root/vendor/dumlet/out/dumletc" --verify-ir "${opt[@]}" "${options[@]}" -I "$(dirname "$1")" -o "$2" "$api/api.dum" "$1" "$api/main.dum"
