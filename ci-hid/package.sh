#!/bin/bash
# Construct the public package from an allowlist and verify the extracted zip.
set -euo pipefail
: "${BUILD_VERSION:?}" "${COMMIT:?}" "${RUNNER_TEMP:?}"
src="$1/Contents"
tmp=$(mktemp -d "$RUNNER_TEMP/hid.XXXXXXXX")
dst="$tmp/dist"
app="$dst/Sunshine HID.app"
exe="$app/Contents/MacOS/Sunshine"
assets="$app/Contents/Resources/assets"
plist="$app/Contents/Info.plist"
mkdir -p "$assets" "$(dirname "$exe")" "$RUNNER_TEMP/artifacts"
cp LICENSE NOTICE README.md "$dst/"
cp "$src/Info.plist" "$plist"
cp "$src/Resources/sunshine.icns" "$app/Contents/Resources/"
cp "$src/Resources/assets/"*.png "$assets/"
cp src_assets/macos/assets/apps.json "$assets/"
ditto --norsrc --noextattr --noacl "$src/Resources/assets/web" "$assets/web"
rm -f "$assets/web/sunshine-esm-stats.json"
test -s "$assets/web/index.html"
install -m 755 "$src/MacOS/Sunshine" "$exe"
strip -S -x "$exe"
lipo -verify_arch arm64 "$exe"
otool -L "$exe"
if otool -L "$exe" | tail -n +2 | grep -Ev '^[[:space:]]*(/System/Library/|/usr/lib/)'; then
  echo "::error::Unbundled runtime dependency"
  exit 1
fi
plutil -replace CFBundleIdentifier -string io.github.MingDa9916.SunshineHID "$plist"
for key in CFBundleName CFBundleDisplayName; do
  plutil -replace "$key" -string 'Sunshine HID' "$plist"
done
for key in CFBundleVersion CFBundleShortVersionString; do
  plutil -replace "$key" -string "${BUILD_VERSION#v}" "$plist"
done
codesign --force -s - --options runtime "$app"
codesign --verify --strict "$app"
python3 - "$dst" <<'PY'
import pathlib, re, sys
for p in pathlib.Path(sys.argv[1]).rglob('*'):
    if p.is_symlink():
        raise SystemExit('Symlink in distribution')
    if p.is_file() and re.search(rb'github_pat_|gh[pousr]_[a-zA-Z0-9]{24,}|-----BEGIN [A-Z ]*PRIVATE KEY-----|/Users/(?!runner/)[^/\x00\s]+/', p.read_bytes()):
        raise SystemExit('Potential private data in ' + p.name)
PY
pkg="Sunshine-HID-$BUILD_VERSION-macOS-arm64.zip"
cd "$RUNNER_TEMP/artifacts"
ditto -c -k --norsrc --noextattr --noacl "$dst" "$pkg"
shasum -a 256 "$pkg" >SHA256SUMS
shasum -a 256 -c SHA256SUMS
ditto -x -k "$pkg" "$tmp/verify"
check="$tmp/verify/Sunshine HID.app"
codesign --verify --strict "$check"
mkdir -p "$tmp/home"
binary="$check/Contents/MacOS/Sunshine"
if [[ $(uname -m) == x86_64 ]]; then
  test "$GITHUB_EVENT_NAME" = workflow_dispatch
  # Check arm64 metadata statically and execute the matching native binary.
  grep -aFq "$COMMIT" "$binary"
  grep -aFq "${BUILD_VERSION#v}" "$binary"
  binary=cmake-build-hid/Sunshine.app/Contents/MacOS/Sunshine
  binary="$GITHUB_WORKSPACE/src-hid/$binary"
  echo 'Intel dry run. Native tests executed on x86_64. arm64 verified statically.' >> "$GITHUB_STEP_SUMMARY"
fi
HOME="$tmp/home" "$binary" "log_path=$tmp/version.log" --version >"$tmp/output" 2>&1
grep -F "Sunshine version: ${BUILD_VERSION#v} commit: $COMMIT" "$tmp/output"
