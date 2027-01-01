# Windows 性能与交互迭代

## 2027-01-01 05:26 UTC · 计划与基线

项目根目录，git fetch origin main、git status -sb 与 git branch -vv 确认 d0bc4af 工作树干净，gh release view 最新为 v1.2.0，Windows CEF ZIP SHA-256 5c0f26012ee02b57a5d2e0609a76cb5f17c5916143a962fbf21f8070043b595f。建立 development/desktop-1.3 和 integration/1.3。开发候选先在 Actions 分项验证，首次合入 integration 后执行全平台、Windows 重启和性能验证，只有通过的集成版本可合入 main。正式标签再完整构建及复测。沿用 ci/source-sdk.json 的 CEF 150.0.26 与 Chromium 150.0.7871.323，不调整沙箱、进程隔离或系统保护。代码本地仅阅读编辑，测试限 GitHub 托管机。

阅读 [v1.2.0 报告](desktop-transfer.md)、[资源对照](chrome-ux-review.md)、src/win32/{main.cpp,cef_files.cpp,tab_actions.inl,toolbar.inl,extensions.cpp} 与 tests/windows_{stability,compare,recent}.py。旧报告新解压到脚本约 3.85 秒、复用约 0.5 秒。旧启动记录从文件授权完成后开始，无法把进程启动前段与宿主工作区分。旧版十站全开约 508 MiB。研究方向为测量创建窗口、启动器与内核开销、减小内存、可配置自动休眠、优化原生标签和地址栏、支持扩展选项页。新旧版基准对照需在同一作业内交替运行。

用 Tavily 检索 CEF OnMediaAccessChange 与 MV3 options_ui，核对 [锁定版 CEF 回调](https://github.com/chromiumembedded/cef/blob/34573699afcaa0ef039de4fcd52ae1eff62fdd75/include/cef_display_handler.h) 和 [Chrome 选项页](https://developer.chrome.com/docs/extensions/develop/ui/options-page)。媒体源访问回调不能证明一般音视频播放状态。选项页允许 options_ui.page 和 options_page，宿主可在独立窗口显示本地文件。尚待验证。

## 2027-01-01 05:32 UTC · 实验一

Tavily 查阅 V8 optimize_for_size 并由固定版 Chromium DEPS 定位 [V8 定义](https://github.com/v8/v8/blob/d9b4f81cb6f4941a85d31b20f9646eb64a45e604/src/flags/flag-definitions.h) 和 [CEF 设置](https://github.com/chromiumembedded/cef/blob/34573699afcaa0ef039de4fcd52ae1eff62fdd75/include/internal/cef_types.h)。候选 v1.3.0-cef.1.opt 尝试 --optimize-for-size，保留 JIT。增加启动阶段测量，移除首次选中标签前重复的空布局。tests/windows_compare.ps1 固定 v1.2.0 摘要。取五轮十站、保留最近三页与延迟数据，收益不明确则移除实验参数。
