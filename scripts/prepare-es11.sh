#!/usr/bin/env bash
# Private Mesa compatibility libraries for the Ubuntu 24.04 i386 preview.
set -eu
cd "$(dirname "$0")/.."
mkdir -p build/mesa22
cd build/mesa22
while read -r hash file; do
    if ! test -s "$file"; then
        case $file in
        libllvm*) url=https://deb.debian.org/debian/pool/main/l/llvm-toolchain-15 ;;
        libgl*|libegl*) url=https://deb.debian.org/debian/pool/main/m/mesa ;;
        *) apt-get download "${file%%_*}:i386=$(cut -d_ -f2 <<<"$file")"; url= ;;
        esac
        if [[ -n $url ]]; then curl -fLsS "$url/$file" -o "$file.part"; mv "$file.part" "$file"; fi
    fi
    echo "$hash  $file" | sha256sum -c -
    dpkg-deb -x "$file" .
done < ../../runtime/iso/mesa22.sha256
