#!/usr/bin/env bash
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
api=$root/extensions/dumlet
options=()
if [[ ${3:-} == embedded ]]; then options=(-d --depfile "$2.deps"); fi
exec timeout 10 "$root/vendor/dumlet/out/dumletc" --verify-ir "${options[@]}" -I "$(dirname "$1")" -o "$2" "$api/api.dum" "$1" "$api/main.dum"
