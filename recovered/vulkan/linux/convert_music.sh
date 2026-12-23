#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "${BASH_SOURCE[0]}")"
root="$(pwd -P)"
bank="$root/linux-data/GeneralUser-GS.sf2"
[[ -s "$bank" ]] || { echo 'Missing linux-data/GeneralUser-GS.sf2' >&2; exit 1; }
for tool in fluidsynth ffmpeg; do
    command -v "$tool" >/dev/null || { echo "Missing conversion tool: $tool" >&2; exit 1; }
done
output="$root/Enhanced/music"
mkdir -p -- "$output"
temp="$(mktemp -d "$output/.convert-XXXXXXXX")"
trap 'rm -rf -- "$temp"' EXIT
for n in 01 02 03 04 05 06; do
    input="$root/Extracted/midi/Music$n.mid"
    [[ -s "$input" ]] || { echo "Missing input: $input" >&2; exit 1; }
    echo "Converting Music$n..."
    fluidsynth -ni -F "$temp/Music$n.wav" -r 44100 "$bank" "$input"
    ffmpeg -hide_banner -loglevel error -nostdin -y -i "$temp/Music$n.wav" \
        -codec:a libmp3lame -b:a 192k "$temp/Music$n.mp3"
    [[ -s "$temp/Music$n.mp3" ]] || exit 1
    rm -- "$temp/Music$n.wav"
done
# Commit only when all six conversions have succeeded.
for n in 01 02 03 04 05 06; do mv -f -- "$temp/Music$n.mp3" "$output/Music$n.mp3"; done
echo "Music converted: $output"
