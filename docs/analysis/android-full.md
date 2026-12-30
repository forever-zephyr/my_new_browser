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
