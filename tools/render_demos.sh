#!/bin/sh
# Rebuild fm1/demos/*.mp3. Prints the waveform paths used in fm1/home.html. Needs Node and FFmpeg.
set -eu
cd "$(dirname "$0")/.."
work=build-demos
prototype=docs/design/soft-focus/prototype
mkdir -p "$work" fm1/demos
node ios/factory-programs.cjs "$prototype/state.js" "$prototype/library.js" "$work/FactoryPrograms.h"
c++ -std=c++17 -O2 -Icore "-I$work" tools/demos.cpp core/Voice.cpp -o "$work/demos"
"$work/demos" "$work"
for source in "$work"/*.f32; do
  name=$(basename "$source" .f32)
  ffmpeg -v error -y -f f32le -ar 44100 -ac 2 -i "$source" -b:a 128k "fm1/demos/$name.mp3"
done
