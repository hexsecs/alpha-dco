#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
sdk=${FM1_BASE:?Set FM1_BASE to a configured fm1-base checkout}
app="$sdk/alpha-dco"
# The RemoteFM1 manifest reads git HEAD from its staging directory.
version=
target=device
board=fm1
for arg do
  case "$arg" in
    --rfm1|--web|--host) target=$arg ;;
    --smk37) board=smk37 ;;
    [0-9]*) version=$arg ;;
  esac
done
if [ "$board" = smk37 ]; then
  case "$target" in --rfm1|--web) echo "RemoteFM1 and web builds are for the FM-1 only" >&2; exit 2 ;; esac
  [ -d "$sdk/bsp/boards/smk37" ] || { echo "FM1_BASE has no SMK-37 board. See fm1/README.md" >&2; exit 2; }
fi
if [ "$target" = --rfm1 ]; then app="$PWD/build-fm1/remote"; fi
mkdir -p "$app/fm1" build-fm1
cp fm1/card.png "$app/fm1/"
cp fm1/stack_ir.py fm1/*.c fm1/*.h fm1/fm1.toml fm1/words.tsv "$app/"
if [ "$board" = smk37 ]; then cp fm1/smk37.toml "$app/fm1.toml"; fi
src=docs/design/soft-focus/prototype
node ios/factory-programs.cjs "$src/state.js" "$src/library.js" build-fm1/factory.h
c++ -std=c++17 -Icore -Ibuild-fm1 fm1/tables.cpp -o build-fm1/tables
build-fm1/tables > "$app/tables.h"
# Pillow loads FriBiDi dynamically on macOS, as in fm1-base's font build.
DYLD_FALLBACK_LIBRARY_PATH="${DYLD_FALLBACK_LIBRARY_PATH:+$DYLD_FALLBACK_LIBRARY_PATH:}/opt/homebrew/lib:/usr/local/lib:/usr/lib" \
  "$sdk/.venv/bin/python" fm1/readout.py "$sdk" "$app/readout.h"
for arg do
  shift
  if [ "$arg" != --smk37 ]; then set -- "$@" "$arg"; fi
done
"$sdk/.venv/bin/python" "$sdk/tools/build.py" "$app" "$@"
if [ "$board" = smk37 ]; then
  if [ "$target" = --host ]; then "$app/build/host/alpha-dco-smk37-elite_host" fm1/smk37-test.txt "$PWD/build-fm1"
  else cp "$app/build/alpha-dco-smk37-elite${version:+-$version}.fwsc" build-fm1/
  fi
  exit
fi
case "$target" in
  --host)
    "$app/build/host/alpha-dco_host" fm1/test.txt "$PWD/build-fm1"
    "$app/build/host/alpha-dco_host" fm1/release-test.txt "$PWD/build-fm1"
    "$app/build/host/alpha-dco_host" fm1/midi-test.txt "$PWD/build-fm1"
    "$sdk/.venv/bin/python" fm1/check-release.py
    "$sdk/.venv/bin/python" fm1/check-import.py "$sdk" "$app/build/host/alpha-dco_host" ;;
  --web)
    python3 fm1/site.py "$sdk" "$app" build-fm1/site
    manager=build-fm1/site/presets
    mkdir -p "$manager" build-fm1/site/companion
    cp fm1/companion/index.html fm1/companion/import.js "$manager/"
    cp "$sdk/web/fm1ports.js" build-fm1/site/
    cp "$sdk/web/companion/companion.js" build-fm1/site/companion/
    em++ -std=c++17 -O2 -Icore -Ifm1 fm1/companion/decode.cpp --no-entry \
      -sMODULARIZE -sEXPORT_ES6 -sALLOW_MEMORY_GROWTH -sEXPORTED_RUNTIME_METHODS=HEAPU8 \
      -sEXPORTED_FUNCTIONS=_bank_input,_bank_output,_bank_size,_decode_bank -o "$manager/decode.mjs"
    ;;
  --rfm1)
    if [ -n "$version" ]; then cp "$app/build/alpha-dco-$version.rfm1" build-fm1/
    else cp "$app"/build/rfm1/*.rfm1 build-fm1/
    fi ;;
  device) cp "$app/build/alpha-dco${version:+-$version}.fwsc" build-fm1/ ;;
esac
