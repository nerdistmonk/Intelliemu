#!/bin/bash
# Usage: tests/replay.sh <build-dir> <bios-dir> <out-file> <rom-dir>...
# The BIOS folder must hold exec.bin, grom.bin and ecs.bin.
# Replays every cartridge under the ROM folders and writes one fingerprint line per checkpoint.
# A cartridge with a .cfg beside it in a "Bankswitch" folder is loaded with the bankswitching loader.
# Compare two runs with diff. REPLAY_FRAMES (default 1800, 30 seconds of play) sets the length.
set -u
if [ $# -lt 4 ]; then
    sed -n '2,6p' "$0" >&2
    exit 2
fi
build=$1 bios=$2 out=$3
shift 3
frames=${REPLAY_FRAMES:-1800}
log=$out.log
: >"$out"
: >"$log"
total=0 failed=0

for dir in "$@"; do
    while IFS= read -r -d '' rom; do
        args=()
        if [[ $rom == */Bankswitch/* && -f ${rom%.*}.cfg ]]; then args=(bankswitch); fi
        name=${rom#"$dir"/}
        total=$((total + 1))
        result=$(timeout -k 5 120 "$build/replay" "$build/intelliemu.so" "$bios" "$rom" "$frames" "${args[@]}" 2>"$log.one")
        rc=$?
        # The core also prints to stdout, so keep only the runner's own lines
        grep -E '^(frame=|load failed)' <<<"$result" | sed "s|^|$name: |" >>"$out"
        if [ $rc -ne 0 ] || grep -qE 'runtime error|ERROR: AddressSanitizer' "$log.one"; then
            failed=$((failed + 1))
            echo "$name: rc=$rc" >>"$out"
            { echo "== $name (rc=$rc)"; cat "$log.one"; } >>"$log"
        fi
    done < <(find "$dir" -type f \( -iname '*.int' -o -iname '*.bin' -o -iname '*.rom' \) -print0 | LC_ALL=C sort -z)
done
rm -f "$log.one"
static=$(grep -cE "frame=$frames .*changes=1\$" "$out")
echo "$total cartridges, $failed with errors (details in $log), $static with a picture that never changed"
