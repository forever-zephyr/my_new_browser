# Features

## Purpose
以 C++20 共享浏览配置和决策逻辑，区分无外部运行库的文本阅读与完整网页模式。

## Status Rules
implemented 已实现且有对应验证，in progress 正在实现或等待验证，deferred 按需求预留。

## Current Capabilities
- implemented · src/core 与 src/linux 支持共享配置、书签、文本阅读、交互跳转、导入导出、HTTPS WebDAV。tests/integration.py 通过真实 Apache 检查不同本地目录之间的同步与冲突。
- implemented · src/win32 的静态阅读版采用 Win32 控件、WinHTTP 和静态 CRT，测试检查依赖、标题版本号和真实页面加载。
- in progress · Win32 CEF 版本使用独立沙箱进程及原生 C++ 窗口，验证页面脚本、部署资源和退出行为。
- implemented · Android 通过 JNI 复用共享配置和同步决策，系统 WebView 渲染，三个 ABI 的预览签名包已通过签名检查，模拟器确认 WebView、版本号、新标签及菜单。
- implemented · release.yml 归集原件、按尺寸生成 UPX 版本、上传许可证与 SHA256SUMS。

## Planned Features
- deferred · macOS 只预留 src/macos，后续评估 AppKit 与 WKWebView。
- deferred · 自动标签释放和跨设备会话续接留待能保护编辑状态后再评估。当前 WebDAV 只同步配置与书签。

## Technical Principles
只在 GitHub 构建。静态 ELF 检查动态段与解释器，Windows 静态编入运行时并审计 DLL，WebDAV 口令不入配置。

## Delivery Plan
发布前验证 Linux 静态产物、Windows 两种模式、Android 模拟器和压缩阈值。正式 APK 使用现有签名配置，缺少密钥时明确标注预览版。

## Change Log
- 2026-12-29 初始实现 C++ 核心、CLI、Win32、Android 与远端测试流程。
