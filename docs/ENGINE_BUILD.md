# Windows x64 内核构建

[内核工作流](https://github.com/forever-zephyr/my_new_browser/actions/workflows/engine.yml) 与[应用发布工作流](https://github.com/forever-zephyr/my_new_browser/actions/workflows/release.yml) 分开运行。内核工作流只使用公开仓库中的标准 GitHub 托管机器，不需要配置自托管机器、额外云账户、Android 签名密钥或付费的大型 runner。

## 范围

[首份源码 SDK](https://github.com/forever-zephyr/my_new_browser/releases/tag/cef-52562253571-2) 已通过 Windows 浏览器验收。首次分层运行从启动到 SDK 上传约 11 小时 44 分钟，包含一次网络失败重跑。首次浏览器验收未通过，修复宿主后复用同一 SDK [再次验证并发布](https://github.com/forever-zephyr/my_new_browser/actions/runs/52685488002)。详细时间及失败实验见[实测记录](analysis/engine.md)。

Windows 完整版包含 CEF minimal SDK 所需的运行库。Chromium 源码包含 Blink 和 V8。CEF 按上游脚本集成补丁并构建 libcef.dll、沙箱启动器和运行资源。Android Lite 使用设备提供的 WebView，独立 Full 另见 [镜像与重建说明](ENGINE_IMAGES.md)，Linux 及 Windows 文本阅读版无 Chromium 依赖。

应用代码、构建脚本和配置可公开查阅。自研部分目前未指定开源许可证。Chromium 与 CEF 使用上游公开源码及各自的第三方许可证。构建环境仍依赖 Windows、Visual Studio 头文件和 Windows SDK，也会获取上游工具及依赖包。不能将整套工具链视为从源码构建或完全开源。

## 版本和来源

版本以 [ci/engine.json](../ci/engine.json) 为准。变更 CEF 时应同时核对其兼容性文件、Chromium 标签和 depot_tools 提交。当前输入如下。

| 输入 | 固定版本 |
|---|---|
| [CEF 兼容性文件](https://github.com/chromiumembedded/cef/blob/34573699afcaa0ef039de4fcd52ae1eff62fdd75/CHROMIUM_BUILD_COMPATIBILITY.txt) | 150.0.26 · 34573699afcaa0ef039de4fcd52ae1eff62fdd75 |
| [Chromium](https://chromium.googlesource.com/chromium/src/+/f9bafaff6cd140ac12949071a417ed464f9808c5) | 150.0.7871.323 · f9bafaff6cd140ac12949071a417ed464f9808c5 |
| [depot_tools](https://chromium.googlesource.com/chromium/tools/depot_tools/+/f4fadaf6a5ba1bced9d3d9021060667b563bf583) | f4fadaf6a5ba1bced9d3d9021060667b563bf583 |

使用 CEF 自带的 automate-git.py 和 GN 配置，仅生成 Release_GN_x64。不构建 Debug 版本，不分发独立调试符号，使用非组件构建，关闭需要额外配置文件的 PGO 阶段。未关闭沙箱、V8 或 GPU。以上设置偏向控制构建成本，未测定相对上游发行包的网页性能。

### Windows 实例调试追踪

原有 SDK 采用 CEF 150 的默认值。[第二份 SDK](https://github.com/forever-zephyr/my_new_browser/releases/tag/cef-52965325331-1) 保留同一版本，已通过四组共四十次启动及界面回归。追踪选项已固定在 ci/engine.json。非官方 Windows CEF 在 GN_DEFINES 之后会强制开启额外跟踪。ci/engine_build.py 在生成项目期间只将 enable_backup_ref_ptr_instance_tracer 的强制值改为 false，随后恢复生成器原文。不会关闭 BackupRefPtr 保护。此项影响 C++ 对象布局，新旧内核不可共用编译对象。生成后、SDK 打包和导入时均检查生成的 args.gn。参见[故障与证据](analysis/engine.md)。

## 触发与验收

仓库所有者在 Actions 中选择 **Chromium and CEF source SDK**，分支选 main。模式由手动输入选择，不接收外部 PR 触发。

1. `inspect` 拉取固定的 CEF 和工具提交，查询 Chromium 标签，核对兼容性文件，用 CEF 的参数生成器检查 Release_GN_x64 并引导 Python 工具。它只做预检，不编译 Chromium。
2. `graph` 在预检基础上检查 NTFS 可用空间，满足 100 GB 后才同步固定的 Chromium 源码和依赖，生成 GN 项目。使用 Ninja 验证实际依赖图、编译命令、对象文件导入和参数不匹配时的拒绝行为。该模式不发布 SDK。
3. `hosted` 在每个编译和链接任务中执行相同的主机检查与源码同步。各任务按依赖顺序编译，最后链接并导出 SDK。校验失败时停止，不会转用预编译包。
4. 独立的 Windows 任务校验同次运行的 SDK、提交、版本头、摘要、沙箱文件及资源，构建原生应用并从 ZIP 启动。用本地页面测试 V8 请求、新标签、切换、关闭和退出。只有发布任务具有 contents: write。
5. 成功时创建独立的 `cef-运行编号-尝试次数` 预发布，附件包括 `cef-windows-x64.zip`、`mybrowser-windows-cef-x64.zip`、`source-sdk.json` 和 `SHA256SUMS`。SDK 留给开发者，最终用户选择浏览器 ZIP。预发布不会替换稳定版。

在 [Windows 构建要求](https://chromium.googlesource.com/chromium/src/+/150.0.7871.323/docs/windows_build_instructions.md) 中，100 GB 为最低可用空间。实际机器会变化。[首次预检](https://github.com/forever-zephyr/my_new_browser/actions/runs/52486170758) 的 D 盘在工具引导后剩余 157.2 GB，处理器 4 核、内存 16 GiB。此读数不保证完整链接阶段的空间足够。GitHub [标准托管任务限时 6 小时](https://docs.github.com/en/actions/reference/limits)，[标准公开仓库计费规则](https://docs.github.com/en/billing/concepts/product-billing/github-actions)不适用于大型付费机器。

## 如何拆分编译

[单机实验](analysis/engine.md)在达到 6 小时限制时还没有完成编译。[依赖图脚本](../ci/engine_graph.py)读取 Ninja 的真实目标、传递输入和有向图，按最长的 C/C++ 对象依赖链划分层级。每层中可以并行编译互不依赖的单元。更新 Chromium 版本后先跑 `graph`，核对层数与规模，再根据日志调整任务分配和工作流矩阵。

[对象传输脚本](../ci/engine_objects.py)只接受当前工作流运行内、由同一仓库提交和内核配置生成的对象集合。使用本机生成的图核对路径及文件集合，核对 GN 参数、clang-cl、逐条编译命令和对象文件的 SHA-256。通过校验后只在临时 GN 输出中移除对应的 cc/cxx 编译规则。代码生成、Rust、汇编和链接由 Ninja 根据剩余依赖执行。最终任务必须取得全部批次。只上传分批对象压缩包作为短期 Actions 中间产物，不上传整个源码树或构建机配置。

获取 depot_tools 的 Git 提交最多尝试 3 次，每次都使用同一提交和正常 TLS 校验。如果上游连接中断导致任务失败，可在同一次运行中使用 **Re-run failed jobs**。对象包只保留两天，过期后需要重新构建。

这些检查可发现对象缺失、命令和版本不一致等问题。它们不能证明每个工具链输入都经过独立审计，也不能证明不同操作系统镜像的输出逐位一致。编译、链接和应用测试的结果分别记录在[实测记录](analysis/engine.md)。

## 应用如何复用 SDK

应用每次发布不需要重新编译 Chromium。对已验收的内核预发布，先核对 Actions 任务、输入提交、SDK 摘要及实测结果，再将同一发行页的 `source-sdk.json` 原样纳入 `ci/source-sdk.json`。该文件固定项目仓库、内核工作流提交、运行编号、源码输入和 SDK SHA-256。更换内核需要一次明确的版本变更。不要手工将上游文件改名为自编译包。

- 内核工作流强制使用本次构建产物。普通应用构建必须提供上述固定文件且仅使用对应的内核预发布，下载或校验失败即停止。
- v0.2.0 曾使用上游 CEF SDK。当前应用已移除上游二进制下载路径。engine.json 中的 upstream_sha256 只作为历史输入记录保留。完整包附带 ENGINE.json，`origin` 必须为 `source-build`。
- [SDK 测试](../tests/engine.py)在临时目录检查打包往返和拒绝不匹配输入。用已有 SDK 测试运输环节不代表 Chromium 源码编译成功。
