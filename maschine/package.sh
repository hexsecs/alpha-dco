#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
out="$PWD/build-maschine"
sdk=${VST3_SDK:-"$out/vst3sdk"}
stage=$(mktemp -d "$out/package.XXXXXX")
panel="$stage/Panel"
python3 maschine/artwork.py "$panel"
python3 maschine/check_install.py "$panel"
lua maschine/check.lua "$panel/Scripts/Maschine/MaschineMH1071/Pages/AlphaPanel.lua" \
  "$panel/stylesheets/Maschine/HW/MaschineMH1071/AlphaPanel.txt"
mkdir -p "$stage/Native Instruments/VST"
cp -R "$out/AlphaDCO.vst3" "$stage/Native Instruments/VST/"
cp LICENSE maschine/README.md maschine/Panel-LICENSE.txt maschine/prepare.py "$stage"
cp "$sdk/LICENSE.txt" "$stage/VST3-SDK-LICENSE.txt"
git rev-parse HEAD > "$stage/source-commit.txt"
(cd "$stage" && zip -q -r "$stage/../AlphaDCO-new.zip" .)
mv "$out/AlphaDCO-new.zip" "$out/AlphaDCO-MaschinePlus.zip"
