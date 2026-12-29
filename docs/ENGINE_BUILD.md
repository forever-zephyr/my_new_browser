# Windows x64 内核构建

[内核工作流](https://github.com/forever-zephyr/my_new_browser/actions/workflows/engine.yml) 与[应用发布工作流](https://github.com/forever-zephyr/my_new_browser/actions/workflows/release.yml) 分开运行。内核工作流只使用公开仓库中的标准 GitHub 托管机器，不需要配置自托管机器、额外云账户、Android 签名密钥或付费的大型 runner。

## 范围

Windows 完整版的目标是生成 CEF minimal SDK 和使用该 SDK 构建的可解压浏览器。Chromium 源码包含 Blink 和 V8。CEF 按上游脚本集成补丁并构建 libcef.dll、沙箱启动器和运行资源。Android 仍使用设备提供的 WebView，Linux 及 Windows 文本阅读版无 Chromium 依赖。

应用代码、构建脚本和配置可公开查阅。自研部分目前未指定开源许可证。Chromium 与 CEF 使用上游公开源码及各自的第三方许可证。构建环境仍依赖 Windows、Visual Studio 头文件和 Windows SDK，也会获取上游工具及依赖包。不能将整套工具链视为从源码构建或完全开源。

## 版本和来源

版本以 [ci/engine.json](../ci/engine.json) 为准。变更 CEF 时应同时核对其兼容性文件、Chromium 标签和 depot_tools 提交。当前输入如下。

| 输入 | 固定版本 |
|---|---|
| [CEF 兼容性文件](https://github.com/chromiumembedded/cef/blob/34573699afcaa0ef039de4fcd52ae1eff62fdd75/CHROMIUM_BUILD_COMPATIBILITY.txt) | 150.0.26 · 34573699afcaa0ef039de4fcd52ae1eff62fdd75 |
| [Chromium](https://chromium.googlesource.com/chromium/src/+/f9bafaff6cd140ac12949071a417ed464f9808c5) | 150.0.7871.323 · f9bafaff6cd140ac12949071a417ed464f9808c5 |
| [depot_tools](https://chromium.googlesource.com/chromium/tools/depot_tools/+/f4fadaf6a5ba1bced9d3d9021060667b563bf583) | f4fadaf6a5ba1bced9d3d9021060667b563bf583 |

使用 CEF 自带的 automate-git.py 和 GN 配置，仅生成 Release_GN_x64。去掉调试构建和符号，使用非组件构建，关闭需要额外配置文件的 PGO 阶段。未关闭沙箱、V8 或 GPU。以上设置偏向控制构建成本，未测定相对上游发行包的网页性能。

## 触发与验收

仓库所有者在 Actions 中选择 **Chromium and CEF source SDK**，分支选 main。模式由手动输入选择，不接收外部 PR 触发。

1. `inspect` 拉取固定的 CEF 和工具提交，查询 Chromium 标签，核对兼容性文件，用 CEF 的参数生成器检查 Release_GN_x64 并引导 Python 工具。它只做预检，不编译 Chromium。
2. `hosted` 执行相同预检并检查实际 NTFS 可用空间。满足 100 GB 时才同步 Chromium 源码和依赖。同步后再次核对提交，编译和导出 SDK。任一步失败都停止，不会转用预编译包。
3. 独立的 Windows 任务校验同次运行的 SDK、提交、版本头、摘要、沙箱文件及资源，构建原生应用并从 ZIP 启动。用本地页面测试 V8 请求、新标签、切换、关闭和退出。只有发布任务具有 contents: write。
4. 成功时创建独立的 `cef-运行编号-尝试次数` 预发布，附件包括 `cef-windows-x64.zip`、`mybrowser-windows-cef-x64.zip`、`source-sdk.json` 和 `SHA256SUMS`。SDK 留给开发者，最终用户选择浏览器 ZIP。预发布不会替换稳定版。

在 [Windows 构建要求](https://chromium.googlesource.com/chromium/src/+/150.0.7871.323/docs/windows_build_instructions.md) 中，100 GB 为最低可用空间。实际机器会变化。[首次预检](https://github.com/forever-zephyr/my_new_browser/actions/runs/52486170758) 的 D 盘在工具引导后剩余 157.2 GB，处理器 4 核、内存 16 GiB。此读数不保证完整链接阶段的空间足够。GitHub [标准托管任务限时 6 小时](https://docs.github.com/en/actions/reference/limits)，[标准公开仓库计费规则](https://docs.github.com/en/billing/concepts/product-billing/github-actions)不适用于大型付费机器。

## 应用如何复用 SDK

应用每次发布不需要重新编译 Chromium。对已验收的内核预发布，先核对 Actions 任务、输入提交、SDK 摘要及实测结果，再将同一发行页的 `source-sdk.json` 原样纳入 `ci/source-sdk.json`。该文件固定项目仓库、内核工作流提交、运行编号、源码输入和 SDK SHA-256。更换内核需要一次明确的版本变更。不要手工将上游文件改名为自编译包。

- 内核工作流强制使用本次构建产物。普通应用构建存在上述固定文件时仅使用对应的内核预发布，下载或校验失败即停止。
- 未指定项目 SDK 时，普通应用构建沿用固定 SHA-256 的上游 CEF SDK。v0.2.0 使用此方式。新构建的完整包附带 ENGINE.json，`origin` 为 `source-build` 或 `upstream-prebuilt`。
- [SDK 测试](../tests/engine.py)在临时目录检查打包往返和拒绝不匹配输入。用已有 SDK 测试运输环节不代表 Chromium 源码编译成功。
