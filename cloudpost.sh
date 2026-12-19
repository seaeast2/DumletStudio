#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
case ${1:-check} in
    play)
        make godot-extension
        source scripts/godot-env.sh
        exec "$bin" --audio-driver "${GODOT_AUDIO:-Dummy}" --path godot res://starcatch.tscn ;;
    editor|godot|frames)
        make godot-extension
        source scripts/godot-env.sh
        if [[ $1 == editor ]]; then exec "$bin" --audio-driver "${GODOT_AUDIO:-Dummy}" --path godot --editor; fi
        if [[ $1 == godot ]]; then exec "$bin" --audio-driver "${GODOT_AUDIO:-Dummy}" --path godot; fi
        mkdir -p build/cloud
        timeout 60 "$bin" --path godot --audio-driver Dummy --fixed-fps 30 \
            --script res://check_frames.gd -- "$PWD/build/cloud" ;;
    check) make -j2 check ;;
    export) make export && make -j2 check ;;
    arm) make -j2 arm ;;
    all)
        make export
        make -j2 check pc32
        for id in dawn flight moonwake starcatch; do
            base=build/cloud/pc32-$id
            "$base/player" 29 frame29.ppm
            cmp "$base/frame29.ppm" "build/cloud/offline-$id/frame29.ppm"
        done
        make -j2 arm
        python3 scripts/sd-package.py ;;
    dawn|flight|moonwake|starcatch)
        make -j2 pc32
        export SDL12COMPAT_WINDOW_SCALING=${SCALE:-2} SDL12COMPAT_SCALE_METHOD=nearest
        exec "./build/cloud/pc32-$1/player" ;;
    *) echo 'Usage: ./cloudpost.sh [play|editor|godot|frames|check|export|dawn|flight|moonwake|starcatch|arm|all]' >&2; exit 2 ;;
esac
