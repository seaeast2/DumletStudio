#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
report=$(file "$1" && readelf -W -h -l -d "$1")
printf '%s\n' "$report"
for pattern in 'Class:.*ELF32' 'Data:.*little endian' 'Machine:.*ARM$' 'Requesting program interpreter: /lib/ld-linux\.so\.3\]' 'NEEDED.*\[libSDL-1\.2\.so\.0\]'; do
  grep -Eq "$pattern" <<<"$report" || { echo "ELF check failed: $pattern" >&2; exit 1; }
done
