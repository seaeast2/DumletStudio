#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
archive=warehouse/GPH_SDK-10.08-Linux.7z
printf '%s  %s\n' 47c29eb08ba32e9e605218b22f4847ec540a20a6d0e7fd56992e4bc1db5bfc5b "$archive" | sha256sum -c -
[ "$(uname -m)" = x86_64 ] || { echo 'Requires x86_64 Linux with i386 support'; exit 1; }
if [ "$(id -u)" = 0 ]; then echo 'Use your regular Ubuntu user'; exit 1; fi
root="$PWD/build/sdk"
mkdir -p "$root"
if [ ! -e "$root/GPH_SDK" ]; then
  command -v bsdtar >/dev/null || { echo "Install libarchive-tools" >&2; exit 1; }
  tmp=$(mktemp -d "$root/unpack.XXXXXX")
  trap 'rm -r -- "$tmp"' EXIT
  # Ubuntu 24.04's 7z rejects the SDK's relative sysroot symlinks.
  bsdtar -xf "$archive" -C "$tmp"
  test -f "$tmp/GPH_SDK/tools/gcc-4.2.4-glibc-2.7-eabi/bin/arm-gph-linux-gnueabi-gcc"
  mv -T "$tmp/GPH_SDK" "$root/GPH_SDK"
fi
bash ./build.sh
