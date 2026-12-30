# Windows 窗口与扩展

## 2026-12-30 16:09 UTC · 基线

项目根目录，起点 49bc9e0，初始工作树干净。旧版中央 SearchBox 是 BS_OWNERDRAW 按钮，点击时 WM_COMMAND 将焦点交给 Address。旧 tests/windows.py 只检查首页可见性和配置导航。新增 tests/windows_search.py 与 windows-search.yml，Windows Server 2022 标准托管机按工作流中固定的 SHA-256 取回 v0.2.1 CEF 和 Reader，模拟鼠标按下、抬起、输入公开测试词、回车和新建标签。用 gh workflow run windows-search.yml --ref main 触发。未获用户机器的崩溃转储，不能预断根因。

Tavily 的两组配额均返回 HTTP 432。改查固定上游公开源码。只阅读 UI 指南中的对比度、焦点和键盘规则，遵循项目要求，不在本地执行设计或构建程序。

## 2026-12-30 16:13 UTC · 旧版事件顺序

[初测](https://github.com/forever-zephyr/my_new_browser/actions/runs/52788637999) 两个进程均通过第一次点击及焦点检查，未退出，提交后 30 秒未见预期 URL。测试用 PostMessage 连发第二、三次点击，焦点可能在最后两个点击尚未处理时已满足。旧版失焦会清空地址栏。改为同步发送点击再输入，区分测试顺序与应用故障。

## 2026-12-30 16:19 UTC · 同步点击与设计依据

[0d08267 回归](https://github.com/forever-zephyr/my_new_browser/actions/runs/52789070739) 的两档 Windows ZIP 均通过三次同步点击，提交时仍超时。进程保持响应，跨进程读取的文本仍为测试词，焦点已移出。该结果不能证明点击崩溃的直接原因。新版将中央按钮改为独立 EDIT，移除失焦改写与跨控件转焦，以 WM_GETTEXT 核验导航。

上游 [CEF 应用回调](https://github.com/chromiumembedded/cef/blob/34573699afcaa0ef039de4fcd52ae1eff62fdd75/include/cef_app.h)与 [Chromium ExtensionService](https://github.com/chromium/chromium/blob/f9bafaff6cd140ac12949071a417ed464f9808c5/chrome/browser/extensions/extension_service.cc#L380) 表明可在浏览器进程初始化时指定本地解包扩展。实际运行依赖品牌、策略、CEF 构建和扩展 API，以真实页面验证为准。

## 2026-12-30 16:25 UTC · 首次构建

[desktop.1](https://github.com/forever-zephyr/my_new_browser/actions/runs/52790841294) 的 MSVC 报告 C2062、C2065。引入 GDI+ 所需的系统头后 small 与 RPC 宏冲突，星标状态在绘图函数之后声明。改用 smallFont 并调整定义顺序。[旧包复测](https://github.com/forever-zephyr/my_new_browser/actions/runs/52790915398) 用 WM_GETTEXT 发现跨进程 SetWindowTextW 设置的内容并没有送到 EDIT，输入改用 WM_SETTEXT。此前超时不能作为搜索提交缺陷的证据。

## 2026-12-30 16:31 UTC · Windows Server 2022 复测

[旧版两档](https://github.com/forever-zephyr/my_new_browser/actions/runs/52791417402) 已通过点击、UTF-8 搜索与新标签焦点检查。更正前述超时结论，未在托管机复现用户点击时的退出。新版 [desktop.2](https://github.com/forever-zephyr/my_new_browser/actions/runs/52791361133) 的阅读版从 ZIP 解压后验证通过，截图 screen-static 中两个原生输入框均缺少提示，改为由输入控件绘制提示，并以多边形替换逐列绘制的山林。完整版编译成功，首次启动在 35 秒内没有观察到窗口，默认日志为空。下一轮仅在有启用项时注册 CefApp，测试环境启用本地诊断。

## 2026-12-30 16:38 UTC · 重启

[desktop.3](https://github.com/forever-zephyr/my_new_browser/actions/runs/52792585645) 静态版全部通过，实际截图已显示两个中文输入提示。CEF 首次启动和退出成功，第二次启动在访问本地首页前超时，未看到主窗口或网络请求，CEF 日志停在初始化，未见 fatal。空扩展清单并未消除问题。下次在主进程初始化 CEF 前启动系统绘图库并延后释放，记录初始化阶段。在独立的目录继续运行搜索和扩展检查，任何一项失败仍阻止发布。

## 2026-12-30 16:44 UTC · 初始化与扩展分离取证

[desktop.4](https://github.com/forever-zephyr/my_new_browser/actions/runs/52793609388/job/163413173757) 的阅读版、CEF 的两次 V8 页面、标签切换和书签均通过。screen-cef 的 new-tab.png 中可见中文提示、拼图按钮与三个入口。临时扩展首次启用后收到 /extension-ready，停用后收到 /plain。搜索测试启动和更改清单后启动均停在 init 与 initialized 之间，尚未创建 Win32 首页。调整图形会话时序未完全解决启动问题。新增 tests/windows_startup.py，对旧 ZIP 重复十次启动进程，验证是否为这次界面引入的问题。计时包括读取已存在的测试配置，失败时输出本地合成测试的进程阶段和线程等待状态。

## 2026-12-30 16:48 UTC · 系统绘图依赖对照

[旧版连续启动](https://github.com/forever-zephyr/my_new_browser/actions/runs/52795005121/job/163417740186) 十次均通过，测试配置下窗口在 0.31 至 0.42 秒可见。对照候选版撤除 GDI+ 和相关系统头，保留传统 GDI 图形栈，仅对图标、圆角和山景局部超采样，在新版执行相同十次启动，仍使用原沙箱及固定 SDK。

## 2026-12-30 16:55 UTC · Chromium 默认实验

[desktop.5](https://github.com/forever-zephyr/my_new_browser/actions/runs/52795393196/job/163419233387) 的 CEF 首页首次与连续点击、中文输入、提交、标签草稿与箭头导航均通过，搜索词正确还原。重复启动第二次、扩展停用时仍未成功初始化。绘图依赖不能解释所有失败。cdb 看到多个线程等待，CPU 时间 0.078 秒。SDK 未生成完整符号，栈中的最近导出符号不能用于判断具体函数。日志显示 Chromium 载入大量默认实验。

官方[开关定义](https://github.com/chromium/chromium/blob/f9bafaff6cd140ac12949071a417ed464f9808c5/components/variations/variations_switches.cc)和[应用条件](https://github.com/chromium/chromium/blob/f9bafaff6cd140ac12949071a417ed464f9808c5/components/variations/service/variations_field_trial_creator.cc#L147)说明未使用 Chrome 品牌的构建默认启用测试配置。下次以 disable-field-trial-config 选择产品默认值，并用普通发布环境运行，保留十次独立进程测试及全部扩展检查。不停用沙箱或更改安装目录权限。

## 2026-12-30 17:01 UTC · 候选包验收

[cef.6](https://github.com/forever-zephyr/my_new_browser/actions/runs/52796830749/job/163424129299) 使用 fecd3e8、Windows 2022 和 ci/source-sdk.json 对应的 SDK。GitHub Actions 在仓库根目录执行 ./ci/windows.ps1 cef prepare、compile、link、package、launch。各阶段成功。标准发布模式下连续十次启动与退出成功，已存在配置的测试副本中首次可见用时 0.31 至 0.33 秒，并非冷启动保证。没有单独隔离日志级别与测试实验配置的影响，不能确认某个实验就是卡住的根因。

- tests/windows.py 两次访问 /index.html 并收到 /v8-ready。添加 8 个空标签未请求首页，切换、关闭和书签通过。检查 screen-cef 中的 new-tab.png，三枚快捷入口和中文输入提示都可见。
- tests/windows_search.py 在第二份解压目录对中央 EDIT 发送三次鼠标按下和抬起，逐次核对焦点。逐字输入中文、Esc、空提交、UTF-8 查询还原、标签草稿隔离、箭头提交 URL 和退出均通过。使用公开合成词，未检查搜索引擎返回内容。测试使用控件消息，未覆盖用户设备的输入法、鼠标驱动或真实崩溃转储。
- tests/windows_extensions.py 在路径含空格的临时目录准备测试清单和脚本，写入本地审批记录，依次收到 /extension-ready、/plain、/plain、/plain，分别对应启用、停用、清单变化、Manifest V2。未自动操作文件选择对话框，未验证商店、弹窗或其他第三方扩展。tests/cef_files.ps1 权限分离检查通过。
- [静态版](https://github.com/forever-zephyr/my_new_browser/actions/runs/52795393196/job/163419233409) 也通过搜索与标签验证。最终正式标签将重新运行所有平台测试并逐项验证发布归档。

## 2026-12-30 17:08 UTC · v0.3.0 已发布

[正式工作流](https://github.com/forever-zephyr/my_new_browser/actions/runs/52797842536) 由 ac0a2d7 的 v0.3.0 标签触发。八项全部成功。[完整包测试](https://github.com/forever-zephyr/my_new_browser/actions/runs/52797842536/job/163427619458) 再次通过三次点击、中文搜索、箭头跳转、十次进程启停（0.30 至 0.33 秒可见）、四项扩展检查和 AppContainer 权限检查。新增八个本地标签未触发额外首页请求。上节限制仍适用。

[发布检查](https://github.com/forever-zephyr/my_new_browser/actions/runs/52797842536/job/163429892256) 校验 CEF 261 个文件、阅读版 15 个文件、Linux 16 个文件、Android 15 个文件。用 gh release view v0.3.0 --json assets 和 gh release download v0.3.0 --pattern SHA256SUMS --output - 复核[正式附件](https://github.com/forever-zephyr/my_new_browser/releases/tag/v0.3.0)，校验表中 11 项与 GitHub API 摘要均一致，同渠道核对不等于独立构建复现。

| 附件 | 字节 | SHA-256 |
|---|---:|---|
| mybrowser-windows-cef-x64.zip | 237504155 | d988159f4470f3c66a801921609dbab21f9cea5f640da40e3525543ca32b446f |
| mybrowser-windows-static-x64.zip | 301751 | e5a79defae46f711bd7bd18e9941c52372ce76f4c64b3d55c8d5ba1dcba5d60c |
| windows-home.png | 53608 | 3fcb070731c7aa106ec40a6fe642d7c693bdc98476a719423d7bb662c99b95d4 |

若仍出现点击退出，下一步应按实际 Windows 版本、输入法和应用错误事件中的故障模块定位。不要公开个人配置和转储。

## 2026-12-30 18:30 UTC · 从界面验证本地审批

起点 a466433，main 与 origin/main 一致，初始工作树干净。上轮 tests/windows_extensions.py 通过手写 extensions.json 验证脚本注入，未操作管理界面。计划在 Windows 2022 上从解压包点击入口、选择 manifest.json、取消和同意审批，重启验证页面变化、停用和移除。新增搜索组合消息、连续点击和失焦切换检查。输入为测试目录临时创建的 MV3 文件，未使用个人扩展、个人数据或新依赖。

### 18:33 UTC · 输入与边界

原生对话框资源编入 mybrowser.dll，检查与选择使用 Win32。扩展版本按 [Chrome 清单版本说明](https://developer.chrome.com/docs/extensions/reference/manifest/version)限制为一至四段、每段 0 至 65535、无前导零且不全为零。该规则当日直接核对官方文档，前次 Tavily 配额不可用。tests/windows_search.py 发送 WM_IME_STARTCOMPOSITION、回车和 WM_IME_ENDCOMPOSITION，检查保留草稿。20 次双击与新建关闭空标签交替进行，最后从本地 HTTP 服务器核对箭头导航。组合消息测试没有调用具体厂商输入法。

### 18:36 UTC · 首次完整交互

[desktop.1](https://github.com/forever-zephyr/my_new_browser/actions/runs/52813782744) 两端均通过组合消息、20 轮双击和开关标签、中文编码、实际 GET /test。CEF 十次启动通过。新扩展用中文和空格目录，经系统选择器取消、确认、保存相对路径成功，screen-cef/extensions.png 显示来源、权限及重启说明。重复登记触发正确的提示框，但测试等待 ID 1 超时，实际单按钮 ID 2。改为检查提示文字和唯一可见按钮，仍严格校验明确的同意与取消按钮。补测四种无效版本和确认中途清单变化。

### 18:43 UTC · 交互验收

[cef.2](https://github.com/forever-zephyr/my_new_browser/actions/runs/52814872936/job/163485772926) 提交 e9d9a48 的 Windows 2022 任务成功。仓库根目录执行 ./ci/windows.ps1 cef prepare、compile、link、package、launch。脚本对第二份解压副本依次运行 tests/windows_search.py、tests/windows_startup.py 和 tests/windows_extensions.py，使用 tests/windows_extension_ui.py 通过应用进程的 Win32 消息操作真实界面。已查看 screen-cef/extensions.png 中的来源、匹配网站和重启说明。

- 搜索组合消息、20 轮双击与切换空标签、GET /test、十次启停正常。
- 初始本地页面回报 /plain。用系统选择器选取中文带空格目录，依次拒绝 0.0、1.02、65536、1.2.3.4.5 和审批中途改变的清单。取消后无登记文件，同意后记录使用相对路径，重复选择没有产生第二条记录。
- 重启观察 /extension-ready。停用后为 /plain。再次启用后加入 storage 权限，重启仍为 /plain，确认新增权限后变为 /extension-ready。取消移除仍有一条记录，确认后原文件保留，再次启动为 /plain。旧版 V2 记录对应 /plain。AppContainer 文件权限回归正常。本轮测试未使用商店或用户安装的扩展，测试只证明所用 API 的行为。

### 18:49 UTC · v0.3.1 正式验收

[八项正式任务](https://github.com/forever-zephyr/my_new_browser/actions/runs/52815777766)以 86604d1 发布，均成功。[Windows 完整包](https://github.com/forever-zephyr/my_new_browser/actions/runs/52815777766/job/163488868385)复验上述七次扩展页面加载及十次进程启动，窗口可见时间 0.31 至 0.42 秒，已存在测试配置。两档 Windows 的搜索交互通过，Android 系统 WebView 版模拟器通过。本轮没有更换内核，也未重新发布 Android Full 和 Compact。

[发布任务](https://github.com/forever-zephyr/my_new_browser/actions/runs/52815777766/job/163491357111)逐项核对 4 个归档、12 项附件摘要。使用 gh release view v0.3.1 --json assets,isDraft,isPrerelease 和 gh release download v0.3.1 --pattern SHA256SUMS --output - 核对[正式版](https://github.com/forever-zephyr/my_new_browser/releases/tag/v0.3.1)已公开，12 项与 GitHub 元数据相符。这是同渠道一致性验证。

| 附件 | 字节 | SHA-256 |
|---|---:|---|
| mybrowser-windows-cef-x64.zip | 237509925 | 3bac25406c5e3a5de02fd4d016091f83f6cbdae5877221d144e9fce3c1042c79 |
| mybrowser-windows-static-x64.zip | 301934 | c4e35befefa19e1fabbbfa92a84cf03862146d69fcc256fd18d94ade72e797b7 |
| windows-extensions.png | 16552 | ff7654a6e2dd36c93f1e9bd0e12f854f6cf835ee811c8c6db9b455a8f3da4ba9 |
