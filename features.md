# Features

## Purpose
让多端共享浏览配置，同时区分无外部运行库的阅读版和完整网页引擎版。

## Status Rules
in progress 表示在开发或等待 CI 验证，implemented 表示已有实现和验证记录，deferred 表示按要求预留。

## Current Capabilities
- in progress · src/core 与 src/linux 提供配置、收藏、阅读、链接导航和 HTTPS WebDAV。tests/ 在真实 Apache 上核对 ETag 冲突和双端同步。

## Planned Features
- in progress · Win32 阅读版与 CEF 版、Android WebView 接口和 Release 验证。
- deferred · macOS 预留，后续评估 AppKit + WKWebView。

## Technical Principles
只在 GitHub 构建。静态 ELF 检查动态段与解释器，Windows 静态编入运行时并审计 DLL，WebDAV 口令不入配置。

## Delivery Plan
优先验证 Linux 静态产物及同步，再验证两个 GUI 和统一发版。

## Change Log
- 2026-12-29 初始实现共享配置、CLI 和远端测试流程。
