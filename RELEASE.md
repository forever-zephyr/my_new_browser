## 本版变化

Windows 完整版支持本地 Manifest V3 工具栏图标与 default_popup 页面。按 **Ctrl+Shift+E** 加载可信目录中的 manifest.json，重启后生效。随包 examples/reading 演示 example.org 阅读样式和弹窗。商店安装、action.onClicked 及 activeTab 授权尚未接入。按 **Ctrl+J** 可以暂停、继续、取消下载或打开所在目录。

两档 Windows 都支持 **Ctrl+H** 查看历史、**Ctrl+Shift+O** 管理书签和 **Ctrl+Shift+T** 重开关闭的网页。可在历史窗口启用会话恢复。菜单新增浅色与深色主题和手动休眠后台标签。休眠会丢失部分页面状态，请先保存表单。

首次升级请下载下表中的完整 ZIP。名称带 -from- 的增量 ZIP 只包含变化文件，供更新器使用，无法独立启动。完整 Windows ZIP 含 mb-update.exe，可手动检查更新或选择开启自动更新。更新从 GitHub 正式发布下载，核对 SHA-256，退出后替换文件。自动更新默认关闭。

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
