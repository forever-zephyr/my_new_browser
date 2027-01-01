# Windows 桌面迁移与扩展管理

## 2027-01-01 04:31 UTC · 基线

项目根目录，git status -sb 为 main 与 origin/main 一致，git log -3 的首项 bec1d84。gh release view 确认最新正式包 v1.1.0，源码 b054352。阅读 src/core/config.cpp、desktop.cpp、storage.cpp、src/win32/main.cpp、preferences.inl、extensions.cpp 和 tests/windows_extensions.py。原导出只写共享 Config，未含分组、主题或常用网站。旧导入选文件后立即替换整份配置。现有扩展登记表仅有路径、启用状态和清单。显示权限详情时重新读取清单，但按钮处理依赖打开对话框时的 changed 值。

计划沿用 C++20、nlohmann/json、Win32 和现有锁定的 CEF SDK。单独的桌面格式提供配置预览和书签合并，禁止把历史、会话、账号、登录状态、扩展授权和 WebDAV 数据放入备份。扩展按钮可隐藏，仍然通过菜单使用。候选标签在 GitHub Actions 的 Windows 2022 和 Ubuntu 24.04 上编译测试。此处尚无新测试结果。

## 2027-01-01 04:34 UTC · 第一轮开发

新建 src/core/profile.cpp、profile.hpp 和 src/win32/migration.inl。桌面备份使用独立的 mybrowser-desktop 格式，嵌入共享设置和桌面偏好，并存储布尔主题和启动首页选择。导入预览默认合并书签，已有同网址分组保留。替换模式保留本机历史记录和恢复会话选择。多文件写入前读取现有值，写入失败反向恢复已更改的文件。没有实现断电事务。新增 tests/core.cpp 用例及 tests/windows_migration.py，后者以系统文件选择器导出和导入，锁住第二个文件测试真实替换失败，核对取消和重新启动。计划使用 v1.2.0-desktop.1 在 Actions 执行，等待实测。

## 2027-01-01 04:38 UTC · 静态阅读版迁移与扩展迭代

