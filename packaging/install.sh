#!/usr/bin/env bash
# Self-extracting Dumlet Studio installer. The generator appends the payload.
set -euo pipefail
umask 022
echo "Dumlet Studio @VERSION@"
if [[ ${1:-} == --version ]]; then exit 0; fi
prefix=${1:-"$HOME/.local/opt/dumlet-studio"}
if [[ $prefix == --help || $# -gt 1 ]]; then
    echo "Usage: $0 [new-install-directory]"
    echo "No arguments: automatic setup. With a directory: tools only."
    exit 0
fi
[[ $(uname -sm) == 'Linux x86_64' ]] || { echo 'Requires x86_64 Linux.' >&2; exit 1; }
prefix=$(realpath -ms -- "$prefix")
[[ ! -e $prefix && ! -L $prefix ]] || { echo "Destination already exists: $prefix" >&2; exit 1; }
if (( $# == 0 )); then
    missing=()
    for package in libc6-i386 libsdl1.2debian:i386 libsndfile1:i386 python3 libgl1:amd64 libgl1-mesa-dri:amd64 xdg-user-dirs; do
        if [[ $(dpkg-query -W -f='${db:Status-Status}' "$package" 2>/dev/null) != installed ]]; then
            missing+=("$package")
        fi
    done
    if (( ${#missing[@]} )); then
        echo "Installing missing Ubuntu packages: ${missing[*]}"
        if ! dpkg --print-foreign-architectures | grep -qx i386; then
            sudo dpkg --add-architecture i386
        fi
        sudo apt-get update
        sudo apt-get install -y --no-remove "${missing[@]}"
    fi
fi
[[ -x /lib/ld-linux.so.2 ]] || { echo 'Install libc6-i386 for GPH GCC.' >&2; exit 1; }
command -v python3 >/dev/null || { echo 'Install Python 3.' >&2; exit 1; }
parent=$(dirname "$prefix")
mkdir -p "$parent"
stage=$(mktemp -d "$parent/.dumlet-install.XXXXXXXX")
trap 'rm -r -- "$stage"' EXIT
line=$(awk '/^__DUMLET_PAYLOAD__$/ {print NR+1;exit}' "$0")
[[ -n $line ]]
tail -n +"$line" "$0" > "$stage/payload.tar.gz"
(
    cd "$stage"
    echo '@SHA256@  payload.tar.gz' | sha256sum -c -
    mkdir studio
    tar -xzf payload.tar.gz -C studio
    ./studio/bin/dumlet-studio sdk arm-gph-linux-gnueabi-gcc -dumpmachine | grep -qx arm-gph-linux-gnueabi
    ./studio/libexec/godot --version | grep -q '^4\.4\.1\.'
)
mv -Tn "$stage/studio" "$prefix"
[[ ! -d $stage/studio ]] || { echo 'Installation destination changed.' >&2; exit 1; }
printf 'Installed Dumlet Studio @VERSION@ in %s\n' "$prefix"
studio="$prefix/bin/dumlet-studio"
if (( $# )); then
    printf '  %q init ~/CaanooGame\n  %q editor ~/CaanooGame\n' "$studio" "$studio"
    exit 0
fi

project="$HOME/CaanooGame"
number=1
while [[ -e $project || -L $project ]]; do
    project="$HOME/CaanooGame-$((++number))"
done
"$studio" init "$project"
"$studio" check "$project"

bindir="$HOME/.local/bin"
mkdir -p "$bindir"
if ln -sT "$studio" "$bindir/dumlet-studio"; then
    for profile in "$HOME/.profile" "$HOME/.bashrc"; do
        if ! grep -qFx '# Dumlet Studio PATH' "$profile" 2>/dev/null; then
            cat >> "$profile" <<'PROFILE'

# Dumlet Studio PATH
case ":$PATH:" in
    *":$HOME/.local/bin:"*) ;;
    *) export PATH="$HOME/.local/bin:$PATH" ;;
esac
PROFILE
        fi
    done
else
    echo "Existing command preserved. Use $studio" >&2
fi

apps="${XDG_DATA_HOME:-$HOME/.local/share}/applications"
desktop=$(xdg-user-dir DESKTOP || true)
desktop=${desktop:-"$HOME/Desktop"}
python3 - "$studio" "$project" "$apps" "$desktop" <<'PY'
from pathlib import Path
import sys, subprocess, shutil

def quote(value):
    # Desktop entries unescape strings before parsing Exec arguments.
    value = ''.join(('\\' if c in '\\"$`' else '') + c for c in value)
    return '"' + value.replace('\\', '\\\\').replace('%', '%%') + '"'

studio, project, apps, desktop = sys.argv[1:]
entry = f"""[Desktop Entry]
Type=Application
Name=Dumlet Studio
Exec={quote(studio)} editor {quote(project)}
Icon=applications-development
Terminal=false
Categories=Development;
"""
for folder in dict.fromkeys([Path(apps), Path(desktop)]):
    if folder == Path.home():
        continue
    path = folder / 'dumlet-studio.desktop'
    try:
        folder.mkdir(parents=True, exist_ok=True)
        with path.open('x') as file:
            file.write(entry)
        path.chmod(0o755)
        if folder == Path(desktop) and shutil.which('gio'):
            subprocess.run(['gio', 'set', str(path), 'metadata::trusted', 'true'], stderr=subprocess.DEVNULL)
    except OSError as error:
        print(error, file=sys.stderr)
PY
printf 'Open Dumlet Studio: %q editor %q\n' "$studio" "$project"
if [[ -n ${DISPLAY:-}${WAYLAND_DISPLAY:-} ]]; then
    nohup "$studio" editor "$project" > "$prefix/editor.log" 2>&1 </dev/null &
fi
exit 0
__DUMLET_PAYLOAD__
