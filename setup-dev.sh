#!/usr/bin/env bash
# Full developer setup for Ubuntu amd64, including native Linux and WSL2.
set -euo pipefail
cd "$(dirname "$0")"
export LC_ALL=C
die() { echo "$*" >&2; exit 1; }
case "${1:-}" in
    --offline) export CAANOO_OFFLINE=1 ;;
    '') export CAANOO_OFFLINE=0 ;;
    *) die "Usage: ./setup-dev.sh [--offline]" ;;
esac
(( $# <= 1 )) || die "Usage: ./setup-dev.sh [--offline]"
(( EUID != 0 )) || die "Run as a normal user. Only package installation uses sudo."
[[ $(uname -m) == x86_64 && $(dpkg --print-architecture) == amd64 ]] || die "Requires Ubuntu amd64."
[[ -f warehouse/GPH_SDK-10.08-Linux.7z ]] || die "Missing warehouse/GPH_SDK-10.08-Linux.7z. See README.md."
[[ $PWD != *[[:space:]]* ]] || die "Use a Linux project path without spaces."

# Only request missing packages. In particular, never replace an existing
# Python installation to satisfy the dependencies of SDL development headers.
packages=(build-essential git curl ca-certificates file binutils perl gcc-multilib
          libc6-i386 libsdl1.2debian:i386 libsndfile1:i386 libgl1:amd64 libgl1-mesa-dri:amd64
          libx11-6:amd64 libxcursor1:amd64 libxinerama1:amd64 libxrandr2:amd64
          libxi6:amd64 libxkbcommon0:amd64 libfontconfig1:amd64)
command -v python3 >/dev/null || packages+=(python3)
if [[ ! -d build/sdk/GPH_SDK ]] && ! command -v bsdtar >/dev/null; then
    packages+=(libarchive-tools)
fi
missing=()
for pkg in "${packages[@]}"; do
    if [[ $(dpkg-query -W -f='${Status}' "$pkg" 2>/dev/null || true) != 'install ok installed' ]]; then
        missing+=("$pkg")
    fi
done
if (( ${#missing[@]} )); then
    echo "Required packages: ${missing[*]}"
    (( ! CAANOO_OFFLINE )) || die "Install missing packages before using --offline."
    if ! dpkg --print-foreign-architectures | grep -qx i386; then
        sudo dpkg --add-architecture i386
    fi
    sudo apt-get update
    sudo apt-get install -y --no-remove "${missing[@]}"
fi
if [[ ! -f vendor/dumlet/vm.mk ]]; then
    (( ! CAANOO_OFFLINE )) || die "Missing vendor/dumlet in offline copy."
    git submodule update --init --recursive
fi
[[ -f vendor/dumlet/embed/build.mk ]] || die "Dumlet embedded VM missing. See vendor/README.md."
bash probe.sh
bash setup.sh

# Extract only the 32-bit headers. Installing libsdl1.2-dev:i386 system-wide
# can remove unrelated amd64 packages on Ubuntu.
if [[ ! -f build/pc32/include/SDL/SDL.h ]]; then
    (( ! CAANOO_OFFLINE )) || die "Missing build/pc32/include/SDL in offline copy."
    mkdir -p build/pc32/include
    (
        tmp=$(mktemp -d)
        trap 'rm -r -- "$tmp"' EXIT
        dest=$PWD/build/pc32/include
        cd "$tmp"
        apt-get download libsdl1.2-dev:i386
        dpkg-deb -x ./*.deb unpack
        cp -R unpack/usr/include/SDL "$dest/"
    )
fi
if [[ -z ${GODOT:-} ]]; then
    bash scripts/get-godot.sh
    export GODOT="$PWD/build/godot/Godot_v4.4.1-stable_linux.x86_64"
fi
[[ $("$GODOT" --version) == 4.4.1.* ]] || die "Expected Godot 4.4.1."
./cloudpost.sh all
echo "Setup complete. Run ./cloudpost.sh editor or ./cloudpost.sh play"
