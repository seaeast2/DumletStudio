#!/usr/bin/env bash
# Build from an explicit allowlist. Do not archive the working tree.
set -euo pipefail
cd "$(dirname "$0")/.."
export LC_ALL=C
version=$(<VERSION)
[[ $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || { echo "Expected MAJOR.MINOR.PATCH in VERSION" >&2; exit 1; }
mkdir -p dist build
tmp=$(mktemp -d "$PWD/build/installer.XXXXXXXX")
trap 'rm -rf -- "$tmp"' EXIT
out=$tmp/studio
sample=$tmp/template
sdk=warehouse/GPH_SDK-10.08-Linux.7z
echo "47c29eb08ba32e9e605218b22f4847ec540a20a6d0e7fd56992e4bc1db5bfc5b  $sdk" | sha256sum -c -
mkdir -p "$out"/{bin,libexec,share,licenses}
# Always extract the complete, pristine SDK, including permissions and links.
if command -v bsdtar >/dev/null; then
    bsdtar -xf "$sdk" -C "$out"
elif [[ -x build/installer-tools/usr/bin/bsdtar ]]; then
    LD_LIBRARY_PATH="$PWD/build/installer-tools/usr/lib/x86_64-linux-gnu" \
        build/installer-tools/usr/bin/bsdtar -xf "$sdk" -C "$out"
else
    echo 'Install libarchive-tools to extract the GPH SDK.' >&2
    exit 1
fi
test -s "$out/GPH_SDK/license.txt"
test -x "$out/GPH_SDK/tools/gcc-4.2.4-glibc-2.7-eabi/bin/arm-gph-linux-gnueabi-gcc"
# Use the same clean SDK to build the redistributable ARM player.
if [[ -z ${GODOT:-} ]]; then bash scripts/get-godot.sh; fi
source scripts/godot-env.sh
[[ $("$bin" --version) == 4.4.1.* ]]
make -j2 godot-extension samples build/cloud/pc32
source env.sh
chain="$out/GPH_SDK/tools/gcc-4.2.4-glibc-2.7-eabi"
make build/cloud/arm -B CC="$chain/bin/$CC" GPH_SDK="$out/GPH_SDK" SYSROOT="$chain/arm-gph-linux-gnueabi/sys-root"
bash verify.sh build/cloud/arm > "$tmp/arm.txt"
install -m755 build/cloud/arm "$out/libexec/arm"
install -s build/cloud/{offline,pc32} vendor/dumlet/out/dumletc vendor/dumlet/out/dvm "$out/libexec/"
g++ -std=c++17 -Wall -Wextra -O2 -s -DSTUDIO_VERSION=\"$version\" packaging/studio.cpp -o "$out/bin/dumlet-studio"

install -m755 "$bin" "$out/libexec/godot"
sed "1s/Dumlet Studio/Dumlet Studio $version/" packaging/README.ko.md > "$out/README.md"
cp build/godot-cpp-godot-4.4.1-stable/LICENSE.md "$out/licenses/godot-cpp.md"
cp vendor/rapidjson/license.txt "$out/licenses/rapidjson.txt"
mkdir "$tmp/export"
cp godot/{project.godot,export.gd} packaging/export_presets.cfg "$tmp/export/"
"$bin" --headless --path "$tmp/export" --script "$PWD/packaging/notices.gd" > "$out/licenses/godot.txt"
grep -q 'Godot Engine contributors' "$out/licenses/godot.txt"
"$bin" --headless --path "$tmp/export" --export-pack Studio "$tmp/export.zip"
python3 - "$tmp/export.zip" "$out/libexec/export.gdc" <<'PY'
import sys, zipfile
from pathlib import Path
with zipfile.ZipFile(sys.argv[1]) as z:
    data = z.read("export.gdc")
    if not data.startswith(b"GDSC"):
        raise SystemExit("Expected compiled Godot bytecode")
    Path(sys.argv[2]).write_bytes(data)
PY

# Only user-editable demo assets and their public node bindings are templates.
mkdir -p "$sample"/{godot/addons/dumlet,godot/scripts,samples,bindings}
cp godot/{project.godot,showcase.gd,showcase.gd.uid,movers.tscn,starcatch.tscn} "$sample/godot/"
cp godot/{dawn,flight,moonwake}.{tscn,track} "$sample/godot/"
cp godot/scripts/{mover,starcatch}.dum "$sample/godot/scripts/"
cp godot/addons/dumlet/dumlet.gdextension "$sample/godot/addons/dumlet/"
install -s godot/addons/dumlet/libdumlet.so "$sample/godot/addons/dumlet/"
cp samples/{dawn.dum,flight.dum,moonwake.dum,starcatch.nodes} "$sample/samples/"
cp extensions/dumlet/{api,main}.dum "$sample/bindings/"
tar -czf "$out/share/cloudpost.tar.gz" -C "$sample" .
echo "Packing Linux installer..."
tar -cf - -C "$out" . | gzip -1 >"$tmp/payload.tar.gz"
digest=$(sha256sum "$tmp/payload.tar.gz" | cut -d' ' -f1)
name=DumletStudio-$version-linux-x86_64.run
sed "s/@SHA256@/$digest/;s/@VERSION@/$version/" packaging/install.sh > "$tmp/$name"
cat "$tmp/payload.tar.gz" >> "$tmp/$name"
chmod 755 "$tmp/$name"
(cd "$tmp" && sha256sum "$name" > "$name.sha256")
mv "$tmp/$name" "$tmp/$name.sha256" dist/
echo "Created dist/$name and dist/$name.sha256"
