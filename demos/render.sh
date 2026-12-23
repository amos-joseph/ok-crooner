#!/usr/bin/env bash
# Render the milestone 1 demos: demos/render.sh <build dir> [output dir]
set -euo pipefail
cd "$(dirname "$0")/.."
cli="${1:?build directory}/retrovox-cli"; out="${2:-out/m1}"
mkdir -p "$out"
for mode in vintage clean; do
  flag=""; [ $mode = clean ] && flag="--clean"
  "$cli" --say "Hello, I am a computer. It sure is great to get out of that bag." $flag --out "$out/1-speech-$mode.wav" &
  "$cli" --score demos/hello-world.json $flag --out "$out/2-hello-world-$mode.wav" &
  "$cli" --score demos/daisy-bell.json $flag --out "$out/3-daisy-bell-$mode.wav" &
  "$cli" --score demos/long-short.json $flag --out "$out/4-long-short-$mode.wav" &
done
wait
