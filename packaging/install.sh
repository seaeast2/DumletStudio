#!/usr/bin/env bash
# Self-extracting Dumlet Studio installer. The generator appends the payload.
set -euo pipefail
umask 022
prefix=${1:-"$HOME/.local/opt/dumlet-studio"}
if [[ $prefix == --help || $# -gt 1 ]]; then
    echo "Usage: $0 [new-install-directory]"
    exit 0
fi
[[ $(uname -sm) == 'Linux x86_64' ]] || { echo 'Requires x86_64 Linux.' >&2; exit 1; }
[[ -x /lib/ld-linux.so.2 ]] || { echo 'Install libc6-i386 for GPH GCC.' >&2; exit 1; }
command -v python3 >/dev/null || { echo 'Install Python 3 for SD card packaging.' >&2; exit 1; }
prefix=$(realpath -m -- "$prefix")
[[ ! -e $prefix && ! -L $prefix ]] || { echo "Destination already exists: $prefix" >&2; exit 1; }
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
printf 'Installed Dumlet Studio in %s\n' "$prefix"
printf '  %q init ~/CaanooGame\n  %q editor ~/CaanooGame\n' "$prefix/bin/dumlet-studio" "$prefix/bin/dumlet-studio"
exit 0
__DUMLET_PAYLOAD__
