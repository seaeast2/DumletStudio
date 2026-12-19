#!/usr/bin/env bash
# Capture the entire working directory, including ignored files and .git.
set -euo pipefail
umask 077
cd "$(dirname "$0")/.."
name=${PWD##*/}
cd ..
archive="$name-$(date +%Y%m%d-%H%M%S).tar.gz"
tmp=$(mktemp -d .caanoo-backup.XXXXXXXX)
trap 'rm -r -- "$tmp"' EXIT
echo "Backing up $name including private files and SDK archives..."
tar -cf - -- "$name" | gzip -1 > "$tmp/$archive"
(
    cd "$tmp"
    tar -tzf "$archive" >/dev/null
    sha256sum "$archive" > "$archive.sha256"
)
# Hard links publish complete files without overwriting an earlier backup.
ln "$tmp/$archive" "$archive"
ln "$tmp/$archive.sha256" "$archive.sha256"
printf '%s\n' "$PWD/$archive" "$PWD/$archive.sha256"
