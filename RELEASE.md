## My New Browser

- Windows 完整网页使用 CEF ZIP。解压后运行 mybrowser.exe。
- Windows 静态 EXE 和 Linux 两种 CLI 适合文本阅读，不执行网页脚本。纯静态 Linux 版本名含 musl-static。
- Android 使用系统 WebView。若文件名含 preview，本轮为临时调试签名，下次安装前请先导出配置。
- 三端共用 JSON 配置、书签与 WebDAV 冲突决策。使用私有 HTTPS WebDAV 文件路径，首次接入已有配置请选拉取。
- SHA256SUMS 覆盖发布文件。发布清单附第三方代码来源和许可证。
