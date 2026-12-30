# Android Full 和固定内核分发

## 2026-12-30 05:48 UTC · 设计和输入

项目根目录，基线 66140c8，工作树初始干净。仅编辑和阅读源码，编译与验证由公开仓库标准 GitHub Actions 执行。现有 Android Lite 在 MainActivity 中使用 android.webkit.WebView，APK 不含 Chromium。Windows 已用 ci/source-sdk.json 和 ci/cef.py 从 Release 取得经过验证的 SDK，SHA-256 为 e3e195a3becd797c22c78ce742641976648d8240857f99e4500b66f70a220a62。

Tavily 当日返回 HTTP 432，改读固定提交的 [构建说明](https://chromium.googlesource.com/chromium/src/+/f9bafaff6cd140ac12949071a417ed464f9808c5/docs/android_build_instructions.md)、[独立目标](https://github.com/chromium/chromium/blob/f9bafaff6cd140ac12949071a417ed464f9808c5/chrome/android/BUILD.gn) 和 [包名与拆包规则](https://github.com/chromium/chromium/blob/f9bafaff6cd140ac12949071a417ed464f9808c5/chrome/android/chrome_public_apk_tmpl.gni)。选择 chrome_public_apk，排除 testonly Content Shell。独立包使用 Chromium 自带界面，Lite 的 JNI、WebDAV 和配置 UI 不会自动移植。ci/engine.json 固定 Chromium 和 depot_tools，ci/android-engine.json 固定 ARM64、Ninja 1.13.2 Linux 压缩包摘要和 GN 参数。探测计划为在 ubuntu-24.04 运行 python3 -u ci/android_engine.py，对两档配置运行 gn gen --fail-on-unused-args 和 ninja -t graph，记录磁盘、编译规则和依赖层。

用户选择 Docker Hub。gh secret list 和 gh variable list 查询名称均为空。尚未推送镜像。计划用公开仓库的版本标签和不可变摘要分开管理两个平台，保留 Release 作为现有 Windows 通道。

## 2026-12-30 05:57 UTC · Windows 镜像往返

在根目录触发 gh workflow run engine-image.yml --ref main -f platform=windows-x64 -f publish=false。[68fc5f1 的真实镜像验证](https://github.com/forever-zephyr/my_new_browser/actions/runs/52690231702) 耗时 4 分 9 秒，两个执行任务均成功，匿名下载按开关跳过。ubuntu-24.04 从 cef-52562253571-2 取回 240016848 字节，镜像解出文件与 Git 记录一致。tests/engine_image.py 验证拒绝损坏数据和可变标签。windows-2022 通过 MB_IMAGE_DIR 使用这个归档，内核摘要与前文一致，核心测试 1/1 通过，05:57:25 和 05:57:39 两次 /v8-ready，标签、书签、AppContainer 文件隔离均通过。本次没有公开上传，没有测量 Docker Hub 速度。旧流程也复用 SDK，不能把整个首次源码构建耗时算作切换仓库带来的提速。

## 2026-12-30 06:03 UTC · Linux 主机实测与初始化修正

[8515494](https://github.com/forever-zephyr/my_new_browser/actions/runs/52689859418/job/163063788278) 同步成功，ubuntu-24.04 整理后可用 112 GiB，同步后剩 74 GiB。gn 包装器报 python3_bin_reldir.txt not found，退出 1。改为显式运行固定工具的 [ensure_bootstrap](https://chromium.googlesource.com/chromium/tools/depot_tools/+/f4fadaf6a5ba1bced9d3d9021060667b563bf583/ensure_bootstrap) 并调用由 DEPS 安装的 GN。另一个 [Windows 预览标签](https://github.com/forever-zephyr/my_new_browser/actions/runs/52690910786) 未设置镜像变量，原始 Release 路径回归通过。

## 2026-12-30 06:05 UTC · 模拟器预检

[API 30 预检](https://github.com/forever-zephyr/my_new_browser/actions/runs/52691275783/job/163068424339) 的 x86_64 Google APIs 系统报告支持 arm64-v8a 转译。dumpsys webviewupdate 列出候选提供程序，包含未安装的 com.android.webview，导致 pm disable-user 返回 255。改为从已启用包列表选择，再核对实际提供程序为空。只修改一次性模拟器。

## 2026-12-30 06:07 UTC · 无 WebView 状态

[模拟器重试](https://github.com/forever-zephyr/my_new_browser/actions/runs/52691726850/job/163069852430) 通过，两个实际包 com.android.chrome 和 com.google.android.webview 停用后，服务明确报告 Current WebView package is null。这只验证测试前提，未安装 Full。按固定源码的[打印开关](https://github.com/chromium/chromium/blob/f9bafaff6cd140ac12949071a417ed464f9808c5/printing/buildflags/buildflags.gni)和 [WebXR 开关](https://github.com/chromium/chromium/blob/f9bafaff6cd140ac12949071a417ed464f9808c5/device/vr/buildflags/buildflags.gni) 修正 compact 配置，移除未声明的 enable_basic_printing。

## 2026-12-30 06:18 UTC · 依赖图与公开镜像

[Full 依赖图及实际编译](https://github.com/forever-zephyr/my_new_browser/actions/runs/52691551944/job/163069289471) 核验 44908 个编译对象和命令，九层分别为 7401、3206、165、78、180、9、6526、27339、4。完成 zlib 实际编译、错误拒绝与还原。compact 退出 1，chrome/test 依赖 device/vr/orientation，要求 enable_vr。收窄为关闭打印、ARCore 和 OpenXR，保留 Cardboard。按 3、1、3、12、1 分组执行，20 个编译任务后单独链接。

[Docker Hub 发布](https://github.com/forever-zephyr/my_new_browser/actions/runs/52692716470) 3 个任务成功，4 分 30 秒。新机器于 06:13:09 匿名拉取，06:13:20 核验 SDK 成功，Windows 独立编译及启动通过。设置 WINDOWS_ENGINE_IMAGE 变量为下文公开清单摘要。未公开任何认证配置。
公开镜像引用 `foreverzephyr/my-new-browser-engine@sha256:344cf3a5fe8ba09bcc969289f1229a8bea9a17e0378b5658281cf9070dec11bc`。

## 2026-12-30 07:43 UTC · 正式运行记录

- [Windows 常规通道](https://github.com/forever-zephyr/my_new_browser/actions/runs/52693696564) 使用 Docker Hub 摘要。第一次独立标签验收在首次导航 35 秒后仍没有请求，进程未退出，调试日志未出现错误，原因未确定。同一标签仅重跑失败任务，06:39:24、06:39:39 两次收到 /v8-ready，随后确认书签、标签和权限隔离。未改动测试阈值。
- [两档依赖图](https://github.com/forever-zephyr/my_new_browser/actions/runs/52693733510/job/163076439479) 通过。full 的 args.gn SHA-256 为 826ab646ea8e92e250c64b45ee5fdeae111c1bf895a949f86e141efcbe63e54e，compact 为 77e499063739ea43973191360b3b6ceae67d213c51ed47809a535e8ab86a48fd。compact 44647 个对象，比 full 少 261。此前 [同时关闭 Cardboard 等运行时的实验](https://github.com/forever-zephyr/my_new_browser/actions/runs/52692350703/job/163071877756) 也通过图检查，44529 个对象，未链接或验证运行。不从对象数推算体积。
- 3bf0818，gh workflow run android-full.yml --ref main -f mode=build -f profile=full 于 06:19 启动 [Full](https://github.com/forever-zephyr/my_new_browser/actions/runs/52693721039)，06:41 用 profile=compact 启动 [Compact](https://github.com/forever-zephyr/my_new_browser/actions/runs/52696694288)。07:14 [Full 第二阶段](https://github.com/forever-zephyr/my_new_browser/actions/runs/52693721039/job/163086150582) 核验三份各 2467 个对象，再导出 3638 个。07:43 前七组均通过，进入最大层。

## 2026-12-30 08:36 UTC · Compact 编译中断与修正

[原 compact 的 d5](https://github.com/forever-zephyr/my_new_browser/actions/runs/52696694288/job/163121146029) 在 chrome/browser/about_flags.cc:11139 引用 printing::features::kAlignPdfDefaultPrintSettingsWithHTML 失败，退出 1。已停止该次剩余编译。依赖图验证不足以证明可完整构建。恢复打印，保留关闭 ARCore、OpenXR。按固定源码 [Android 资源规则](https://github.com/chromium/chromium/blob/f9bafaff6cd140ac12949071a417ed464f9808c5/chrome/android/BUILD.gn#L1914) 和 chrome_public_apk_tmpl.gni 同时限制界面语言列表、PAK 与 Android 资源，要求归档中的实际语言文件匹配。

## 2026-12-30 10:27 UTC · JNI 约束

[3060d30 裁剪实验](https://github.com/forever-zephyr/my_new_browser/actions/runs/52713336716/job/163183799047) 在 JNI 生成时失败，原生侧依赖 CardboardUtils、XrActivityListener、XrSessionCoordinator，但 Java 侧未编入。停止本次剩余任务，恢复上游 XR 配置并保留 JNI 校验。改用 Full 的同版原生对象做独立语言资源裁剪，临时来源见 ci/android-objects.json，重链须匹配 GN、源码、编译器、命令和每个对象摘要。

## 2026-12-30 11:46 UTC · Android 分析调度

[重链](https://github.com/forever-zephyr/my_new_browser/actions/runs/52734353788/job/163211574876) 核验并复用 Full 的全部分组，执行到 SOLINK ./libchrome.so，Java 检查失败。check_for_missing_direct_deps.py 要求 AUTONINJA_BUILD_ID，直接运行 Ninja 不支持默认的 build_server。[上游选项说明](https://github.com/chromium/chromium/blob/f9bafaff6cd140ac12949071a417ed464f9808c5/build/config/android/config.gni#L80) 明确提供 on 模式。改为在任务内同步执行静态检查。仅在匹配旧对象配置时排除此 Java 调度行，实际每条 C/C++ 命令仍须完全一致。

## 2026-12-30 13:13 UTC · 安装包调试标志

[3f7cd59 Compact 链接](https://github.com/forever-zephyr/my_new_browser/actions/runs/52743443000/job/163242167377) 成功，libchrome.so 为 352128904 字节，三种语言核验通过。签名后 aapt 报告了 org.mybrowser.full 和 150.0.7871.323，但 [非调试验收](https://github.com/forever-zephyr/my_new_browser/actions/runs/52743443000/job/163287106825) 退出 1，没有发布。上游 [config.gni](https://github.com/chromium/chromium/blob/f9bafaff6cd140ac12949071a417ed464f9808c5/build/config/android/config.gni#L273) 将 debuggable_apks 默认设为 !is_official_build，独立于 is_java_debug。显式关闭该开关，将这项清单设置排除在原始对象 GN 摘要比较之外，保留实际编译命令比较和签名后 aapt 检查。

## 2026-12-30 14:47 UTC · Compact 设备回归

[52757508097 构建](https://github.com/forever-zephyr/my_new_browser/actions/runs/52757508097) 已通过重链、签名、APK 非调试和三语言检查。内核锁见 ci/android-compact.json。模拟器确认没有 WebView，adb install 返回 Success，但 am start -W 等待 60 秒超时，未收到页面请求。保留原始内核摘要重测，使用异步启动、前台 Activity 检查和 JavaScript 回调作为判定依据。

## 2026-12-30 14:56 UTC · 模拟器差异

[同一归档重测](https://github.com/forever-zephyr/my_new_browser/actions/runs/52773766207/job/163345255584) 发现 API 30 的 x86_64 libndk_translation.so 在解码 SIMD 指令时触发 SIGILL。进程在显示首屏前退出，未收到页面请求。改用较新 API 的 Google APIs 系统镜像，保持 ARM64 APK 和无 WebView 条件不变。此处无法据模拟器结果推断真机兼容性。

## 2026-12-30 14:58 UTC · 两个 ARM64 归档

[Full 链接](https://github.com/forever-zephyr/my_new_browser/actions/runs/52757492077/job/163289538674)和[首个签名](https://github.com/forever-zephyr/my_new_browser/actions/runs/52757492077/job/163347976604)成功，APK 489167285 字节，ZIP 198941516 字节。相同源码的 [Compact 首个签名](https://github.com/forever-zephyr/my_new_browser/actions/runs/52757508097/job/163339970554) APK 407465917 字节，ZIP 174658788 字节。APK 约少 16.7%，ZIP 约少 12.2%，不同临时签名会引入微小差异。两份 lib/arm64-v8a/libchrome.so 同为 352128904 字节，SHA-256 均为 5860bee9f498a22c92e18189e8fc3267e380db7c90568d8f441dc0880b4d1079。差异主要来自语言资源，没有证据表明网页执行更快或占用更低。

## 2026-12-30 15:01 UTC · 提供程序回退

[API 35](https://github.com/forever-zephyr/my_new_browser/actions/runs/52775087412/job/163349935118) 报告停用成功，随后 WebView 服务又报告 com.google.android.webview 已启用，设备前置检查退出，未把该次列为通过。改用 API 34 确认提供程序状态和 ARM64 转译。

## 2026-12-30 15:09 UTC · ARM64 系统测试

[API 34](https://github.com/forever-zephyr/my_new_browser/actions/runs/52775962524/job/163352808590) 停用 WebView 成功，但 x86_64 运行 ARM64 so 时启动崩溃，未确认原因。测试计划改用整个 arm64-v8a Android 系统镜像，避免在同一进程混合两套架构。探测标准 macos-15 和 ubuntu-24.04 托管主机。

## 2026-12-30 15:13 UTC · Docker Hub 跨机器验证

最初的 ARM64 模拟器探测在复用工作流权限检查时未能启动。补齐短期 Actions 归档读取权限后重新运行。随后将手动重打包的默认输入切换为 Docker Hub，移除该通道的跨任务读取权限。源码链接时仍可读取指定的对象任务。

[Full](https://github.com/forever-zephyr/my_new_browser/actions/runs/52777821181/job/163359151424) 与 [Compact](https://github.com/forever-zephyr/my_new_browser/actions/runs/52777792623/job/163359003712) 均已公开上传，新 Ubuntu 主机匿名拉取并独立校验。Full 的归档 193790196 字节，从拉取至验证约 9 秒，Compact 的归档 171255957 字节，约 8 秒。完整引用见 ci/engine-images.json。Windows、Full 和 Compact 均按不可变摘要拉取。时间来自一次托管机实验，不能保证其他网络环境有相同速度。

## 2026-12-30 15:29 UTC · 原生 ARM64 备选

GitHub 的 macos-15 任务在多次排队后报告无法获得 runner。改在 ubuntu-24.04-arm 的独立无签名密钥任务尝试 [ReDroid](https://github.com/remote-android/redroid-doc) 的 Android 13 环境。通过 Docker Hub v2 的 redroid/redroid/tags/13.0.0-latest 查询 ARM64 摘要 2b9921f302a2bf37c2b379e84f36ce8a200e0ccda8045c75d7e6e9bf5d282906。此任务使用上游要求的容器特权，仅开放回环 ADB，检查主机类型和 CPU 架构，不挂载工作目录。

## 2026-12-30 15:37 UTC · 共享内存

Ubuntu x86_64 的官方 emulator 明确拒绝启动 arm64-v8a 整机镜像。标准 ARM64 主机成功运行 ReDroid 13，关闭系统 WebView 并安装应用。[首测](https://github.com/forever-zephyr/my_new_browser/actions/runs/52781132524/job/163370511599) 报 SharedMemoryRegionGetProtectionFlags failed 和字体表映射失败。该容器只有 memfd，没有传统 Android 的 ashmem。固定版本的 [ashmem.cc](https://github.com/chromium/chromium/blob/f9bafaff6cd140ac12949071a417ed464f9808c5/base/android/linker/ashmem.cc#L221) 对 vendor API 202604 采用带大小封印的 memfd。下一次仅在一次性容器中声明该模拟的 vendor API，保留 Chromium 的封印检查和沙箱。该组合不代表原厂 Android 13 或 Android 17 真机。

## 2026-12-30 15:52 UTC · Full 已验收

[Full 的 Docker 重打包和设备测试](https://github.com/forever-zephyr/my_new_browser/actions/runs/52782812394/job/163376290897) 在原生 ARM64 Android 13 容器模拟 vendor API 202604，WebView 服务为 null，安装成功，欢迎页确认后先后收到 / 和 /v8-ready，15:41 UTC [发布](https://github.com/forever-zephyr/my_new_browser/releases/tag/android-52757492077-1)，整个任务耗时 3 分钟。APK 489167285 字节，ZIP 198941784 字节。Compact 在同批和一次重试中均未连上独立机器的 ADB，没有运行到 APK。将 probe 与正式验证统一为 ARM64 主机，只允许对未启动的测试系统重试一次。

## 2026-12-30 16:01 UTC · 两档交付复核

[97ac6b4 设备预检](https://github.com/forever-zephyr/my_new_browser/actions/runs/52785451995) 和 [Compact 设备回归](https://github.com/forever-zephyr/my_new_browser/actions/runs/52785436035/job/163385126027) 通过。后者从 Docker Hub 取件，签名后由原生 ARM64 容器确认当前 WebView 为 null，处理上游 Welcome to Chrome 欢迎页，15:55:32 收到首页与 /v8-ready，两个请求均为 HTTP 200。[Compact 预发布](https://github.com/forever-zephyr/my_new_browser/releases/tag/android-52757508097-1) APK 407465917 字节，ZIP 174659044 字节。与 Full 使用同一应用 ID、不同的临时预览证书，不能当作同签名升级。

用 gh release view 对两个预发布读取 assets 的 size 和 digest，再用 gh release download 对各自 SHA256SUMS 只读核对。两个版本共八个非校验表附件的摘要全部一致。稳定版仍是 v0.2.1。以上验证没有覆盖实体手机、所有厂商内存接口、浏览速度、安全审计或独立二进制复现。Full 和 Compact 保留上游浏览器界面，均未移植 Lite 的共享业务与 WebDAV。
