#!/bin/bash
# Run only in a disposable Mac checkout. Never launch a live stream.
set -euo pipefail
: "${BUILD_VERSION:?}" "${COMMIT:?}" "${RUNNER_TEMP:?}"
[[ $(uname -m) == arm64 || ( $(uname -m) == x86_64 && $GITHUB_EVENT_NAME == workflow_dispatch ) ]]
test "$(git rev-parse HEAD)" = "$COMMIT"
export BRANCH=main HOMEBREW_NO_AUTO_UPDATE=1
stage=${1:-all}
case "$stage" in setup|configure|compile|test|package|all) ;; *) exit 2 ;; esac
if [[ $stage == setup || $stage == all ]]; then
  git submodule update --init --depth 1 third-party/lizardbyte-common
  git -C third-party/lizardbyte-common submodule update --init --depth 1 third-party/googletest
  brew install boost cmake ninja pkgconf miniupnpc openssl@4 opus
fi
# Match upstream's minimum OS but always compile the macOS 26+ VBR code.
if [[ "$(sw_vers -productVersion | cut -d. -f1)" == 15 ]]; then
  export DEVELOPER_DIR=/Applications/Xcode_26.3.app/Contents/Developer
  export MACOSX_DEPLOYMENT_TARGET=15.0
else
  export MACOSX_DEPLOYMENT_TARGET=26.0
fi
test "$(xcrun --sdk macosx --show-sdk-version | cut -d. -f1)" -ge 26
xcodebuild -version
node --version
xcrun --sdk macosx --show-sdk-version
map="-ffile-prefix-map=$PWD=/src -ffile-prefix-map=$HOME=/builder"
b=cmake-build-hid
if [[ $stage == configure || $stage == all ]]; then
cmake -G Ninja -B "$b" -S . -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DBUILD_DOCS=OFF -DBUILD_TESTS=ON \
  -DSUNSHINE_ENABLE_TRAY=OFF -DOPENSSL_USE_STATIC_LIBS=ON -DBOOST_USE_STATIC=ON \
  -DOPENSSL_ROOT_DIR="$(brew --prefix openssl@4)" -DOpus_ROOT_DIR="$(brew --prefix opus)" \
  "-DCMAKE_CXX_FLAGS=$map" "-DCMAKE_C_FLAGS=$map"
fi
if [[ $stage == compile || $stage == all ]]; then
  cmake --build "$b" --target sunshine test_sunshine --parallel 2
fi
if [[ $stage == test || $stage == all ]]; then
(
  cd "$b/tests"
  ./test_sunshine --gtest_filter='BoostVersionConsistencyTest.SupportedBuildsInstallStaticSystemPackages:VTEncoder.DesktopVbr*:UpdateCheck.*:UpdateSettings.*:ConfigPersistenceTest.ReadsVideoToolboxRates:ConfigPersistenceTest.ReadsUpdateCheckSettings' --gtest_output=xml:hid-tests.xml
  python3 - <<'PY'
import xml.etree.ElementTree as ET
cases = ET.parse('hid-tests.xml').findall('.//testcase')
for name in ('SupportedBuildsInstallStaticSystemPackages', 'DesktopVbrReferenceModes', 'DesktopVbrSwitchesAndLimits', 'ReadsVideoToolboxRates',
             'ReadsUpdateCheckSettings', 'RequiresOptInForThePackageCommand', 'RejectsInvalidVersionsAndResponses'):
    if not any(c.get('name') == name and c.get('result') == 'completed' for c in cases):
        raise SystemExit('Required regression test missing or skipped: ' + name)
print(len(cases), 'selected tests passed')
PY
)
npm ci --prefix ci-hid --ignore-scripts --no-fund --no-audit
export WEBROOT="$PWD/$b/Sunshine.app/Contents/Resources/assets/web"
if [[ ! -x '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome' ]]; then
  ci-hid/node_modules/.bin/playwright-core install chromium
fi
node ci-hid/check.cjs
fi
if [[ $stage == package || $stage == all ]]; then
if [[ $(uname -m) == x86_64 ]]; then
  bash ci-hid/cross.sh
else
  bash ci-hid/package.sh "$b/Sunshine.app"
fi
fi
