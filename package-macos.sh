#!/bin/bash
# Package the signed build without modifying it. Check the mounted image before publishing it.
set -euo pipefail
cd "$(dirname "$0")"
build="$PWD/build-arm64"
app="$build/PVLSE_artefacts/Release/PVLSE.app"
version=$(/usr/libexec/PlistBuddy -c 'Print :CFBundleShortVersionString' "$app/Contents/Info.plist")
name="PVLSE-$version-arm64.dmg"
tmp=$(mktemp -d "$build/package.XXXXXX")
cleanup() {
  if [[ -d "$tmp/mount/PVLSE.app" ]]; then hdiutil detach "$tmp/mount" || return 1; fi
  rm -rf "$tmp"
}
trap cleanup EXIT
mkdir "$tmp/stage"
ditto "$app" "$tmp/stage/PVLSE.app"
ln -s /Applications "$tmp/stage/Applications"
hdiutil create -volname "PVLSE $version Apple Silicon" -srcfolder "$tmp/stage" \
  -format UDZO -fs HFS+ "$tmp/$name"
hdiutil verify "$tmp/$name"
hdiutil attach -readonly -nobrowse -mountpoint "$tmp/mount" "$tmp/$name"
test "$(readlink "$tmp/mount/Applications")" = /Applications
bundle="$tmp/mount/PVLSE.app"
codesign --verify --deep --strict "$bundle"
lipo -verify_arch arm64 "$bundle/Contents/MacOS/PVLSE"
if [[ -x "$bundle/Contents/MacOS/lame" ]]; then
  "$bundle/Contents/MacOS/lame" --version
fi
if find "$bundle/Contents" -type f \( -name PVLSE -o -name lame -o -name '*.dylib' \) \
    -exec otool -L {} + | grep -E '^[[:space:]]+/(opt/|usr/local/|Users/)'; then
  echo "Found non-system library dependency" >&2
  exit 1
fi
hdiutil detach "$tmp/mount"
mv "$tmp/$name" "$build/$name"
cd "$build"
shasum -a 256 "$name" > "$name.sha256"
echo "$build/$name"
