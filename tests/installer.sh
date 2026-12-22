#!/usr/bin/env bash
# Exercise only the published installer from a clean, unrelated working directory.
set -euo pipefail
cd "$(dirname "$0")/.."
repo=$PWD
version=$(<VERSION)
name=DumletStudio-$version-linux-x86_64.run
(cd dist && sha256sum -c "$name.sha256")
[[ $("$repo/dist/$name" --version) == "Dumlet Studio $version" ]]
tmp=$(mktemp -d)
trap 'rm -r -- "$tmp"' EXIT
cd "$tmp"
unset GODOT GPH_SDK TOOLCHAIN CC CXX SYSROOT DUMLET_STUDIO_HOME DUMLET_STUDIO_PROJECT DUMLET_BACKEND
export PATH=/usr/bin:/bin XDG_DATA_HOME="$tmp/data" XDG_CONFIG_HOME="$tmp/config" XDG_CACHE_HOME="$tmp/cache"
export HOME="$tmp/Test User"
unset DISPLAY WAYLAND_DISPLAY
mkdir -p "$HOME/CaanooGame" "$XDG_CONFIG_HOME"
echo 'XDG_DESKTOP_DIR="$HOME/바탕화면"' > "$XDG_CONFIG_HOME/user-dirs.dirs"
echo keep > "$HOME/CaanooGame/original"
# Never authorize system changes from the test suite.
mkdir "$tmp/mock"
printf '#!/bin/sh\nexit 1\n' > "$tmp/mock/sudo"
chmod +x "$tmp/mock/sudo"
PATH="$tmp/mock:$PATH" "$repo/dist/$name"
grep -qx keep "$HOME/CaanooGame/original"
test -s "$HOME/CaanooGame-2/godot/project.godot"
entry="$XDG_DATA_HOME/applications/dumlet-studio.desktop"
grep -F "editor \"$HOME/CaanooGame-2\"" "$entry"
cmp "$entry" "$HOME/바탕화면/dumlet-studio.desktop"
test -x "$HOME/바탕화면/dumlet-studio.desktop"
bash -c 'source "$HOME/.bashrc"; test "$(command -v dumlet-studio)" = "$HOME/.local/bin/dumlet-studio"'
bash -c 'source "$HOME/.profile"; dumlet-studio sdk arm-gph-linux-gnueabi-gcc -dumpmachine' | grep -qx arm-gph-linux-gnueabi
home="$tmp/Studio Tools"
project="$tmp/My Game"
studio="$home/bin/dumlet-studio"
"$repo/dist/$name" "$home"
if "$repo/dist/$name" "$home"; then exit 1; fi
[[ $("$studio" --version) == "Dumlet Studio $version" ]]
test -s "$home/GPH_SDK/license.txt"
test -s "$home/libexec/export.gdc"
test -z "$(find "$home" -path "$home/GPH_SDK" -prune -o \( -name .git -o -name Makefile -o -name '*.cpp' -o -name '*.c' -o -name '*.h' -o -name '*.py' -o -name '*.gd' -o -name '*.sh' \) -print)"
"$studio" sdk arm-gph-linux-gnueabi-g++ -dumpmachine | grep -qx arm-gph-linux-gnueabi
cp "$repo/main.c" .
"$studio" sdk bash -ec '
    lib="$SYSROOT/usr/lib"
    "$CC" --sysroot="$SYSROOT" -mcpu=arm926ej-s -msoft-float -D_CAANOO_ \
      -I"$SYSROOT/usr/include/SDL" main.c -L"$lib" \
      -Wl,-rpath-link,"$lib:$SYSROOT/lib:$GPH_SDK/DGE/lib/target:$GPH_SDK/lib/target" \
      -lSDL -o screen.gpe
'
bash "$repo/verify.sh" screen.gpe > elf.txt
"$studio" init "$project"
if "$studio" init "$project"; then exit 1; fi
"$studio" check "$project" | tee check.log
grep -q '^METRICS 1 0 10 0 ' check.log
grep -q '^METRICS 1 0 22 0 ' check.log
DUMLET_BACKEND=worker "$studio" check "$project"
cd "$project"
"$studio" build
python3 - "$home" <<'PY'
from pathlib import Path
from zipfile import ZipFile
import sys
with ZipFile("dist/cloudpost.zip") as z:
    assert z.testzip() is None
    names = [i for i in z.namelist() if not i.endswith("/")]
    assert len(names) == 12
    for scene in ("dawn", "moonwake", "flight", "starcatch"):
        prefix = "game/" + scene + "/"
        assert z.read(prefix + scene + ".gpe") == (Path(sys.argv[1]) / "libexec/arm").read_bytes()
        for name in ["scene.level", "game.vm"]:
            assert z.read(prefix + name)
    Path("before.vm").write_bytes(z.read("game/starcatch/game.vm"))
PY
sed -i 's/int seed = 17;/int seed = 23;/' godot/scripts/starcatch.dum
"$studio" build
python3 - <<'PY'
from pathlib import Path
from zipfile import ZipFile
with ZipFile("dist/cloudpost.zip") as z:
    assert z.read("game/starcatch/game.vm") != Path("before.vm").read_bytes()
PY
sha256sum dist/cloudpost.zip >previous.sha256
echo 'bad syntax' >>godot/scripts/starcatch.dum
if "$studio" build >broken.log 2>&1; then exit 1; fi
grep -q 'starcatch.dum' broken.log
sha256sum -c previous.sha256
echo 'Installer, ARM SDK, runtime, edited game and failed-build recovery OK'
