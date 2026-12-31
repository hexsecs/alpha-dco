#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
out="$PWD/build-maschine"
sdk=${VST3_SDK:-"$out/vst3sdk"}
mkdir -p "$out"
if [ ! -d "$sdk" ]; then
  git clone --depth 1 --branch v3.8.0_build_66 https://github.com/steinbergmedia/vst3sdk "$sdk"
fi
git -C "$sdk" submodule update --init --depth 1 base cmake pluginterfaces public.sdk
src=docs/design/soft-focus/prototype
node ios/factory-programs.cjs "$src/state.js" "$src/library.js" "$out/FactoryPrograms.h"
docker build --platform linux/amd64 -t alpha-dco-build:22.04 - < maschine/Dockerfile
docker run --rm --platform linux/amd64 --network none \
  -v "$PWD/ios/PlayMonitor.h:/src/ios/PlayMonitor.h:ro" \
  -v "$PWD/core:/src/core:ro" -v "$PWD/maschine:/src/maschine:ro" \
  -v "$sdk:/sdk:ro" -v "$out:/out" alpha-dco-build:22.04 sh -ec '
    cmake -G Ninja -S /src/maschine -B /out -DSDK_ROOT=/sdk -DCMAKE_BUILD_TYPE=Release
    cmake --build /out -j4
    /out/bin/Release/validator /out/AlphaDCO.vst3
    # The probe adds its own SysEx files, so it needs a card of its own.
    card="/out/test-card/Native Instruments"
    rm -rf "$card"
    mkdir -p "$card/VST"
    cp -R /out/AlphaDCO.vst3 "$card/VST/"
    /out/bin/Release/probe "$card/VST/AlphaDCO.vst3/Contents/x86_64-linux/AlphaDCO.so"
    binary=/out/AlphaDCO.vst3/Contents/x86_64-linux/AlphaDCO.so
    objdump -p "$binary" | grep NEEDED
    version=$(readelf --version-info "$binary" | grep -oE "GLIBC_[0-9.]+" | sort -Vu | tail -1)
    echo "Highest glibc requirement $version"
    test -n "$version" && dpkg --compare-versions "${version#GLIBC_}" le 2.35
  '
