# Features

## Purpose
以 C++20 共享浏览配置和决策逻辑，区分无外部运行库的文本阅读与完整网页模式。

## Status Rules
implemented 已实现且有对应验证，in progress 正在实现或等待验证，deferred 按需求预留。

## Current Capabilities
- implemented · [v1.3.0](https://github.com/forever-zephyr/my_new_browser/releases/tag/v1.3.0) 在集成分支通过九项检查后合入 main。支持首次解压先输入、紧凑固定标签、左右关闭、相邻新建、地址全选和键盘移动。重新下载两种 Chromium 包共 80 次启动通过，三种 Windows 增量升级通过。见[验收记录](docs/analysis/desktop-optimization.md)。
- implemented · Windows 可选后台自动休眠。按最近访问顺序和离开时间决定候选，默认关闭。tests/windows_recent.py 覆盖两类宿主真实一分钟、站点保护、唤醒和会话。
- implemented · Windows 完整版与 Compact 的扩展管理器支持两类 MV3 选项页。tests/windows_extensions.py 覆盖选项页来源、storage.local、无按钮、临时禁用和清单变化。
- implemented · [v1.2.0](https://github.com/forever-zephyr/my_new_browser/releases/tag/v1.2.0) 于 2027-01-01 发布。三种 Windows 增量升级、公开包共 120 次启动及千条书签联想见 [桌面验收](docs/analysis/desktop-transfer.md)。与 Chrome 及 v1.1.0 的同机结果见 [资源评审](docs/analysis/chrome-ux-review.md)。
- implemented · 2027-01-01 导入 Chrome 导出的 UTF-8 书签 HTML，保留本机标题与最内层分组，Chrome 159 实际导出与阅读版导入通过。见 [验收记录](docs/analysis/desktop-transfer.md)。
- implemented · 2027-01-01 桌面迁移。保留跨端 JSON，新增带预览的 Windows 桌面备份和书签合并。src/core/profile.cpp 与 src/win32/migration.inl 负责校验及本地应用，验证取消、损坏、回滚和重启。
- implemented · 2027-01-01 本地 MV3 管理增加工具栏固定和隐藏，区分按钮可见性与扩展启用状态，验证重启、权限变化和临时标签。
- implemented · Windows 首次导航按实际视口创建子窗口，减少重复布局，支持手动保留最近三个网页，设置窗口跟随浅深主题。两档窗口回归见 [验收记录](docs/analysis/desktop-parity.md)，测试见 tests/windows_recent.py 和 tests/windows_preferences.py。
- implemented · v1.0.2 Windows Compact 仅裁剪内核翻译。公开下载的两款 Chromium ZIP 共 80 次启动均通过。v0.7.0 完整版和静态阅读版升级至 v1.0.2、保留用户测试数据及重启通过。见 [验收记录](docs/analysis/desktop-parity.md)。
- implemented · Windows 同版本 Chromium 已全量重编，去掉 CEF 指针实例调试记录。通过设置、下载、MV3、临时权限和 40 次启动回归。见 [内核验证](docs/analysis/engine.md)。
- implemented · Windows 完整版和 Compact 共用同站进程复用设置，重启后生效，默认关闭。五轮开关对照与适用边界见 [评审](docs/analysis/chrome-ux-review.md)。
- implemented · v0.9 候选版的三组启动、登录偏好和扩展回归通过。见 tests/windows_stability.py、tests/windows_preferences.py 和 tests/windows_extensions.py。尚不能断言已解决全部偶发等待。
- implemented · v0.8 原生设置中心与独立启动选项，见 src/win32/preferences.inl 和 tests/windows_preferences.py。Windows 完整版增加内存临时标签和当前来源的通知、麦克风与摄像头权限，见 tests/windows_temporary.py 与 tests/windows_permissions.py。已验证软件权限状态，未调用物理设备。
- implemented · v0.7 Shift+Esc 按需资源窗口与来源保护，两档均验证休眠和重载。完整版可选后台链接首次选中才加载，已验证不同链接与重复链接。见 src/win32/resources.inl 和 tests/windows_navigation.py。
- implemented · v0.6 地址联想与标签检索已接入，见 src/win32/omnibox.inl 和 tests/windows_local.py。已加入本地快捷网站、书签栏和单层文件夹，两档 Windows 解压验证通过。
- implemented · Android 系统 WebView 后台单页休眠、确认与唤醒通过 API 30 模拟器。可选后台优先级开关默认关闭，未测系统强制回收。
- implemented · v0.5 交互与标签管理。对照 [评审](docs/analysis/chrome-ux-review.md) 修复地址编辑、链接打开与退出，完善工具栏、网站图标和右键菜单。新增按需页内查找和下载进度合并，验证见 tests/windows_activity.py 和 tests/windows_downloads.py。
- implemented · P0 Windows 完整版扩展工具栏图标、独立弹窗和下载管理器。验证见 [后续开发记录](docs/analysis/windows-roadmap.md)。
- implemented · Win32 扩展管理窗口支持快捷键、来源及权限复核、下次启动状态和移除确认。tests/windows_extension_ui.py 驱动系统文件选择器与权限对话框，验证结果见 [Windows 回归](docs/analysis/windows-ui.md)。
- implemented · Windows 首页和地址栏独立输入，支持键盘与箭头提交、分标签草稿和原生 GDI 工具栏。见 [Windows 回归](docs/analysis/windows-ui.md)。
- implemented · Windows 完整版加载本地 Manifest V3 扩展，检查清单并提示权限，停用与移除在重启后生效。已验证内容脚本，具体 API 兼容性随 CEF 而异。
- implemented · Windows SDK 镜像打包、提取、损坏拒绝和 [Win32 回归](https://github.com/forever-zephyr/my_new_browser/actions/runs/52690231702) 已通过。
- implemented · Windows 镜像已公开推送、匿名下载、编译并启动。
- implemented · Android Full 独立内核、按摘要从 Docker Hub 重打包和[无 WebView 的脚本回归](https://github.com/forever-zephyr/my_new_browser/actions/runs/52782812394)。[验收边界](docs/analysis/android-full.md)。
- implemented · [Compact](https://github.com/forever-zephyr/my_new_browser/releases/tag/android-52757508097-1) 保留英语、简体及繁体中文界面，APK 缩小 16.7%，已通过 ARM64 容器内的设备回归。
- implemented · src/core 与 src/linux 支持共享配置、书签、文本阅读、交互跳转、导入导出、HTTPS WebDAV。tests/integration.py 通过真实 Apache 检查不同本地目录之间的同步与冲突。
- implemented · src/win32 的静态阅读版采用 Win32 控件、WinHTTP 和静态 CRT，测试检查依赖、标题版本号和真实页面加载。
- implemented · Win32 CEF 版本使用独立沙箱进程及原生 C++ 窗口，已验证两次脚本请求、书签、关闭单个标签和正常退出。
- implemented · Android 通过 JNI 复用共享配置和同步决策，系统 WebView 渲染，三个 ABI 的预览签名包已通过签名检查，模拟器确认 WebView、版本号、新标签及菜单。
- implemented · release.yml 归集原件、按尺寸生成 UPX 版本、上传许可证与 SHA256SUMS。

- implemented · src/win32/toolbar.inl 和 main.cpp 提供横向标签、常用快捷键和本地新标签，两种模式均通过 tests/windows.py 的真实窗口切换、首次导航、中键关闭和书签回归。对照数据见 BROWSER_ARCHITECTURE.md。
- implemented · Android 原生顶部工具栏、标签列表及本地新标签页，按需创建 WebView。tests/device.py 检查首次导航、标签数、设置与实际内核。模拟器截图随测试任务保留。
- implemented · 无已有配置时使用本地起始页。各端 BUILDINFO.json 记录来源和文件摘要，由 tests/bundles.py 核对。v0.2.0 发布任务已验证四个归档。

- implemented · [内核预检](docs/ENGINE_BUILD.md)核对 CEF 与 depot_tools 源码、Chromium 标签、GN 参数和 Windows 运行环境。仅使用标准 GitHub 托管机器。
- implemented · Windows x64 自编译 [Chromium + CEF SDK](https://github.com/forever-zephyr/my_new_browser/releases/tag/cef-52562253571-2) 已通过独立浏览器验收。22 个编译分组和独立链接任务使用标准公开 runner。普通应用发布只消费 ci/source-sdk.json 固定的 SDK。

- implemented · P1 历史记录、书签管理、恢复已关闭标签和会话。
- implemented · P2 深色模式、主题设置、后台标签休眠和内存优化。
- implemented · P3 Windows 文件级增量升级与可选自动更新。更新助手、联网和回滚见 [后续开发记录](docs/analysis/windows-roadmap.md)。

## Planned Features
- deferred · macOS 只预留 src/macos，后续评估 AppKit 与 WKWebView。
- deferred · 自动识别所有媒体播放和编辑状态、跨设备会话续接尚未实现。当前 WebDAV 只同步配置与书签。

## Technical Principles
只在 GitHub 构建。静态 ELF 检查动态段与解释器，Windows 静态编入运行时并审计 DLL，WebDAV 口令不入配置。

## Delivery Plan
发布前验证 Linux 静态产物、Windows 两种模式、Android 模拟器和压缩阈值。正式 APK 使用现有签名配置，缺少密钥时明确标注预览版。

## Change Log
- 2027-01-01 启动桌面配置迁移与扩展管理改进，基线为 v1.1.0。
- 2027-01-01 [v1.1.0](https://github.com/forever-zephyr/my_new_browser/releases/tag/v1.1.0) 正式发布，Windows 三种增量升级与两种 Chromium 公开包共 80 次启动通过。[验证记录](docs/analysis/desktop-parity.md)。
- 2027-01-01 [桌面候选回归](https://github.com/forever-zephyr/my_new_browser/actions/runs/53079886395) 通过，增加 v1.0.2 同机对照，分开测量十页全加载与手动休眠。
- 2027-01-01 [v1.0.2](https://github.com/forever-zephyr/my_new_browser/releases/tag/v1.0.2) 正式发布，八项发布任务和七项公开包复核通过。[评审](docs/analysis/chrome-ux-review.md)包含单域、跨站、延迟加载与进程复用四组实测。
- 2026-12-31 公开 ZIP 启动测试扩至四组，增加十个独立站点的资源对照。v0.7.0 五轮跨站实测见 [评审](docs/analysis/chrome-ux-review.md)。
- 2026-12-31 v0.7.0 已发布并验证，开始 v0.8 的 Windows 设置与隐私功能。
- 2026-12-31 [v0.6.0](https://github.com/forever-zephyr/my_new_browser/releases/tag/v0.6.0) 发布，增量升级通过。资源视图已取得有效读数，重点转向后台链接的首次加载。见 [五轮对照](docs/analysis/chrome-ux-review.md)。
- 2026-12-31 常用网站、地址联想、标签搜索、单层书签分组和 Android 后台单页释放已通过预发布验证。见 [记录](docs/analysis/desktop-parity.md)。
- 2026-12-31 [v0.5.0](https://github.com/forever-zephyr/my_new_browser/releases/tag/v0.5.0) 八项任务成功，核对 15 个摘要，见 [验证记录](docs/analysis/desktop-parity.md)。
- 2026-12-31 新增本地地址联想和 Ctrl+Shift+A 标签检索，等待两档 Windows 解压验证。
- 2026-12-31 开始 [轻量浏览器开发与验证](docs/analysis/desktop-parity.md)，沿用原生窗口和按需创建的网页后端。
- 2026-12-31 [公开差分复验](https://github.com/forever-zephyr/my_new_browser/actions/runs/52874449710) 两档 Windows 的临时旧版副本补充迁移助手后，升级、文件校验、保留用户数据和重新启动均通过。
- 2026-12-31 [v0.4.1](https://github.com/forever-zephyr/my_new_browser/releases/tag/v0.4.1) 发布，八项任务通过。首次升级使用完整 ZIP，后续可选自动更新。
- 2026-12-31 [Windows 两档回归](https://github.com/forever-zephyr/my_new_browser/actions/runs/52870283768) 通过，包含 MV3 弹窗、下载、历史、主题与后台标签释放。
- 2026-12-31 按 P0 至 P3 规划启动下一阶段 Windows 开发。
- 2026-12-31 [v0.3.1](https://github.com/forever-zephyr/my_new_browser/releases/tag/v0.3.1) 八项任务通过。发布附件已包含扩展管理窗口截图，12 项摘要一致。
- 2026-12-31 新增 Windows 扩展管理窗口，已通过本地清单变更、无效版本、重新审批和移除回归。两档均通过输入法组合消息、连续双击和实际 HTTP 导航检查。
- 2026-12-31 [v0.3.0](https://github.com/forever-zephyr/my_new_browser/releases/tag/v0.3.0) 八项发布任务全部通过，Windows 两档 ZIP 已上传，含[实际窗口截图](https://github.com/forever-zephyr/my_new_browser/releases/download/v0.3.0/windows-home.png)。
- 2026-12-31 新版 Windows 完整包通过连续启动、首页中文搜索、V8 页面、MV3 内容脚本与停用回归。阅读版通过首页、标签和真实联网检查。
- 2026-12-31 复测 Windows 首页点击与搜索，开始改版和扩展实现。
- 2026-12-30 新增固定 Chromium 150.0.7871.323 的 Windows CEF、Android Full 与 Compact 数据镜像。独立的 Android 预发布与 Lite 共存。
- 2026-12-30 完成 Chromium 和 CEF 源码构建，修正沙箱运行文件权限、子进程界面依赖和标签关闭，记录[验收依据](docs/analysis/engine.md)。
- 2026-12-29 单机内核构建达到 6 小时上限。新增 Ninja 依赖图探测和按层编译流程，验收状态见[构建记录](docs/analysis/engine.md)。
- 2026-12-29 分离源码 SDK 与应用构建，增加来源清单、SDK 往返测试和独立预发布步骤。
- 2026-12-29 重做桌面与移动端标签，记录 Windows 受控对照数据，固定 CI 直接依赖并收紧 Android 预览构建。
- 2026-12-29 初始实现 C++ 核心、CLI、Win32、Android 与远端测试流程。
- 2026-12-29 [v0.1.2](https://github.com/forever-zephyr/my_new_browser/releases/tag/v0.1.2) 已发布。[GitHub Actions](https://github.com/forever-zephyr/my_new_browser/actions/runs/52457156465) 的 7 个任务通过，源提交为 0acc27d。

## v0.1.2 验证记录

| 交付物 | 验证结果 |
|---|---|
| Linux 常规与 musl CLI | 两版均通过 HTTPS 页面、Apache WebDAV、配置往返、冲突、错误凭据和两个版本参数的回归。静态 ELF 无解释器及动态依赖 |
| Windows 静态阅读版 | EXE 只导入 7 个系统 DLL，验证原生窗口标题、实际 HTTP 页面、增删标签、书签和退出 |
| Windows CEF 完整版 | 运行时与程序一起打包，使用沙箱。验证窗口和标签，两个页面均执行脚本并发出预期请求 |
| Android 预览 APK | 三个 ABI、调试签名和版本核对通过。API 30 x86_64 模拟器验证系统 WebView、版本栏、第二个标签与 WebDAV 菜单 |
| 发布 | 5 个应用产物、许可归档、第三方说明与 SHA256SUMS。7 项内容摘要与 GitHub 返回值一致 |

当次独立可执行文件均小于 20 MiB。打包任务另用超过阈值的 ELF 验证 UPX 压缩、完整性和压缩后执行。CEF ZIP 超过阈值，但属于资源归档，不是独立可执行文件。

验证范围不包含真实 Android 手机、外部商业 WebDAV 提供商或 Win32 和 Android 界面的端到端 WebDAV 认证。当前 APK 是临时调试签名的预览包。

## 分平台便携包

- implemented · ci/bundle.py 分别生成 Windows 完整版与阅读版 ZIP、Linux 双版本 tar.gz 和 Android 通用 ZIP，保留原始可执行文件下载。每包附启动说明、配置样例与开源许可。tests/bundles.py 复核归档内容和原件摘要，平台任务从新解压目录运行或安装。
- implemented · Android 菜单通过 WebView.getCurrentWebViewPackage() 展示实际提供程序和版本。系统 WebView 由设备负责更新。

### v0.1.3 发布记录

2026-12-29 [Release](https://github.com/forever-zephyr/my_new_browser/releases/tag/v0.1.3) · [GitHub Actions](https://github.com/forever-zephyr/my_new_browser/actions/runs/52462416131) · 提交 ae32e6f。七个任务均通过。Windows 两个 ZIP 从新目录启动并完成标签和书签测试，CEF 版两次收到脚本请求。Linux 从 tar.gz 运行静态与常规 CLI，通过 HTTPS 和 WebDAV 回归。Android 模拟器安装从通用 ZIP 提取的预览 APK，内核弹窗显示的 com.google.android.webview 83.0.4103.106 与该模拟器系统报告一致。该版本号仅代表测试环境，其他设备取决于本机 WebView。

### v0.2.0 发布记录

2026-12-29 [Release](https://github.com/forever-zephyr/my_new_browser/releases/tag/v0.2.0) · [GitHub Actions](https://github.com/forever-zephyr/my_new_browser/actions/runs/52466317077) · 提交 0264d34。7 个任务均通过，GitHub 上 10 个附件的摘要与 SHA256SUMS 一致。归档检查覆盖 BUILDINFO.json 的来源提交、运行编号和内部文件摘要。Windows 两种模式均通过无配置启动、关闭、已有配置导航、横向切换、中键关闭和书签回归。Android 模拟器检查本地页、WebView 导航与菜单。预览 APK 使用临时证书签名，禁止应用调试，仅声明 INTERNET。

正式版新建 8 个空标签，CEF 从 6 个进程保持在 6 个，私有提交内存增加约 0.29 MiB。阅读版保持在 1 个进程，增加约 0.01 MiB。两者新增首页请求均为 0。单次运行存在波动，对照方法与限制见 [架构文档](BROWSER_ARCHITECTURE.md)。本次验证未包含独立安全审计、源码到二进制的可复现性或 Android 真机。

### v0.2.1 发布记录

2026-12-30 [Release](https://github.com/forever-zephyr/my_new_browser/releases/tag/v0.2.1) · [GitHub Actions](https://github.com/forever-zephyr/my_new_browser/actions/runs/52687044225) · 提交 a1272a7。7 个任务均通过。Windows 完整版使用本项目编译的 Chromium 150.0.7871.323 和 CEF 150.0.26，独立打包后验证 V8、标签关闭、书签和 AppContainer 文件权限。4 个平台包的大小和 SHA-256 见[内核与发布记录](docs/analysis/engine.md)。Android 预览 APK 的签名、非调试标志、三个 ABI、INTERNET 单权限、模拟器启动和 WebView 交互均通过检查。模拟器的 com.google.android.webview 83.0.4103.106 仅代表测试机。
