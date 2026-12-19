#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build/godot
cd build/godot
name=Godot_v4.4.1-stable_linux.x86_64
if [[ -x $name ]]; then exit 0; fi
url=https://github.com/godotengine/godot/releases/download/4.4.1-stable
if [[ ! -s godot.zip ]]; then
    [[ ${CAANOO_OFFLINE:-0} != 1 ]] || { echo 'Missing build/godot/godot.zip' >&2; exit 1; }
    curl --retry 2 -fL "$url/$name.zip" -o godot.zip.part
    mv godot.zip.part godot.zip
fi
# SHA512-SUMS.txt from the pinned 4.4.1-stable release, also usable offline.
sum=ef4e76880a514257175544952c61191106fdef3095b909bafed9fcbeb230c3e5533920a0f3012882dd4bbde83028a67549825794e2d2c3cf76eba7918b71370e
echo "$sum  godot.zip" | sha512sum -c -
perl -MIO::Uncompress::Unzip=unzip -e 'unzip "godot.zip" => $ARGV[0], Name=>$ARGV[0] or die "unzip failed"' "$name"
chmod +x "$name"
"./$name" --version
