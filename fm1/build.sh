#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
sdk=${FM1_BASE:?Set FM1_BASE to a configured fm1-base checkout}
app="$sdk/alpha-dco"
mkdir -p "$app" build-fm1
cp fm1/stack_ir.py fm1/*.c fm1/*.h fm1/fm1.toml fm1/words.tsv "$app/"
src=docs/design/soft-focus/prototype
node ios/factory-programs.cjs "$src/state.js" "$src/library.js" build-fm1/factory.h
c++ -std=c++17 -Icore -Ibuild-fm1 fm1/tables.cpp -o build-fm1/tables
build-fm1/tables > "$app/tables.h"
"$sdk/.venv/bin/python" "$sdk/tools/build.py" "$app" "$@"
case "${1-}" in
  --host) "$app/build/host/alpha-dco_host" fm1/test.txt "$PWD/build-fm1" ;;
  "") cp "$app/build/alpha-dco.fwsc" build-fm1/ ;;
esac
