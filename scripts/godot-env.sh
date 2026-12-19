# Source from the project root.
bin=${GODOT:-}
if [[ -z $bin ]]; then
    for f in build/godot/Godot*_linux.x86_64 godot4 godot; do
        if command -v "$f" >/dev/null; then bin=$f; break; fi
    done
fi
[[ -n $bin ]] || { echo 'Set GODOT to the Godot 4 Linux executable' >&2; exit 1; }
export XDG_DATA_HOME="$PWD/build/godot-data" XDG_CONFIG_HOME="$PWD/build/godot-config" XDG_CACHE_HOME="$PWD/build/godot-cache"
