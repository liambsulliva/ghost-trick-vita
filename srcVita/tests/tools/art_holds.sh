#!/bin/sh
# plays the whole game in parallel parts and adds up the time the picture stands still for art
# usage: art_holds.sh <art_timeline> <set folder> <output folder> [art_timeline options]
set -eu
tool=$1
set_folder=$2
output=$3
shift 3
parts=${ART_HOLD_PARTS:-24}
game_ticks=${ART_HOLD_TICKS:-2400000}
part_ticks=$((game_ticks / parts))
mkdir -p "$output"
rm -f "$output"/part_*.txt "$output"/part_*.log
part=0
while [ "$part" -lt "$parts" ]; do
    printf '%s %s %s\n' "$(printf %02d "$part")" "$((part * part_ticks))" "$(((part + 1) * part_ticks))"
    part=$((part + 1))
done | xargs -P "${ART_HOLD_JOBS:-10}" -L 1 sh -c 'part=$5; from=$6; to=$7; "$1" "$2" --from "$from" --to "$to" $4 > "$3/part_$part.txt" 2> "$3/part_$part.log"' part "$tool" "$set_folder" "$output" "$*"
