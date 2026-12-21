#!/bin/sh
# adds up the late songs and sounds of a whole-game replay, and fails when there are any
# usage: late_audio.sh <output folder of art_holds.sh>
set -eu
cat "$1"/part_*.txt | awk '
$1 == "late_song" || $1 == "late_sound" { print; next }
$1 == "audio" { parts++; for (i = 2; i <= NF; i++) { split($i, pair, "="); total[pair[1]] += pair[2] } }
END {
    printf "audio parts=%d songs=%d song_changes=%d late_songs=%d sounds=%d late_sounds=%d\n", parts, total["songs"], total["song_changes"], total["late_songs"], total["sounds"], total["late_sounds"]
    if (parts == 0 || total["songs"] == 0 || total["sounds"] == 0 || total["late_songs"] + total["late_sounds"] > 0) exit 1
}'
