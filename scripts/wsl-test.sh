#!/usr/bin/env bash
# Run in normal WSL. Keep the independent tests available if Godot is offline.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build/cloud
exec > >(tee build/cloud/wsl.log) 2>&1
status=0
if [[ -z ${GODOT:-} ]] && ! command -v godot4 && ! command -v godot; then
    bash scripts/get-godot.sh || status=1
fi
if ! make export; then
    echo 'Godot export failed. Checking the bundled scene data instead.' >&2
    status=1
fi
make -j2 check pc32
if make -j2 arm; then python3 scripts/sd-package.py || status=1; else status=1; fi
for id in dawn flight moonwake starcatch; do
    base=build/cloud/pc32-$id
    "$base/player" 29 frame29.ppm || status=1
    cmp "$base/frame29.ppm" "build/cloud/offline-$id/frame29.ppm" || status=1
done
echo 'Opening Dawn, Flight, Moonwake and Starcatch. Close each with Esc.'
for id in dawn flight moonwake starcatch; do ./cloudpost.sh "$id" || status=1; done
echo "Verification exit code: $status"
exit "$status"
