#!/bin/bash
# Optional dry run on an Intel Mac when the Apple Silicon queue is full.
# Native tests already passed in build.sh. Only the arm64 app is archived.
set -euo pipefail
[[ $GITHUB_EVENT_NAME == workflow_dispatch && $(uname -m) == x86_64 ]]
prefix="$RUNNER_TEMP/arm-libs"
mkdir -p "$prefix"
for formula in boost openssl@4 miniupnpc opus; do
  metadata=$(curl --fail --silent --show-error --retry 3 "https://formulae.brew.sh/api/formula/$formula.json" | jq -ec '.bottle.stable.files.arm64_tahoe')
  url=$(jq -er .url <<< "$metadata")
  hash=$(jq -er .sha256 <<< "$metadata")
  [[ $url == https://ghcr.io/v2/homebrew/* && $hash =~ ^[0-9a-f]{64}$ ]]
  archive="$RUNNER_TEMP/$formula.tar.gz"
  curl --fail --silent --show-error --retry 3 -L -H 'Authorization: Bearer QQ==' "$url" -o "$archive"
  echo "$hash  $archive" | shasum -a 256 -c -
  tar xf "$archive" -C "$prefix" --strip-components=2
done
for pc in "$prefix"/lib/pkgconfig/*.pc; do
  sed -i '' "s|^prefix=.*|prefix=$prefix|" "$pc"
done
export CMAKE_PREFIX_PATH="$prefix" PKG_CONFIG_PATH="$prefix/lib/pkgconfig"
b=cmake-build-cross
map="-ffile-prefix-map=$PWD=/src -ffile-prefix-map=$HOME=/builder"
cmake -G Ninja -B "$b" -S . -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_OSX_ARCHITECTURES=arm64 -DFFMPEG_RELEASE_ASSET_NAME=Darwin-arm64-ffmpeg-encode.tar.gz \
  -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DBUILD_DOCS=OFF -DBUILD_TESTS=OFF \
  -DSUNSHINE_ENABLE_TRAY=OFF -DOPENSSL_USE_STATIC_LIBS=ON -DBOOST_USE_STATIC=ON \
  -DOPENSSL_ROOT_DIR="$prefix" -DOpus_ROOT_DIR="$prefix" \
  "-DCMAKE_CXX_FLAGS=$map" "-DCMAKE_C_FLAGS=$map"
cmake --build "$b" --target sunshine --parallel 3
bash ci-hid/package.sh "$b/Sunshine.app"
