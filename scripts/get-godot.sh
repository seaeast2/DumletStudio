#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build/godot
cd build/godot
name=Godot_v4.4.1-stable_linux.x86_64
if [[ -x $name ]]; then exit 0; fi
url=https://github.com/godotengine/godot/releases/download/4.4.1-stable
if [[ ! -s godot.zip ]]; then
    curl --retry 2 -fL "$url/$name.zip" -o godot.zip.part
    mv godot.zip.part godot.zip
fi
curl --retry 2 -fsSL "$url/SHA512-SUMS.txt" -o SHA512-SUMS.txt
sum=$(awk -v archive="$name.zip" '$2==archive || $2=="*"archive {print $1}' SHA512-SUMS.txt)
[[ -n $sum ]] || { echo 'Godot checksum not found' >&2; exit 1; }
echo "$sum  godot.zip" | sha512sum -c -
perl -MIO::Uncompress::Unzip=unzip -e 'unzip "godot.zip" => $ARGV[0], Name=>$ARGV[0] or die "unzip failed"' "$name"
chmod +x "$name"
"./$name" --version
