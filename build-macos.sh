#!/bin/bash
# Native Apple Silicon build. Run from the repository root or via an absolute path.
set -euo pipefail
cd "$(dirname "$0")"
[[ $(uname -sm) == "Darwin arm64" ]] || { echo "Run on Apple Silicon without Rosetta" >&2; exit 1; }
export RUSTUP_TOOLCHAIN="${RUSTUP_TOOLCHAIN:-stable}"
export CMAKE_BUILD_PARALLEL_LEVEL="${CMAKE_BUILD_PARALLEL_LEVEL:-4}"
build="$PWD/build-arm64"
case "${1:-}" in
  "") targets=(PVLSE); probe=OFF ;;
  --test) targets=(PVLSE AutomationProbe_VST3); probe=ON ;;
  *) echo "Usage: $0 [--test]" >&2; exit 2 ;;
esac
cmake -S PVLSE -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=13.0 \
  -DPVLSE_UPDATE_ONLY=ON -DPVLSE_BUILD_AUTOMATION_PROBE="$probe"
cmake --build "$build" --target "${targets[@]}"
app="$build/PVLSE_artefacts/Release/PVLSE.app"
contents="$app/Contents"
lipo -verify_arch arm64 "$contents/MacOS/PVLSE"
licenses="$contents/Resources/Licenses"
ditto PVLSE/Licenses "$licenses"
cp PVLSE/{LICENSE.txt,THIRD_PARTY.md} "$licenses/"
# Only copy the optional encoder from Homebrew. Never sign the installed binaries.
encoder="$contents/MacOS/lame"
lib="$contents/Frameworks/libmpg123.0.dylib"
rm -f "$encoder" "$lib"
if command -v brew >/dev/null && prefix=$(brew --prefix lame 2>/dev/null) && [[ -x "$prefix/bin/lame" ]]; then
  lipo -verify_arch arm64 "$prefix/bin/lame"
  cp "$prefix/bin/lame" "$encoder"
  chmod u+w "$encoder"
  cp "$prefix/COPYING" "$licenses/LAME-COPYING.txt"
  dep=$(otool -L "$encoder" | awk '/\/libmpg123\.0\.dylib / {print $1}')
  if [[ -n "$dep" ]]; then
    mpg=$(brew --prefix mpg123)
    mkdir -p "$contents/Frameworks"
    cp "$mpg/lib/libmpg123.0.dylib" "$lib"
    chmod u+w "$lib"
    lipo -verify_arch arm64 "$lib"
    install_name_tool -id @rpath/libmpg123.0.dylib "$lib"
    install_name_tool -change "$dep" '@executable_path/../Frameworks/libmpg123.0.dylib' "$encoder"
    cp "$mpg/COPYING" "$licenses/mpg123-COPYING.txt"
    cp "$mpg/AUTHORS" "$licenses/mpg123-AUTHORS.txt"
    codesign --force --sign - "$lib"
  fi
  codesign --force --sign - "$encoder"
  "$encoder" --version
elif [[ $probe == ON ]]; then
  echo "Install Homebrew lame to test MP3 export" >&2
  exit 1
fi
codesign --force --sign - "$app"
codesign --verify --deep --strict "$app"
echo "$app"
if [[ $probe == ON ]]; then
  bash QA/macos.sh "$build"
fi
