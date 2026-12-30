# Android Full 和固定内核分发

## 2026-12-30 05:48 UTC · 设计和输入

项目根目录，基线 66140c8，工作树初始干净。仅编辑和阅读源码，编译与验证由公开仓库标准 GitHub Actions 执行。现有 Android Lite 在 MainActivity 中使用 android.webkit.WebView，APK 不含 Chromium。Windows 已用 ci/source-sdk.json 和 ci/cef.py 从 Release 取得经过验证的 SDK，SHA-256 为 e3e195a3becd797c22c78ce742641976648d8240857f99e4500b66f70a220a62。

Tavily 当日返回 HTTP 432，改读固定提交的 [构建说明](https://chromium.googlesource.com/chromium/src/+/f9bafaff6cd140ac12949071a417ed464f9808c5/docs/android_build_instructions.md)、[独立目标](https://github.com/chromium/chromium/blob/f9bafaff6cd140ac12949071a417ed464f9808c5/chrome/android/BUILD.gn) 和 [包名与拆包规则](https://github.com/chromium/chromium/blob/f9bafaff6cd140ac12949071a417ed464f9808c5/chrome/android/chrome_public_apk_tmpl.gni)。选择 chrome_public_apk，排除 testonly Content Shell。独立包使用 Chromium 自带界面，Lite 的 JNI、WebDAV 和配置 UI 不会自动移植。ci/engine.json 固定 Chromium 和 depot_tools，ci/android-engine.json 固定 ARM64、Ninja 1.13.2 Linux 压缩包摘要和 GN 参数。探测计划为在 ubuntu-24.04 运行 python3 -u ci/android_engine.py，对两档配置运行 gn gen --fail-on-unused-args 和 ninja -t graph，记录磁盘、编译规则和依赖层。

用户选择 Docker Hub。gh secret list 和 gh variable list 查询名称均为空。尚未推送镜像。计划用公开仓库的版本标签和不可变摘要分开管理两个平台，保留 Release 作为现有 Windows 通道。
