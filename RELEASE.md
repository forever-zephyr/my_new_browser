## 本版变化

Windows 增加横向标签栏、地址栏快捷键和中键关闭。Android 将地址栏、标签和菜单合到顶部。无配置时先显示本地起始页，已有配置仍按首页启动。新标签等首次导航才创建网页实例，保留已加载页面及其编辑状态。

[Windows 对照测试](https://github.com/forever-zephyr/my_new_browser/blob/main/BROWSER_ARCHITECTURE.md)中，新建 8 个空标签额外发出的首页请求从 8 次降到 0 次。收益取决于实际导航行为。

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
