#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/.."
source env.sh
mkdir -p build/link
cd build/link
archive=libsodium-1.0.22.tar.gz
if ! test -f "$archive"; then
    curl -fLsS "https://download.libsodium.org/libsodium/releases/$archive" -o "$archive.tmp"
    mv "$archive.tmp" "$archive"
fi
echo "adbdd8f16149e81ac6078a03aca6fc03b592b89ef7b5ed83841c086191be3349  $archive" | sha256sum -c -
tar -xzf "$archive"
cd libsodium-1.0.22
CC="$CC --sysroot=$SYSROOT" CFLAGS="-Os -mcpu=arm926ej-s -msoft-float -ffunction-sections -fdata-sections" \
  ./configure --host=arm-gph-linux-gnueabi --prefix="$(cd .. && pwd)/sodium" --disable-shared --disable-asm --enable-minimal --disable-pie --disable-ssp
make -j4 install
