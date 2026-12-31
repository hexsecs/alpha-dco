#!/bin/sh
# Build the FM-1 release package from a clean checkout on Linux x86-64: fm1/release.sh X.Y.Z
# GitHub runs this for the signed release (.github/workflows/release.yml) and for pull requests (build.yml).
set -eu
version=${1:?usage: fm1/release.sh X.Y.Z}
cd "$(dirname "$0")/.."
# The pinned fm1-base commit, also named in fm1/README.md.
commit=6701f09b64f5ae2ec0f1a79f69b8b72af5f19bd5
export FM1_BASE="$PWD/build-fm1/sdk"
# Use fm1-base's own pinned, hash-checked toolchain and SDK files instead of whatever the runner provides.
unset JIELI_TOOLCHAIN AC79_SDK
[ -d "$FM1_BASE/.git" ] || git clone --quiet https://github.com/charlesvestal/fm1-base.git "$FM1_BASE"
git -C "$FM1_BASE" -c advice.detachedHead=false checkout --quiet "$commit"
git -C "$FM1_BASE" submodule update --quiet --init --recursive
# gitee.com sometimes drops a clone. Finished steps are skipped on a retry.
for try in 1 2 3; do
  if "$FM1_BASE/tools/setup_toolchain.sh" --only uv,python,jieli,ac79-sdk,fm1-reader; then break; fi
  [ "$try" -lt 3 ] || exit 1
  sleep 20
done
fm1/build.sh --host
fm1/build.sh --release "$version"
rm -rf build-fm1/release
mkdir -p build-fm1/release
cp "build-fm1/alpha-dco-$version.fwsc" build-fm1/release/
sha256sum "build-fm1/release/alpha-dco-$version.fwsc"
