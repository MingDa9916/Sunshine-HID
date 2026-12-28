# Sunshine HID for macOS

面向 Apple 芯片 Mac 的社区定制版 Moonlight 串流主机，基于 [Sunshine 75d5886](https://github.com/SunshineStream/Sunshine/commit/75d5886528dd11aece7153979f2592e2a3bd3621)。遵循 [GPLv3](LICENSE)，保留[上游说明](README.upstream.md)和[声明](NOTICE)。此仓库独立发布。

[下载安装包](https://github.com/MingDa9916/Sunshine-HID/releases/latest) · [动态码率页面预览](docs/desktop-vbr.png)

## 安装与更新

v2026.1228.1 预编译包要求 Apple 芯片及 macOS 27.3 或更高版本。较早系统请按下文自行编译。下载 arm64 ZIP，对照 SHA256SUMS 校验后解压，将 Sunshine HID.app 拖入「应用程序」。本构建为本地临时签名，未经 Apple 公证。首次运行或更换版本后，可能需要在系统设置中允许打开，并重新授予录屏和辅助功能权限。更换版本前请备份现有配置，并保留本机操作途径。不要同时运行两个 Sunshine 实例。

管理首页和后台默认从本仓库的 GitHub Releases 检查版本，无需登录。后台默认每 24 小时检查一次，周期设为 0 可停用定时检查。默认只提示更新，安装由用户决定。请使用正式标签 v年.月日.序号，确保版本递增。

## 动态码率

在中文管理界面的「配置」中搜索「动态码率」，选择 VideoToolbox，保存并应用后重新串流。Moonlight 选择 HEVC。启用自动适配时，实际串流的像素数和帧率共同决定码率预算。无需为每块屏单独设置。平衡档在 60 帧下的参考值如下，单位为 Mbps。

| 串流尺寸 | 目标 | VBV 峰值参数 |
| --- | ---: | ---: |
| 1280×720 | 2 | 4 |
| 1920×1080 | 4 | 6 |
| 2560×1440 | 7 | 10 |
| 3840×2160 | 15 | 22 |

其他尺寸按像素数量分段线性插值或外推，自动帧率系数为帧率与 60 比值的平方根。客户端协商预算会限制编码参数。编码器按画面复杂度分配码量，网络瞬时流量还包含音频、纠错和协议开销。此功能不测量网络拥塞。macOS 26+ 支持的硬件编码器可用原生 HEVC VBR，初始化失败时回到常规编码。H.264 保留原有策略。

macOS 管理界面隐藏虚拟手柄状态和许可证卡片。独立的 Karabiner 键鼠桥接服务为可选依赖，未打包到应用中。缺少桥接服务时使用系统输入路径。安装包不包含个人设置、配对资料、键盘映射、虚拟显示器或唤醒服务。

## 构建

先按上游 macOS 构建说明准备 Xcode 和 macOS 26 SDK、CMake、Ninja、Node.js、npm、Boost、OpenSSL、Opus 和 miniupnpc 等依赖。使用 Git 克隆以获取子模块。

```sh
git clone --recurse-submodules https://github.com/MingDa9916/Sunshine-HID.git
cd Sunshine-HID
export BRANCH=main BUILD_VERSION=v2026.1228.1 COMMIT="$(git rev-parse HEAD)"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_DOCS=OFF -DBUILD_TESTS=OFF -DSUNSHINE_ENABLE_TRAY=OFF -DCMAKE_POLICY_VERSION_MINIMUM=3.5
cmake --build build --target sunshine
```

发布前确认新版前端位于应用包的 Contents/Resources/assets/web。公开版应用标识为 io.github.MingDa9916.SunshineHID，名称为 Sunshine HID。分发前移除前端构建统计文件 sunshine-esm-stats.json，使用 `strip -S -x` 清理本机构建路径。修改 Info.plist 后重新签名并验证。可选键鼠服务源码和构建说明见 [extras/karabiner](extras/karabiner)。已部署特定签名白名单的设备需要单独更新许可。

## 自动同步与发布

[GitHub Actions](https://github.com/MingDa9916/Sunshine-HID/actions/workflows/sunshine-hid.yml) 每天北京时间 04:23 检查官方最新稳定版。只有官方提交是 `ci-hid/base.json` 所记基线的后继才自动升级。保留本仓库的工作流和说明，上游说明存为 README.upstream.md。遇到历史分叉、冲突、定制改动丢失或测试失败时停止。检查 Actions 的失败通知和日志后再处理。公开仓库长期不活跃时请检查定时任务是否被 GitHub 暂停。

手动「Run workflow」只做验证，测试产物保留 14 天。没有可合并的新稳定版时，用当前主分支测试。定时任务会在新版本通过 macOS 编译、回归测试、中文界面测试、签名和校验后更新 main，发布独立版本号的 ZIP 与 SHA256SUMS。编译任务没有仓库写权限。Mac 仍需手动安装和复核权限，公开包和已有本地定制安装可能使用不同的应用标识。
