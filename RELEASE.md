## 本版变化

Windows 的两个版本都更新了原生工具栏和新标签页。搜索框可直接输入，按回车或点击箭头提交，切换空标签时保留各自的草稿。

Windows 完整版可从拼图菜单加载已解压的本地 Manifest V3 扩展。选择 manifest.json，核对权限并确认，完全退出后重启。随包的 examples/reading 示例默认关闭，只对 https://example.org/ 设置阅读样式。只使用可信扩展。尚未接入商店和扩展弹窗。

Windows 完整版继续使用本项目在 GitHub Actions 从源码编译的 Chromium 150.0.7871.323、Blink、V8 和 CEF 150.0.26。下载浏览器 ZIP 即可，无需单独安装 SDK。运行库来源和摘要见包内 ENGINE.json。开发者可查阅[源码 SDK](https://github.com/forever-zephyr/my_new_browser/releases/tag/cef-52562253571-2)和[构建记录](https://github.com/forever-zephyr/my_new_browser/blob/main/docs/analysis/engine.md)。

原生 Win32 工具栏和本地新标签页保留，网页子窗口交由 CEF Chrome 运行模式管理。请解压到自己可写的 NTFS 目录。程序为 Chromium 沙箱设置指定运行文件的读取或执行权限，不向配置目录授予该权限。

## 选择一个压缩包

| 平台包 | 用法 |
|---|---|
| mybrowser-windows-cef-x64.zip | **Windows 完整版**。完整解压后双击 mybrowser.exe，自带 Chromium 与 V8，保留全部子目录和 DLL |
| mybrowser-windows-static-x64.zip | Windows 轻量文本阅读，解压后双击 mybrowser.exe，不执行网页脚本 |
| mybrowser-linux-x64.tar.gz | 使用 tar -xzf 解压，在包目录中运行 ./mybrowser -i https://example.org/ 。默认入口为纯静态 CLI，另含常规版 mybrowser-glibc |
| mybrowser-android-webview-universal.zip | Android 8+ 解压后点按 APK 安装。也可直接下载单独的 APK |

Android 调用设备的系统 WebView，不内置独立 Chromium。打开菜单 → 浏览器内核，可查看实际提供程序和版本。文件名含 preview 时使用临时调试证书签名，应用调试已关闭，请在升级前先导出配置。

每个包都包含 START-HERE.txt、示例配置和许可证。SHA256SUMS 覆盖发布附件。桌面升级请保留 data/。

BUILDINFO.json 提供构建提交和包内文件摘要。自研源码公开可读，尚未指定开源许可证。验证范围见 THIRD_PARTY.md。
