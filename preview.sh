#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
scale=2
if [[ ${1:-} =~ ^[1234]$ ]]; then scale=$1; shift; fi
if (( $# > 1 )) || [[ $# == 1 && $1 != --test ]]; then
    echo "Usage: bash preview.sh [1|2|3|4] [--test]" >&2
    exit 2
fi
if [[ -z ${DISPLAY:-}${WAYLAND_DISPLAY:-}${SDL_VIDEODRIVER:-} ]]; then
    echo 'WSLg 디스플레이를 찾지 못했습니다. Ubuntu 터미널에서 DISPLAY를 확인하세요.' >&2
    exit 1
fi
bash build32.sh
export SDL12COMPAT_WINDOW_SCALING="$scale"
export SDL12COMPAT_SCALE_METHOD=nearest
exec ./build/pc32/Screen "$@"
