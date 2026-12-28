#!/usr/bin/env bash
# This trusted script never runs the untrusted build or its binaries.
set -euo pipefail
[[ "$GITHUB_REPOSITORY" == MingDa9916/Sunshine-HID && "$GITHUB_REF" == refs/heads/main ]]
[[ "$VERSION" =~ ^v[0-9]{4}\.[0-9]{1,4}\.[0-9]{1,9}$ && "$SHA" =~ ^[0-9a-f]{40}$ ]]
git fetch --no-tags "$RUNNER_TEMP/source.bundle" refs/heads/hid-candidate
test "$(git rev-parse FETCH_HEAD)" = "$SHA"
if [[ $SHA != "$GITHUB_SHA" ]]; then
  test "$(git rev-parse "$SHA^")" = "$GITHUB_SHA"
  git diff --exit-code "$GITHUB_SHA" "$SHA" -- .github ci-hid ':(exclude)ci-hid/base.json'
fi
test "$(git show "$SHA:ci-hid/base.json" | jq -r .version)" = "$VERSION"
pkg="Sunshine-HID-$VERSION-macOS-arm64.zip"
cd "$RUNNER_TEMP/package"
[[ -f "$pkg" && -f SHA256SUMS && ! -L "$pkg" && ! -L SHA256SUMS ]]
sha256sum "$pkg" | cmp - SHA256SUMS
unzip -tq "$pkg"
echo "Checked source $SHA and $(cat SHA256SUMS)" >> "$GITHUB_STEP_SUMMARY"
if [[ $PUBLISH != true || $GITHUB_EVENT_NAME != schedule ]]; then
  echo 'Dry run. No branch, tag or release will be modified.'
  exit 0
fi
cd "$GITHUB_WORKSPACE"
test "$(git ls-remote origin refs/heads/main | cut -f1)" = "$GITHUB_SHA"
test "$(git show "$SHA:ci-hid/base.json" | jq -r .tag)" = "$UPSTREAM"
test -z "$(git ls-remote origin "refs/tags/$VERSION")"
# Fast-forward only. A failed publish is retried from the saved version on the next run.
git push origin "$SHA:refs/heads/main"
export GH_REPO="$GITHUB_REPOSITORY"
cd "$RUNNER_TEMP/package"
gh release create "$VERSION" "$pkg" SHA256SUMS --target "$SHA" --latest \
  --title "Sunshine HID $VERSION" \
  --notes "基于 Sunshine $UPSTREAM 的 macOS Apple 芯片定制版。保留 HEVC 动态码率、中文界面与 Karabiner 桥接支持。临时签名，未经 Apple 公证。请先备份并核对录屏、辅助功能及键鼠服务签名许可。独立的键鼠、虚拟显示器和唤醒服务不包含在安装包中。"
gh release view "$VERSION" --json url,tagName,assets --jq '.url' >> "$GITHUB_STEP_SUMMARY"