[53089050443](https://github.com/forever-zephyr/my_new_browser/actions/runs/53089050443) 基于 bf0d2b5，Windows 阅读版任务 164396191432 完成，核心测试和两次进程运行通过。日志确认系统文件选择、导出、取消、格式拒绝、写入失败回滚、合并、恢复和重启。检查 screen-static 18380239427 的 transfer.png 和 import-preview.png，可见四个操作按钮和两项导入模式，默认合并，焦点在取消。Linux 两种链接模式及集成回归通过。CEF 仍在执行。

新增扩展固定偏好，兼容省略 pinned 的旧记录。工具栏布局只计算固定按钮，未显示图标延后到实际出现时解码。隐藏后保留运行和菜单入口。宿主重新读取清单决定是否需要确认。原生迁移和扩展窗口复用设置按钮绘制，保留系统高对比度模式。计划 CEF 测试管理窗口打开后修改清单、拒绝新增权限、隐藏按钮、重启后保持隐藏、菜单弹窗、重新固定和深色截图。

## 2027-01-01 04:40 UTC · Chrome 书签格式

扩展候选 befc0ef 已启动 [53089511943](https://github.com/forever-zephyr/my_new_browser/actions/runs/53089511943)。Tavily 检索 Chromium bookmark_html_writer.cc NETSCAPE-Bookmark-file-1，在 2027-01-01 UTC 核对项目固定版本的 [官方书签写入器](https://github.com/chromium/chromium/blob/f9bafaff6cd140ac12949071a417ed464f9808c5/chrome/browser/bookmarks/bookmark_html_writer.cc)。输出为 UTF-8，DL 嵌套文件夹，H3 文本与 A 标题按 HTML 内容转义，HREF 属性仅替换双引号，图标可以是很长的内嵌数据。计划只读取用户选中的导出 HTML 并始终合并，忽略图标、非 HTTP(S) 链接和重复项。保留最内层文件夹和本机标题，不改共享配置格式。

## 2027-01-01 04:47 UTC · 扩展测试竞态及 HTML 对话框

53089050443 全部适用任务成功。53089511943 的 CEF 作业 164397645747 在解压运行阶段退出 1。gh api actions/jobs/164397645747/logs 显示 tests/windows_extensions.py:135 的 KeyError 为 pinned。测试主动去掉该字段模拟旧配置，BM_CLICK 异步投递后首次轮询可能仍是旧数据。改用 get，字段缺失时继续等待，仍要求落盘布尔值、重启可见性和弹窗均正确。其余桌面迁移、站点隔离偏好和临时浏览回归成功。

接入 Chrome HTML 预览和仅合并，书签栏、管理器和地址联想使用本地标题。readBounded 按实际长度分配并检查读取结果。新增 core 边界样例、Win32 合成 HTML 取消、合并、重启、标题搜索。候选 v1.2.0-desktop.3 计划复测。

## 2027-01-01 04:54 UTC · Chrome 实际导出

[53090422021](https://github.com/forever-zephyr/my_new_browser/actions/runs/53090422021) 基于 96384dd。Linux 常规与 musl、归档及 Win32 阅读版通过。作业 164400515231 中使用符合 Chromium 格式的合成 HTML。截图 18380774665 的 transfer.png 确认五个操作均可见，无文字重叠。

另用 gh workflow run windows-bookmarks.yml --ref main 执行 [53090662995](https://github.com/forever-zephyr/my_new_browser/actions/runs/53090662995)，提交 f071145，Windows 2022 作业 164401211544 退出 0。tests/windows_chrome_export.py 通过本机 ChromeDriver 启动全新 Chrome 159.0.8154.59，插入四条合成书签，调用 Chrome 书签管理器导出并驱动系统保存对话框。本次 HTML 1253 字节，SHA-256 987dccb273cfc71be35e1e13a6a11cc6900eac2f53a67a8f33be206c7e369bfc，日期字段随重跑变化。未上传浏览器目录或书签文件。tests/windows_migration.py 把原文件交给从源码构建的阅读版，确认跳过两项、保留一个本机重复项、新增一项、取消不写入、标题分组和查询参数不变。重启后管理器和地址栏均能按中文标题查找。实际导出样例只覆盖上述四项，深层目录与长度边界由 core_test 覆盖。

gh release view v1.1.0 --json assets 确认 Windows CEF ZIP SHA-256 366aec5e846de2b9ed7ef28b32b39bc799f3af7adf516ee28d899f2bc68d87f1。下一次 versions 对照两端均执行保留三页。升级回归增加旧版含中文分组的实际设置和可见书签栏检查。

## 2027-01-01 04:56 UTC · 候选结果

53090422021 五项适用作业完成，CEF 164400515245 退出 0。日志确认两个固定状态的弹窗、重启、临时页无普通扩展脚本、MV3 worker 消息与 storage.local、合成 Chrome HTML、迁移回滚和两次启动。检查 18381887262 的 extensions-night.png，深色列表、路径、权限和固定按钮均可见。截图为测试机的合成扩展，不代表所有商店扩展的兼容性。正式包计划另跑 40 次启动及 Android 模拟器，归档 Chrome 导入、浅深扩展及预览截图。

## 2027-01-01 05:01 UTC · 正式构建与大书签库回归方案

v1.2.0 由 7317d8c 触发 [53091448987](https://github.com/forever-zephyr/my_new_browser/actions/runs/53091448987)，SDK 下载、归档、Linux 及 APK 构建任务完成。另加手动工作流 gh workflow run windows-bookmarks.yml -f release=v1.2.0，在确认公开包后执行。tests/windows_bookmark_load.py 验证 Compact 归档版本，使用隔离回环服务生成 1000 个中文标题，导入前、导入后、重启后各采一次全部 mybrowser 进程的 PrivateMemorySize64 合计。用 WM_SETTEXT 反复提交末条标题和无结果查询各 30 次，计时到消息返回，断言列表条数。该时间不含屏幕合成或人的输入时间。导入和查找期间不应有本地目标请求，按回车后应只访问选中项。尚待运行。

## 2027-01-01 05:12 UTC · v1.2.0 公开包

[正式工作流](https://github.com/forever-zephyr/my_new_browser/actions/runs/53091448987) 的八项任务均成功。gh release view v1.2.0 返回 30 个附件，非草稿、非预发布。Windows CEF 作业 164403786498 的 ZIP 通过 40 次启动、脚本、退出，含首页搜索 10 次。日志确认旧扩展登记表、按钮隐藏与显示、弹窗、worker、迁移回滚、重启、AppContainer 文件访问。查看 screen-cef 18383370193 的 chrome-bookmarks.png，深色预览仅显示合并，焦点在取消。Android 模拟器适用 WebView 预览 APK，本次未重新编译独立 Android 内核。Windows SDK 与 v1.1.0 相同。

| Windows ZIP | 字节 | SHA-256 |
|---|---:|---|
| cef | 237002752 | 5c0f26012ee02b57a5d2e0609a76cb5f17c5916143a962fbf21f8070043b595f |
| compact | 222647325 | 73e2a7a3c410724c8c402c2f7329864f403a9d49d95d8d93039226bec7ad9480 |
| static | 634727 | 38e323c75074ba5a1d6921e1d5f387810736b03ee70d711481670dc015a62f49 |

[千条书签](https://github.com/forever-zephyr/my_new_browser/actions/runs/53092687182) 使用测试提交 e568fe5 和正式 Compact ZIP。作业 164407644620 成功，artifact 18382692264 的 [原始数据](windows-53092687182.json) 记录导入前、导入后、重启后分别为 77.13、84.17、77.60 MiB 私有提交内存，均为 4 个进程。每阶段仅采一次，包含文件选择器、缓存与分配器影响，不能作为每条书签的固定成本。导入后与重启后的末条命中中位数 1.643、1.630 毫秒，未命中 1.022、0.963 毫秒。列表上限 6 条，只在用户选中并回车后收到 /entry/999。未测屏幕绘制延迟或公网流量。

## 2027-01-01 05:15 UTC · 升级、重启和测试服务时序

[53092731463](https://github.com/forever-zephyr/my_new_browser/actions/runs/53092731463) 作业 164407779047 检查发布清单的 29 个附件摘要，并实际下载 Windows 三份完整 ZIP。使用 v1.1.0 各自的更新器，经由 static 598685、cef 805562、compact 802094 字节的增量 ZIP 更新。三组重启后对照全包文件，验证书签栏可见、中文分组、旧配置和额外用户文件保留。

对已发布的 ZIP 运行 gh workflow run windows-stability.yml -f release=v1.2.0 并分别指定 edition=cef 和 compact。两项均 40/40，通过新解压、复用目录、启动首页和点击搜索框回车四种场景。完整记录为 [CEF](windows-53092752622.json)（作业 164407848312，附件 18381584819）和 [Compact](windows-53092741757.json)（作业 164407812839，附件 18382986355）。两台托管机不可直接互比。新解压到回环脚本回报中位数分别 3852、3844.5 毫秒，复用目录为 485、516 毫秒。搜索组为 492、523.5 毫秒。

完整版本的 Python 3.12.10 回环 HTTP 服务有两次在 windows_stability.py:39 写入时报告 WinError 10053。浏览器的 40 组导航、脚本回报和退出断言全部成立。原测试在发送响应前就允许浏览器退出，并向空响应写空字节。调整为只在响应写完后通知退出，仍记录收到请求时刻，不吞掉异常。计划用同一正式 ZIP 重测。

## 2027-01-01 05:20 UTC · 复测与验收结论

测试提交 ee39c77，对同一正式 CEF 包再次执行 [53093258081](https://github.com/forever-zephyr/my_new_browser/actions/runs/53093258081)。作业 164409440656 返回成功，[附件 18383690155](windows-53093258081.json) 覆盖四组各 10 次启动、脚本确认与退出，日志未再次出现 Python 回溯。仅测试端时序变化，程序二进制未改变。公开下载后共测 120 次，含 CEF 两轮 80 次、Compact 一轮 40 次，其中 30 次经过首页搜索框。不能排除其他系统、设备和输入法的偶发问题。

[新旧版本和 Chrome 对照](chrome-ux-review.md) 两项五轮交替回归均完成。三种升级、两类书签导入、扩展固定、取消和重启均有实测。下一步优先考察十站全开时的常驻开销、全新解压首次启动与高 DPI 输入法体验。未做独立安全审计、长时间真实负载或断电恢复保证。
