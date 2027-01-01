# 轻量浏览器后续开发与验证

## 2026-12-31 07:31 UTC · 起点

仓库根目录，git status -sb 为 main 与 origin/main 同步，基线 2b87050，只有前次评审与索引已暂存。gh run list 确认发布 52873390204、升级验证 52874449710 都已完成。目标按 [Chrome 操作与资源评审](chrome-ux-review.md) 执行，从导航、原生工具栏与标签行为开始，后续依次覆盖常用网站和本地联想、资源管理、设置与隐私、扩展及密码管理评估、内核与基准对照。记录以实际运行的提交为准，不能由旧版本结果推定新版本通过。

使用 ci/source-sdk.json 固定 Chromium 150.0.7871.323、CEF 150.0.26，Windows 2022、C++20。按项目约束只在 GitHub Actions 构建和运行应用。核对 CEF 34573699 的 [打开方式](https://github.com/chromiumembedded/cef/blob/34573699afcaa0ef039de4fcd52ae1eff62fdd75/include/cef_request_handler.h)、[图标通知](https://github.com/chromiumembedded/cef/blob/34573699afcaa0ef039de4fcd52ae1eff62fdd75/include/cef_display_handler.h)、[图片及音频接口](https://github.com/chromiumembedded/cef/blob/34573699afcaa0ef039de4fcd52ae1eff62fdd75/include/cef_browser.h)。计划通过 release.yml 的 desktop 测试标签验证 Linux 单测和两种 Windows ZIP，并核对界面图像和真实 HTTP 请求。

## v0.5 首次实现

变更共享回环地址判断、Activity 可选 pinned 数组、窗口的草稿状态与退出顺序，新增 navigation.inl 和 tab_actions.inl。计划由 tests/core.cpp、tests/windows_activity.py 覆盖地址、固定索引、保留草稿与选区、切换和真实拖动消息。现有测试仍覆盖首次启动、下载和扩展，其他交互继续增加针对性回归。退出取消不保证已关闭网页的动态状态。未新增任何运行库。

## 2026-12-31 08:05 UTC · 首轮实测与后续调整

[52927168978](https://github.com/forever-zephyr/my_new_browser/actions/runs/52927168978) 对 f27048b 的五项任务均成功。通过 gh api actions/jobs/163861099865/logs 读取测试输出。tests/windows.py 在 CEF 版新增 8 个空白标签，进程数 6 → 6，私有字节 178188288 → 179032064，额外主页请求 0。tests/windows_activity.py 证实草稿、选区、拖动、会话和重新请求。手动休眠两个简单网页前后为 7 → 5 个进程、209776640 → 142397440 私有字节。此单次数据不代表与 Chrome 的差异。静态版截图 artifact 18313169443 中本地搜索、地址栏、标签和晨湖背景布局正常。

日志同时出现每次加载后请求两次 /favicon.ico。新方案对这个默认路径仅保留 Chromium 自身请求，使用本地图标兜底，其他同源图标保留显示。继续验证页面查找、图标和重定向草稿。查找接口对照固定 CEF 提交的 [cef_find_handler.h](https://github.com/chromiumembedded/cef/blob/34573699afcaa0ef039de4fcd52ae1eff62fdd75/include/cef_find_handler.h) 与 cef_browser.h。新测试由 release.yml 的 Windows 解压验证触发，计划检查两次命中、前后移动、无结果和 Esc。

## 2026-12-31 08:09 UTC · 导航回归设计

新增 tests/windows_navigation.py，由 ci/windows.ps1 launch 在完整 Windows ZIP 上运行。回环 HTTP 页面通过门控请求触发跳转，断言草稿、选区和 Esc。tests/window_capture.ps1 检查标签栏内预设的 PNG 色块。再向 Chromium 的窗口发送中键打开及左键激活，要求第二个页面收到请求、选中项不变。编辑页注册 beforeunload，第一次拒绝，验证第一个页签可以重载且第二页未重载，第二次同意后检查进程退出。尚待 CI 核对桌面环境是否接收鼠标消息。

## 2026-12-31 08:13 UTC · 查找与下载

[52928321752](https://github.com/forever-zephyr/my_new_browser/actions/runs/52928321752) 的静态阅读版通过，完整版本在首次查找收到 0 / 2，预期 1 / 2。比对固定代码 [CEF 实现](https://github.com/chromiumembedded/cef/blob/34573699afcaa0ef039de4fcd52ae1eff62fdd75/libcef/browser/browser_host_base.cc) 和 [Chromium FindTabHelper](https://github.com/chromium/chromium/blob/f9bafaff6cd140ac12949071a417ed464f9808c5/components/find_in_page/find_tab_helper.cc)，末参传入 find_match，搜索词改变会自动开启新会话。修改首次请求为选择匹配项，保留原测试。静态版 find.png 显示状态提示与下拉控件重叠，调整其位置及查找条配色。

提前处理下载的高频刷新，普通进度只在对话框可见时合并，完成、暂停、失败立即更新。按下载 ID 保留选中行，工具栏显示最新活动任务进度，开始下载不弹管理窗口。tests/windows_downloads.py 将主动打开管理器，验证系统另存为对话框、字节一致、暂停、继续、取消和清除。

[52928718433](https://github.com/forever-zephyr/my_new_browser/actions/runs/52928718433) 在修正查找之前发起，复现 0 / 2。真实重定向后的草稿、选区、Esc、同源 PNG 图标像素、中键在后台打开均通过。切换至原后台页后立即点击未收到 /edited。下轮等待可见页完成合成，用 mousedown 和 navigator.userActivation.hasBeenActive 同时要求真实用户激活。增加两个并发下载的选中行、暂停和取消对象断言。

## 2026-12-31 08:22 UTC · 查找、后台打开和取消退出通过

[52929653959](https://github.com/forever-zephyr/my_new_browser/actions/runs/52929653959) 的 056afec 两档均验证 F3、首次匹配 1 / 2、前后切换、无结果与 Esc。阅读版截图 18315865392 已不遮链接。完整版任务 163869229568 的回环日志出现 /edited，取消退出后 /landing 第二次加载，/other 仅一次，退出重试通过。两个页面休眠前后 212082688 → 142045184 私有字节。首个默认图标重复请求已消失。

该轮仍失败。第七次扩展启动没发出 HTTP 请求，进程仍在，诊断显示 Responding False。开启应用现成的启动记录保留诊断。并发下载插入第二条后第一条仍被选中，随后暂停操作超时，前一次单文件暂停已成功。系统文件选择器结束后先点击浏览器的下载管理入口再操作非模态窗口，不更改暂停状态断言。查找条改用地址栏底色，以免白色网页上边界难辨。

## 2026-12-31 08:25 UTC · 地址联想与标签检索

以 37df9b4 为基线。下一批使用 src/win32/omnibox.inl、本地 LISTBOX 和按需对话框。地址候选按打开页、书签和允许记录的历史排列，去重，最多 6 项。查找使用 FindStringOrdinal，不做网络请求。选择已打开的页面前重新确认标签 ID 与网址。tests/windows_local.py 计划从仅含书签、关闭记录但留有旧历史的目录启动，检查首页、本地候选、请求次数和标签搜索。此阶段等待 CI，仍未进行 Chrome 对照。

## 2026-12-31 08:31 UTC · 复测与新标签页

[52930564276](https://github.com/forever-zephyr/my_new_browser/actions/runs/52930564276) 完整版通过所有用例，包括并发下载与扩展七次启动。未复现一次启动无响应，未确定根因。发起 v0.5.0 全平台构建，使用通过的 37df9b4。

[52930844505](https://github.com/forever-zephyr/my_new_browser/actions/runs/52930844505) 两档都通过 tests/windows_local.py。Windows CEF 的另一个测试在 HTTP 服务收到 /second 后未及时读到历史文件中的条目。没有证据表明是地址联想引起。可能的文件占用由 UI 计时器在保存失败时限次重试，补充超时诊断，不放宽断言。

新增 desktop.json，限制 6 个 HTTP(S) 快捷方式、单层本机书签分组与纯色背景。tests/core.cpp 验证序列化与错误输入。tests/windows_local.py 拟验证编辑与删除、仅点击才加载、分组不写进同步配置。历史与书签、站点的访问范围互相独立。当前测试未覆盖系统高对比度和不同 DPI 切换。

## 2026-12-31 08:35 UTC · v0.5.0 发布验收

[正式发布](https://github.com/forever-zephyr/my_new_browser/releases/tag/v0.5.0) 对应 37df9b4，[52931216416](https://github.com/forever-zephyr/my_new_browser/actions/runs/52931216416) 八项任务成功。Windows CEF 任务 163874395988 通过跳转与选区、图标、中键后台打开、退出取消和编辑页保留、并发下载、查找及会话。新增 8 个本地标签前后进程数均为 6，私有字节从 172101632 变为 172720128，增加 0.59 MiB，新增主页请求为 0。另一场景中两个回环网页手动休眠，7 → 5 个进程，201986048 → 138764288 私有字节，下降约 31.3%。两个场景都没有 Chrome 对照。Android 为系统 WebView 预览签名版。

使用 gh release view v0.5.0 --json url,assets,isDraft,isPrerelease 与 gh release download v0.5.0 --pattern SHA256SUMS --output - 交叉复核 15 个附件的 SHA-256，均匹配。完整版 ZIP 237786145 字节，0f4d4808d0d4feab59d0abf6d3c40a1c6283403ed3c1fca9089a8551ad9c525e。阅读版 ZIP 551264 字节，a39f334ea45d2d0b1d763f6f440441fdb6404e1e7510f9d66c202eb5fed8899b。用 gh workflow run windows-upgrade.yml -f previous=v0.4.1 触发本次真实升级演练。

## 2026-12-31 08:37 UTC · 公开更新验证

[52932231177](https://github.com/forever-zephyr/my_new_browser/actions/runs/52932231177) 任务 163877633902 实际使用 v0.4.1 自带助手升级至 v0.5.0。阅读版与完整版分别取到 515283 和 715139 字节的差分，摘要与发布记录相同。退出前旧版保持不变，更新后受管文件与整包一致，保留用户文件，重新启动通过。

v0.6.0-desktop.2 的静态截图 18316820067 显示自定义站点和单层书签分组。建议列表的系统蓝底和上方留白不足，调整为主题色、自绘分栏和 38 逻辑像素行高。

## 2026-12-31 08:41 UTC · 同机基准设计

运行 gh workflow run windows-compare.yml -f release=v0.5.0，输入为校验过的公开完整 ZIP、windows-2022 预安装 Chrome 与 ChromeDriver，使用 tests/windows_compare.py。5 轮交替先后顺序，隔离新配置，统一回环网页、400 个段落和脚本输入框。通过 Get-Process 比较同名进程的 PrivateMemorySize64、进程数及采样区间累计 CPU 时间差。每轮启动前要求不存在同名进程。输出 comparison.json、Sample 与 Summary 行（中位数、最小值、最大值）。

明确边界：Chrome 使用 WebDriver 的空标签，My Browser 使用原生新标签。首个文档毫秒数从发出导航到脚本成功设置输入框并回报服务器，不含应用启动，不能替代真人首次按键延迟。ChromeDriver 不计入 Chrome 进程。CPU 仅汇总采样前后进程数一致且差值非负的样本，进程更替仍可能影响结果。请求计数只覆盖本地测试站点。手动休眠与唤醒仅针对 My Browser，不推断 Chrome 的节能模式。本次结果不应推广到视频、大型站点或其他硬件。

## 2026-12-31 08:42 UTC · v0.6.0-desktop.2 失败记录

[52931957770](https://github.com/forever-zephyr/my_new_browser/actions/runs/52931957770) Linux、静态版、打包和 SDK 成功。完整版的窗口步骤六分钟超时。最后一条请求为第一次 /extension-ready，不能确定是窗口截图、界面操作还是应用本身停止响应。为跨进程读取标题、截图分别增加五秒和三十秒超时，并在扩展测试启用定时调用栈诊断。保留所有断言与总超时。

## 2026-12-31 08:48 UTC · 首页箭头复查

[52933498571](https://github.com/forever-zephyr/my_new_browser/actions/runs/52933498571) 阅读版任务 163881967699 执行 20 次双击与切换后，按钮模拟按下与释放未提交。超时时输入仍在、焦点离开输入框，地址栏为空且没有收到 HTTP 请求。无法据此认定历史上的崩溃已复现。改在按钮子类里按鼠标消息坐标判断落点，和 Enter 共用带标签编号的提交事件。增加拖出按钮释放时不得提交的反向断言。

同轮 CEF 任务 163881967780 完成扩展回归，验证自定义、书签分组和候选不预取。第二次标签拖回原位置的断言失败。拖动目的地原来依赖最后收到的 WM_MOUSEMOVE，在释放之前还可能有别的鼠标位置更新。修订为用 WM_LBUTTONUP 的坐标命中目标，悬停位置仅用于绘制。

## 2026-12-31 08:51 UTC · Android 系统 WebView

android/app/src/main/java/org/mybrowser/app/MainActivity.java 在标签列表增加单个后台页的休眠确认，仅允许已加载完成的 HTTP(S) 页面。切回时创建新实例，不能恢复页面内存或表单。系统内存不足时降低不可见渲染进程优先级的偏好默认关闭，明确确认后通过 setRendererPriorityPolicy 应用。onRenderProcessGone 清理不可复用的 WebView，保留上次成功观察的网址。tests/device.py 新增取消、确认、休眠标识、唤醒及切回空白页检查。计划由 Android 标签任务验证，不覆盖 Android Full 和 Compact，不模拟系统强杀或断电。

## 2026-12-31 08:56 UTC · 预发布验证

[52934508210](https://github.com/forever-zephyr/my_new_browser/actions/runs/52934508210) 在 6cc5ac7 五项成功，两档均通过首页搜索、释放位置、拖动、查找、会话、书签分组、常用网站和联想。静态截图 18316657842 的 local-suggestions.png 显示选中行、来源与文字分列。完整版也通过扩展、下载和退出取消。此前个别任务卡住没有确定统一原因，不能由单轮成功推断不存在偶发问题。

[52934644404](https://github.com/forever-zephyr/my_new_browser/actions/runs/52934644404) 在 2468f0f 成功编译 Android WebView 应用，并在 API 30 模拟器通过标签休眠取消、确认和唤醒检查。仍未验证物理设备及系统内存压力下的进程回收。下一步从正式标签验证所有压缩包与升级。

## 2026-12-31 09:03 UTC · 资源视图与站点保护

在 7e16d01 上实现 Shift+Esc。参考固定版本 [cef_task_manager.h](https://github.com/chromiumembedded/cef/blob/34573699afcaa0ef039de4fcd52ae1eff62fdd75/include/cef_task_manager.h)、[cef_types.h](https://github.com/chromiumembedded/cef/blob/34573699afcaa0ef039de4fcd52ae1eff62fdd75/include/internal/cef_types.h) 和 [观察器生命周期](https://github.com/chromiumembedded/cef/blob/34573699afcaa0ef039de4fcd52ae1eff62fdd75/libcef/browser/task_manager_impl.cc)。任务管理器构造时注册观察器，析构时解除。只在窗口打开时持有对象，按标签主任务读取内存和进程 CPU，阅读版只显示正文 UTF-8 大小。单个和批量手动休眠复用同一条件，排除保护来源。拟由 tests/windows_activity.py 先确认被保护的两个同源标签不重载，再解除保护并按原流程真实重载。对于跨进程表单和媒体使用状态，仍不能完整判断，暂不自动关闭。

## 2026-12-31 09:08 UTC · v0.6.0 首次发布未通过

[52935390009 首次尝试](https://github.com/forever-zephyr/my_new_browser/actions/runs/52935390009/attempts/1) 任务 163888295911 的扩展回归在第五次启动、准备检查移除之前超时。30 秒未见测试网页响应，进程仍在。启动记录显示已越过 CefInitialize，CDB 主线程采样停在 ntdll!RtlAcquireSRWLockExclusive，调用方位于无完整符号的 libcef。此处不能根据导出符号名推断具体模块、死锁来源或归因于扩展。随后独立执行的导航、下载、查找、会话和本地候选测试通过。其余平台成功。gh run rerun 52935390009 --failed 重试相同源码，不改变标签、断言和总超时。

## 2026-12-31 09:09 UTC · 资源数值复查

[52936113802](https://github.com/forever-zephyr/my_new_browser/actions/runs/52936113802) 两档站点保护操作通过，阅读版截图 18316818388 显示两个受保护的 1 KiB 文本页。但完整版截图 18318086599 的两项内存都显示 0 MiB。核对 libcef/browser/task_manager_impl.cc，GetMemoryFootprintUsage 未返回值时该版本实际填写 0。不能据此断言网页不占内存。改为由原有消息循环驱动对话框，避免嵌套模态循环阻塞 CEF 采样。未取得有效值时先显示采样中、5 秒后显示暂无数据。新增页面主任务内存必须大于零的断言。

## 2026-12-31 09:12 UTC · v0.6.0 发布

[52935390009 第二次尝试](https://github.com/forever-zephyr/my_new_browser/actions/runs/52935390009/attempts/2) 使用相同的 7e16d01 重跑后通过并生成 [正式发布](https://github.com/forever-zephyr/my_new_browser/releases/tag/v0.6.0)，包含 Windows 本地联想和查找截图。用 gh release view v0.6.0 --json url,assets,isDraft,isPrerelease 和 gh release download v0.6.0 --pattern SHA256SUMS --output - 复核，17 个附件摘要相同。Windows 完整版 ZIP 237815506 字节，SHA-256 dfe93bd585afd33b203a41a081b71d44ddc1e5c288133b29a1aa1bd925d05e3f。阅读版 ZIP 581239 字节，SHA-256 f30ab783a01391d726437bf630b81b8dbb0699a253ccb5dd0a18ef9efb187380。启动等待问题仍需继续复查。

## 2026-12-31 09:20 UTC · 资源读数、升级与按需加载

[52937289867](https://github.com/forever-zephyr/my_new_browser/actions/runs/52937289867) 的 Windows 2022 任务 163894491864 从 v0.5.0 自动升级至 v0.6.0，阅读版和完整版分别下载 545258、744500 字节的增量包，逐文件比对完整包、用户文件保留和重新启动通过。

[52937139664](https://github.com/forever-zephyr/my_new_browser/actions/runs/52937139664) 在 7902124 的五个任务均成功。任务 163894185582 记录实际 CEF 主任务 29 MiB。资源截图 18318875796 显示主任务 28 和 29 MiB。两种模式都验证开启保护后批量休眠跳过同源标签，移除保护后可重载。进程树内存与主任务读数不可直接相加比对。

根据第二轮 [同机对照](chrome-ux-review.md)，新增默认关闭的按需加载。只改变新开的后台链接，保留已加载的页面，保护站点仍正常打开。tests/windows_navigation.py 计划对同一个 no-store 链接验证默认中键会请求、开启模式后选中前没有第二次请求、选中后脚本才能回报。

## 2026-12-31 09:27 UTC · 初次导航时序

[52938610934](https://github.com/forever-zephyr/my_new_browser/actions/runs/52938610934) 的回环导航夹具请求列表为空，等待 /hold 超时，尚未触发新的按需加载用例。发现 ShowWindow 早于 startSession，外部能观察到主窗口时首个标签仍可能未初始化。尚不能确认是本次失败的唯一原因。将初始标签、地址和输入框的准备移到可见之前，在测试中断言第一次看到窗口时已有一个标签，输入和提交均被接受。补测两种 Windows 模式。

## 2026-12-31 09:35 UTC · 后台窗口可见性

[52939663786](https://github.com/forever-zephyr/my_new_browser/actions/runs/52939663786) 静态版通过，CEF 首次提交、重定向、图标与第一次中键成功，但开启延迟模式后第二次中键未增加标签。日志中首次可见 Chrome_WidgetWin_1 仅 1376870，第二次却同时出现 1638588 和 1376870，测试命中了前者。证明只检查选中索引和地址不够。增加后台窗口创建后、加载与切换时的隐藏校正，拦截后台页面抢焦点，资源窗口关闭后归还前台页面焦点。测试强制要求只有一个可见 Chromium 窗口，不通过选择特定窗口绕开。

## 2026-12-31 09:48 UTC · 分离导航与启动诊断

[52940764641](https://github.com/forever-zephyr/my_new_browser/actions/runs/52940764641) 在 a435aa3 上两次中键都只见一个 262750 前台窗口。第三个标签创建后没有额外请求，切换时也未收到第二个 /other 或脚本回报。任务 163906257830 同时在扩展第六次启动卡住，CefInitialize 后主线程在等 SRW 锁，不能仅凭调用栈判定锁的来源。

保留重复链接，另加不同目标的用例，分别等待选中、地址、请求、脚本和唯一可见窗口。扩展七次启动改用 MB_STARTUP_TRACE 记录宿主阶段和标签编号，保留日常 Chromium 日志级别。MB_CEF_TEST_LOG 仍可单独开启详细诊断。结果待 Windows Actions 验证。

## 2026-12-31 09:55 UTC · 两种目标导航通过

[52942483959](https://github.com/forever-zephyr/my_new_browser/actions/runs/52942483959) 在 5e99e9f 的 SDK 与 CEF 任务均通过。任务 163911996701 的 Windows ZIP 回归记录 7 次 MV3 启动，第三和第四个标签分别于 457937 和 461062 毫秒进入待加载状态，至 459015 和 462156 毫秒才创建前台实例。不同链接与重复链接各自新增一次请求和一次脚本回报，切换前后均只有一个可见网页窗口。取消退出后编辑器保留。一次通过未能确定先前偶发等待的根因。

新一轮将保护站点例外加入相同的中键导航测试，资源列表使用原生制表位，读数和标签都未变化时跳过重建。正式包加入资源截图。测试脚本和下一轮性能方案见 [Chrome 评审](chrome-ux-review.md)。

## 2026-12-31 10:00 UTC · 查找时打开资源窗口

复查 af461c9 的 inpage::keys 与 Client::OnPreKeyEvent，二者先处理了 Esc，导致焦点在查找框或页面时 Shift+Esc 也可能退出查找。分开判断修饰键，关闭资源窗口后恢复原来的查找框、地址栏或首页搜索焦点。计划在 Windows 2022 隔离桌面上用 tests/windows_activity.py 发送 Shift+Esc，核对查找框保留、焦点复原及普通 Esc 仍可关闭。该补丁在 v0.7.0 标签之后。

## 2026-12-31 10:09 UTC · v0.7.0 发布与升级

[52943556996](https://github.com/forever-zephyr/my_new_browser/actions/runs/52943556996) 对 af461c9 的八项任务全部通过，包括保护站点的后台导航、已解压 ZIP、Android 系统 WebView 模拟器和正式发布。用 gh release view v0.7.0 --json url,assets,isDraft,isPrerelease 与 gh release download v0.7.0 --pattern SHA256SUMS --output - 比对，18 个文件摘要与 GitHub 元数据一致，另有清单本身。[完整版 ZIP](https://github.com/forever-zephyr/my_new_browser/releases/download/v0.7.0/mybrowser-windows-cef-x64.zip) 为 237828826 字节，SHA-256 ad9039f24335ab8574af5bb8bacc4f57981d1adf6a83ed9b6873c3ac3b7cb511。静态阅读版 592402 字节，SHA-256 d12081cba42f0312f3db1ea2b1d18ab09007b7314741a4daea59a06d2156de2c。screen-cef 18321296370 中 resources.png 三列对齐，两行显示 23 MiB。

[52944756369](https://github.com/forever-zephyr/my_new_browser/actions/runs/52944756369) 通过 gh workflow run windows-upgrade.yml -f previous=v0.6.0 触发。任务 163919467556 两个版本分别下载 556421、757820 字节差分包，确认用户文件保留、升级后程序与完整包一致、可重新启动。

[52944223820](https://github.com/forever-zephyr/my_new_browser/actions/runs/52944223820) 验证 e6d2a5c 的两档 Windows 键盘事件和焦点恢复。此提交已进入 main，在 v0.7.0 下载包中仍可通过主菜单打开资源窗口。回归使用隔离桌面的模拟按键，未覆盖所有键盘布局。

[52944714082 首次尝试](https://github.com/forever-zephyr/my_new_browser/actions/runs/52944714082/attempts/1) 的第一组默认加载完成，第二次启动等待 /links-ready 超时，回环日志为空。尚未触发中键操作。保留失败结果，重跑整组，不合并两次的样本。

## 2026-12-31 10:20 UTC · 原生设置中心

仓库根目录基线 97c070f，工作树起初干净。复核旧设置分散在主菜单、历史、资源和更新命令中。启动时原逻辑会直接访问自定义首页。使用 Win32 资源对话框按需显示五个分区，将恢复会话之外的启动选择存入本地 activity.json，不更改同步格式，扩展与缩放命令归入二级菜单。

计划由 Windows 2022 Actions 在两种 ZIP 上执行 python -u tests/windows_preferences.py <解压目录> cef 或 static，验证无效地址拒绝、各分区的读写、拒绝更新、关闭历史、切换窗口和连续三次启动。测试只访问随机端口的回环服务，检查本地启动零请求和首页启动一次请求。测试前后使用临时目录，保留 preferences.png 供界面复核。

## 2026-12-31 10:26 UTC · 临时标签设计与验证范围

基线 30d102b，设置测试 [52946954227](https://github.com/forever-zephyr/my_new_browser/actions/runs/52946954227) 静态阅读版任务 163927004963 成功，复核 screen-static 18321169246 中的 preferences.png，CEF 仍在运行。直接阅读固定版本 CEF 的 [RequestContext](https://github.com/chromiumembedded/cef/blob/34573699afcaa0ef039de4fcd52ae1eff62fdd75/include/cef_request_context.h)、[缓存设置](https://github.com/chromiumembedded/cef/blob/34573699afcaa0ef039de4fcd52ae1eff62fdd75/include/internal/cef_types.h) 与 [实现](https://github.com/chromiumembedded/cef/blob/34573699afcaa0ef039de4fcd52ae1eff62fdd75/libcef/browser/request_context_impl.cc)。空 cache_path 提供内存上下文，安装级数据仍可写到 root_cache_path。不同上下文不会共用渲染进程。选择与普通页面共用宿主、独立创建临时上下文，不把名称或网址传给宿主历史、最近关闭列表及会话文件。

计划通过 Windows Actions 执行 python -u tests/windows_temporary.py <CEF 解压目录>，用随机端口回环页写测试标记，检查普通与临时 Cookie 和 localStorage 互相独立、临时中键子页和 Ctrl+T 共享、最后一个临时标签关闭后新会话为空，并检查 activity.json 的顺序和选择索引。未声称能消除操作系统、站点、网络或人工下载留下的记录。

10:26 UTC 补记，52946954227 的 Windows 完整版任务 163927005139 也已成功。设置窗口五个分区、无效输入、取消自动更新、三次启动与回环首页请求均通过。

## 2026-12-31 10:33 UTC · 当前来源权限

在 c99b633 上复核固定 [CEF 请求接口](https://github.com/chromiumembedded/cef/blob/34573699afcaa0ef039de4fcd52ae1eff62fdd75/include/cef_request_context.h) 和 [实现](https://github.com/chromiumembedded/cef/blob/34573699afcaa0ef039de4fcd52ae1eff62fdd75/libcef/browser/request_context_impl.cc)，对照 Chromium [权限注册表](https://github.com/chromium/chromium/blob/f9bafaff6cd140ac12949071a417ed464f9808c5/components/content_settings/core/browser/content_settings_registry.cc) 与 [来源匹配](https://github.com/chromium/chromium/blob/f9bafaff6cd140ac12949071a417ed464f9808c5/components/content_settings/core/browser/host_content_settings_map.cc)。通知按请求源，摄像头与麦克风按顶层来源，均支持阻止和恢复默认。本次只处理当前已加载、已确认来源的 HTTPS 或回环页。设置前复查标签 ID、来源和 CEF 上下文，两个 URL 均显式传入同一来源，避免意外更改全局默认。

计划从打包目录运行 python -u tests/windows_permissions.py <CEF 解压目录>，用两个回环端口和两次启动比较三项状态及真实 Notification.permission 的改变。此测试不会访问麦克风或摄像头，不验证硬件可用性。

10:33 UTC 补记，[52947903152](https://github.com/forever-zephyr/my_new_browser/actions/runs/52947903152) 五个任务通过，完整版 163930130676 通过临时标签存储隔离、同源后台打开、全部关闭后新建、重新打开与会话文件过滤验证。

## 2026-12-31 10:41 UTC · 权限读写结果

[52948768837](https://github.com/forever-zephyr/my_new_browser/actions/runs/52948768837) 在 6c61462 的 Windows 2022 任务 163933049993 完成网站权限测试。端口 51705 的网页回报从 default 改为 denied，端口 51706 仍为 default。重启后 51705 仍回报 denied，恢复默认后变回 default。三个权限的 CEF 状态和按钮均通过断言，未请求录音、录像或真实通知。临时会话的新窗口提示及额外扩展脚本、临时权限与普通页面隔离用例留给正式任务复核。

## 2026-12-31 10:43 UTC · 启动稳定性

从 a5c5923 的发布构建开始另设 Windows 2022 手动任务 .github/workflows/windows-stability.yml。针对先前 52944714082 中本地首页可见但首个网页未到达的问题，不能只重复原来的空窗启动。计划用 gh workflow run windows-stability.yml -f release=v0.8.0 下载公开 ZIP，比对 GitHub 摘要与包内版本。tests/windows_stability.py 按轮交替运行全新解压目录、复用配置手动导航、复用配置自动打开首页三种场景，各十次。每次使用不同的回环路径，要求真实输入框脚本回报与正常退出，记录从创建进程到主窗口、HTTP、脚本的时间。MB_STARTUP_TRACE 只输出宿主阶段，不输出地址。失败保留阶段与诊断，任何一轮失败都使任务失败。结果存于 startup-results 中的 stability.json，不上传 Chromium 配置或转储。

## 2026-12-31 10:47 UTC · 扩展兼容性与密码管理评估

基线 17c879b。对照固定 Chromium 150 [密码管理偏好定义](https://github.com/chromium/chromium/blob/f9bafaff6cd140ac12949071a417ed464f9808c5/components/password_manager/core/common/password_manager_pref_names.h)、[浏览器客户端](https://github.com/chromium/chromium/blob/f9bafaff6cd140ac12949071a417ed464f9808c5/chrome/browser/password_manager/chrome_password_manager_client.cc) 和 [CEF 偏好接口](https://github.com/chromiumembedded/cef/blob/34573699afcaa0ef039de4fcd52ae1eff62fdd75/include/cef_preference.h)。保存提示与自动登录分开，关闭保存提示不会清除旧密码，也不能保证关闭填充。实际保存界面还受 Chromium 的资料类型、存储服务、策略和页面条件影响。

当前选择复用普通配置中的内核布尔偏好，按类型及 CanSetPreference 检查是否可改。临时标签和阅读版不提供这些开关。浏览器壳不收集、显示或导出网页密码，不把密码加入便携 JSON 或 WebDAV。暂不实现独立密码库，跨机迁移、登录填充与真实保存提示均未验证。计划由 tests/windows_preferences.py 在隔离的新配置中切换两项偏好、重启复核并还原，不提交或读取登录资料。扩展测试用本地夹具声明 storage，经用户界面重新批准，使用弹窗向 service worker 发消息，由后者写入固定示例值，弹窗读回并报告。

## 2026-12-31 10:51 UTC · 临时标签关闭后的导航

[52949877403 第一次尝试](https://github.com/forever-zephyr/my_new_browser/actions/runs/52949877403/attempts/1) 的 CEF 任务 163936804973 已确认普通配置的 MV3 内容脚本未在临时标签执行。权限测试的 /fixture?run=0 至 5 和对应的脚本回报成功。退出临时标签后，等待第 7 次脚本回报超时，未观察到 /fixture?run=6 请求。归档 18324042156 的权限截图中三个来源权限显示已阻止。使用同一提交重跑失败任务以保留可比性。

静态复核发现 showPage 先变更标题，再更新地址栏和网页窗口。测试只等标题变化，可能在地址栏尚未准备好时写入。尚不能据此确认根因。后续调整标题更新顺序，单独等待剩余标签数量、原地址恢复、输入回读、文档请求和脚本回报。失败时仅记录临时回环夹具请求及不含网址的宿主阶段。

## 2026-12-31 11:00 UTC · 两次独立等待与旧版本基线

[52949877403 第二次尝试](https://github.com/forever-zephyr/my_new_browser/actions/runs/52949877403/attempts/2) 的任务 163940075292 完成了全部七次权限导航和隔离断言，但 tests/windows.py 在本地标签点击主页后没有第二次 /index.html，请求只到达首个网页。v0.8.0 未发布，保留原标签。

[52950711292](https://github.com/forever-zephyr/my_new_browser/actions/runs/52950711292) 在 4149d1c 的任务 163939527699 通过登录偏好持久化、普通与临时存储和网站权限隔离。tests/windows_extensions.py 在第二次启动、批准 storage 之前就停止响应。宿主阶段为 created tab=1，30 秒无网页回报。CDB 的 CrBrowserMain、Chrome_IOThread、StackSamplingProfiler 和 HangWatcher 等多条线程停在 RtlAcquireSRWLockExclusive，调用方偏移相同。没有足够符号判断锁归属。此时尚未执行工作线程与消息测试。

[对照 52951996474](https://github.com/forever-zephyr/my_new_browser/actions/runs/52951996474) 用 gh workflow run windows-stability.yml -f release=v0.7.0 在 Windows 2022 校验旧 ZIP 摘要并执行 30 次启动，任务 163943686314 全部成功。[原始样本](windows-52951996474.json) 来自 startup-results 18323454239。全新解压目录、复用目录和自动首页各十次，从创建进程到本地输入框脚本回报中位数分别为 4406.5、953 和 961 毫秒。全新目录仍可能有系统缓存，该测试没有安装扩展，也没有连续开关多个网页，不能排除先前的偶发等待。

查阅 Chromium 150 的 [本地构建采样比例](https://github.com/chromium/chromium/blob/f9bafaff6cd140ac12949071a417ed464f9808c5/chrome/common/profiler/thread_profiler_platform_configuration.cc)、[启动逻辑](https://github.com/chromium/chromium/blob/f9bafaff6cd140ac12949071a417ed464f9808c5/chrome/common/profiler/thread_profiler_configuration.cc) 与 [开关定义](https://github.com/chromium/chromium/blob/f9bafaff6cd140ac12949071a417ed464f9808c5/chrome/common/chrome_switches.cc)。本地构建默认启用栈采样，宿主不消费这些性能指标。候选包请求 disable-stack-profiler，保留沙箱、站点隔离和挂起检测。只作减少诊断开销的实验，不能认定采样器导致卡住。新增不含 URL 的主框架阶段和失败时的线程采样。以 .stress 结尾的 CEF 候选标签在原有完整回归外先用同一 ZIP 运行上述 30 次启动，两项均要求成功。

## 2026-12-31 11:12 UTC · 候选包启动与扩展

[52952776098](https://github.com/forever-zephyr/my_new_browser/actions/runs/52952776098) 在 8c1cdee 的 CEF 任务 163946422340 通过全部启动和界面用例。[30 次样本](windows-52952776098.json) 来自 startup-results 18324837299，三组启动至脚本中位数为 4859、898.5、890.5 毫秒。与 v0.7.0 使用不同机器，不能据此断言有提速或卡住已经根治。权限页回到普通标签后的地址和请求通过。登录偏好重启后读回成功，普通 MV3 内容脚本未注入临时标签，弹窗与 service worker 的往返消息和 storage.local 写入读回均通过。未测试商店、真实网站密码、硬件设备权限或全部扩展 API。

## 2026-12-31 11:17 UTC · Windows Compact 运行资源

基线 9d893e1，保留 Windows 完整版的全部语言。新增独立 Compact ZIP，ci/bundle.py 仅筛除 locales 目录中三种指定语言以外的 .pak，保留字体与国际化数据、V8 快照、软件绘制、沙箱、MV3 和许可文件。两包使用同一个 stage 和相同的 ZIP 压缩级别。内核 DLL 未重新编译，无内存优化承诺。

计划在 Windows 2022 执行 ./ci/windows.ps1 cef compact，以 tests/windows_compact.py 核对所有包内文件摘要和两版差异，检查解压前后字节数。两个隔离目录分别执行 tests/windows.py 与 tests/windows_search.py，另运行 tests/cef_files.ps1 和 tests/windows_update.py compact。首次发布没有同档旧包，之后只从同档升级。源码 SDK、Docker Hub 与原完整版更新路径不变。

## 2026-12-31 11:22 UTC · 设置页与临时标签的界面复查

[52954279858](https://github.com/forever-zephyr/my_new_browser/actions/runs/52954279858) 的 Windows 完整版任务 163951415263 与阅读版 163951415247 已成功。查看 screen-cef 18326555125 里的 performance.png、login-preferences.png 和 temporary.png。性能页两项开关和说明可见，隐私页两项偏好并排，空白标签下的网站权限禁用。临时标签有文字标识、紫色横线和下载提示。静态阅读版 screen-static 18324373740 的 new-tab.png 中，搜索框和快捷按钮无遮挡。仅复核 Actions 默认尺寸，没有实测高 DPI、多屏或物理键盘。

## 2026-12-31 11:27 UTC · Compact 差异与下载回归

[52954921112](https://github.com/forever-zephyr/my_new_browser/actions/runs/52954921112) 的 Windows 2022 任务 163953523388 在 28c9fe6 上核对 228 个语言资源文件与保留的 3 个文件。ZIP 从 237842763 减到 223487326 字节，解压从 544661462 减到 493172391 字节。相同文件除启动说明及构建清单外逐一核对内容。Compact ZIP 从独立目录验证 V8、导航、点击搜索框、连续双击、文件权限、损坏包、锁定回滚和更新成功。完整版 [30 次启动](windows-52954921112.json) 也通过，artifact 18325537735，三组中位数 4023.5、688 和 680 毫秒。

完整版在随后 tests/windows_downloads.py 第 45 行超时，25 秒内没有等到首页请求，还没开始下载测试。该轮工作流失败，未发布。前面的七次扩展重启、后面的登录与临时权限用例成功。当前证据不足以区分启动卡住和进程退出，不能认为关闭采样就已解决问题。补充实际进程、阶段记录与失败时诊断，保持相同的 25 秒和所有下载断言，沿用前面测试的同一个用户目录。

## 2026-12-31 11:30 UTC · 正式版验收计划

v0.8.0 标签未发布，v0.9 使用候选标签验证。计划在 28c9fe6 的运行程序基础上以 v1.0.0 统一发布。正式版也必须通过 30 次启动、Compact 两份解压目录、原有全部 Windows、Linux、Android 和发布归档检查。首次 Compact 不生成差分包。下载脚本保留原断言和超时时间，追加失败诊断。发布后需复验 v0.7.0 到新版的公开升级、正式 ZIP 的五轮域名对照与同站复用对照，并核对 SHA256SUMS。

## 2026-12-31 11:32 UTC · 发布后检查入口

正式构建 [52956573624](https://github.com/forever-zephyr/my_new_browser/actions/runs/52956573624) 使用 2214168。额外在 main 的手动工作流中允许选择 Compact 复测 30 次启动，检查下载摘要和 BUILDINFO.json 中的版本、发行类型。升级复验同时下载 SHA256SUMS，比对该文件与 GitHub 提供的摘要，要求清单与附件一一对应，再对 Windows 各独立 ZIP 重新计算摘要。其他平台的内容由正式任务检查，手动任务只比对这些附件的元数据。计划 gh workflow run windows-stability.yml -f release=v1.0.0 -f edition=compact 与 gh workflow run windows-upgrade.yml -f previous=v0.7.0。

## 2026-12-31 11:46 UTC · 搜索回归超时与启动顺序修正

[52956573624](https://github.com/forever-zephyr/my_new_browser/actions/runs/52956573624) Windows 任务 163959064452 在 11:33:31 UTC 完成 Compact 两次 V8 回报和标签、书签、沙箱权限测试。三次点击首页搜索框后焦点正确，输入法组合期间回车保留草稿。最后可见记录为 11:33:35 的 Submit a UTF-8 search，未打印目标地址，六分钟后 CI 结束该步骤。完整版后续界面通过，但 30 次启动被跳过，v1.0.0 没有发布。其他平台均成功。该日志无法判断是浏览器挂起还是跨进程调用卡住，未观察到进程崩溃证据。

纠正此前关于采样开关的推断。[Chromium 启动代码](https://github.com/chromium/chromium/blob/f9bafaff6cd140ac12949071a417ed464f9808c5/content/app/content_main_runner_impl.cc) 第 826 行创建线程池，随后第 895 行才进入 BasicStartupComplete。[ChromeMainDelegate](https://github.com/chromium/chromium/blob/f9bafaff6cd140ac12949071a417ed464f9808c5/chrome/app/chrome_main_delegate.cc) 在 CreateThreadPool 中已启动主线程采样器，而 [CEF](https://github.com/chromiumembedded/cef/blob/34573699afcaa0ef039de4fcd52ae1eff62fdd75/libcef/common/chrome/chrome_main_delegate_cef.cc) 到 BasicStartupComplete 才调用 OnBeforeCommandLineProcessing。此前开关对最初的主线程采样来得太晚，移除它。未将早期超时归因于采样。

计划以 v1.0.1 复测。tests/windows_search.py 与 tests/windows.py 改用五秒有界的 SendMessageTimeoutW，超时立即判失败并抓取本次线程与导航阶段。正式 ZIP 的三组启动扩为四组，保留原有 30 次，另外十次在本地首页搜索框点击、输入回环网址、按回车，要求目标文档、输入框脚本各回报一次且正常退出。完整中文搜索、20 次双击、丢弃按下后移出按钮的操作仍分别测试。

## 2026-12-31 11:58 UTC · v1.0.1 首次尝试

[首次尝试 52958835554](https://github.com/forever-zephyr/my_new_browser/actions/runs/52958835554/attempts/1) 在 6f80da8 的任务 163966536849 通过四组各十次启动。[原始样本](windows-52958835554-attempt1.json) 来自 18327996091。全新解压、复用目录、自动首页和搜索框回车的进程启动至脚本回报中位数为 4172、1304.5、1281 和 1304.5 毫秒。两个 Chromium ZIP 均通过中文搜索 URL 检查、连续双击二十次、草稿恢复和箭头导航。完整版还通过 MV3、并发下载、登录偏好等测试。

在权限测试的重启阶段，任务没有收到 /fixture?run=3 文档，进程没有报告退出。启动阶段最后一行是 768625 create foreground tab=1，未到 created。该故障在准备网页时出现，尚未执行本轮权限检查。记录原样保留，gh run rerun 52958835554 --failed 重新验证相同提交。无论重跑结果如何，不能据此认定所有机器上的偶发启动等待已解决。

## 2026-12-31 12:15 UTC · 重复等待与堆采样范围

[第二次尝试](https://github.com/forever-zephyr/my_new_browser/actions/runs/52958835554/attempts/2) 任务 163971767377 通过 Compact 及完整版界面回归，但 [启动样本](windows-52958835554-attempt2.json)（18328665770）仅 37/40。第 1、32、35 次分别为全新解压、搜索、自动首页。进程未退出，30 秒没有到达 created 和回环文档。三次 CDB 的 CrBrowserMain 栈均在 RtlAcquireSRWLockExclusive，libcef 相对最近导出的偏移为 0x262c3ca、0x2622a19、0x279f590，其他线程也有类似栈。SDK 使用 symbol_level=0，不能据导出名判断锁的归属。v1.0.1 不发布。

按 ci/source-sdk.json 的 Chromium 版本核对 [堆采样参数](https://github.com/chromium/chromium/blob/f9bafaff6cd140ac12949071a417ed464f9808c5/components/heap_profiling/in_process/heap_profiler_parameters.cc) 和 [启用条件](https://github.com/chromium/chromium/blob/f9bafaff6cd140ac12949071a417ed464f9808c5/components/heap_profiling/in_process/heap_profiler_controller.cc)。HeapProfilerReporting 默认可用，UNKNOWN 与稳定桌面渠道默认取 1% 而非非稳定渠道的 50%。不等同于主线程栈采样。基于 6f80da8 移除宿主不消费的堆采样报告，保留既有功能列表与可选的同站复用。没有证据说明采样是根因。tests/windows_startup.py 出现超时时仅打印能读取的子进程数量及是否有采样参数，不留原始命令行。计划以 CEF .stress 标签执行原来的 40 次和独立界面测试，不放宽时限或修改沙箱。

## 2026-12-31 12:27 UTC · 退出时出现同一等待

[52962876261](https://github.com/forever-zephyr/my_new_browser/actions/runs/52962876261) 使用 16c2b95，Windows 任务 163979901137。Compact、完整界面与全部 40 个文档和脚本回报通过，第 18 次复用配置收到脚本后退出超时，39/40 正常退出。[样本](windows-52962876261.json) 来自 18328583531，将超时字符串中的临时工作路径改成退出时限，后续由 tests/windows_stability.py 在输出时处理。5 个可读子进程均未发现堆采样参数，CDB 主线程仍停在同一组 libcef 偏移。关闭堆采样无法避免该等待。

计划 gh workflow run windows-frame.yml，在 Ubuntu 24.04 Actions 下载校验过的本项目 v0.7.0 包。scripts/analysis/desktop-parity/frame_hints.py 用 Python 3 标准库读取同一自编内核的导出和 x64 函数范围，利用系统 objdump 只打印上述栈帧及邻近代码引用的构建期字符串，尝试找回模块线索。邻近字符串仅用于查源码，不作为函数名称或归因证据。无个人配置、用户数据或运行时内存输入。

## 2027-01-01 02:11 UTC · v1.0.2 正式验收

基线 0634516，Windows 采用[通过四十次启动测试的新 SDK](engine.md)，[原始样本](windows-52965325331.json)。计划正式标签 v1.0.2 重新执行全部平台发布检查，并用下载后的正式包复验升级、Compact 启动、单域名和独立站点、延迟加载、同站复用。未调整早期失败的超时或跳过用例。主机版本和网页条件仍有差异，以每次实测的同机对照为准。

## 2027-01-01 02:24 UTC · v1.0.2 正式发布

[53074114375](https://github.com/forever-zephyr/my_new_browser/actions/runs/53074114375) 对 2c5969a 的八项发布任务通过。[正式版](https://github.com/forever-zephyr/my_new_browser/releases/tag/v1.0.2) 有 24 个附件。gh release view v1.0.2 --json url,assets,isDraft,isPrerelease 和 gh release download v1.0.2 --pattern SHA256SUMS --output - 的 23 项摘要匹配，另有清单本身。Windows 任务 164348395495 测试了升级损坏拒绝、锁定回滚及成功替换，核对两包中每一项内容。两档均通过两次 JavaScript 导航、搜索框焦点、中文搜索目标、草稿恢复及 20 次双击。完整版还验证 MV3、下载、网站保护、退出取消、登录偏好和临时权限。

| Windows x64 ZIP | 下载字节 | 解压字节 | SHA-256 |
|---|---:|---:|---|
| 完整版 | 236968921 | 543111294 | b293dc1952f437fed81d96ec057a86c87758230ce359a5242be1be0e29b8c763 |
| Compact | 222613488 | 491622223 | ee500583e6c7dd078f3a7b65e827e3a54e2fcfbc5fa69ef94ff1bba654d0db93 |

内核语言资源文件 228 → 3。除分档说明和清单外，只移除非目标翻译。压缩包小 14355433 字节（约 6.1%），解压小 51489071 字节（49.1 MiB）。[发布前启动验收](windows-53074114375.json) 来自 18374259712。四组各十次通过，启动到脚本回报中位数为全新解压 4835.5、已有目录 609、自动首页 562.5、搜索框 625 毫秒。该测试在解压结束后开始计时。Android 为系统 WebView 版，未配置长期签名，临时预览签名，另有独立自带 Chromium 的预览包。Linux 包含纯静态 musl 和常规 glibc CLI。

发布后在 main 执行 gh workflow run windows-upgrade.yml -f previous=v0.7.0、gh workflow run windows-stability.yml -f release=v1.0.2 -f edition=compact 和 edition=cef，以及 gh workflow run windows-compare.yml -f release=v1.0.2 -f workload=domain，另外三个场景为 cross、reuse 和 background。

## 2027-01-01 02:28 UTC · 公开包启动和升级

[升级任务 53075357412](https://github.com/forever-zephyr/my_new_browser/actions/runs/53075357412/job/164352315138) 复核 SHA256SUMS、GitHub 的 23 个摘要，并从下载内容重新计算三份独立 Windows ZIP 的 SHA-256。v0.7.0 的阅读版和完整版分别下载 568218 和 196620577 字节的差分包，退出后升级、逐文件比对 v1.0.2 清单、保留测试数据及清单外文件、重启均通过。Compact 首次提供，没有旧版差分路径。未用真实个人配置。

| 下载后复验 | 全新解压 | 复用目录 | 自动首页 | 首页点击、输入和回车 | 样本 |
|---|---:|---:|---:|---:|---|
| [Compact](https://github.com/forever-zephyr/my_new_browser/actions/runs/53075370066) | 3867 | 617.5 | 578 | 625 | [18376040914](windows-53075370066.json) |
| [完整版](https://github.com/forever-zephyr/my_new_browser/actions/runs/53075383195) | 4023.5 | 360 | 344 | 375 | [18375183874](windows-53075383195.json) |

单位为从创建进程到测试网页脚本回报的毫秒数，每组十次取中位数。80 次全部完成且正常退出。两个任务使用不同的 Windows 2022 托管机，无法据此比较两个安装包的速度。真实中文输入法、高 DPI 与用户机器的故障仍需单独验证。

复看正式版截图 18375970285。new-tab.png 中搜索框、三个入口和自定义按钮完整。performance.png 的两个选项可见，截图在测试勾选复用后取得，新配置默认仍关闭。resources.png 的两行受保护任务显示 23、24 MiB，临时页 temporary.png 有横线、标题标识与下载保留提示。

## 2027-01-01 02:53 UTC · Windows 下一轮优化基线

项目根目录，main 9fb4713，开始时 git status -sb 与 origin/main 一致。阅读 src/win32/main.cpp、preferences.inl、tests/windows_compare.py 与 release.yml。当前网页以 900×500 创建，随后再次布局。后台网页加载回调每次遍历全部标签。计划保持同一 Chromium SDK 与默认站点隔离，先修正尺寸和事件范围，为多站阅读提供用户确认的近期保留操作。设置同步检查浅深色主题。将 v1.0.2 公开 ZIP 与候选版在同一 Windows 2022 机器交替运行，分开记录十站已加载和用户操作后的数字。尚无新结果。

### 2027-01-01 02:58 UTC · 设置中心

892dcab 的 [Windows 候选任务](https://github.com/forever-zephyr/my_new_browser/actions/runs/53078805083) 已通过 SDK 取用与宿主编译，集成测试未完成。复看 v1.0.2 产物 18375970285 的 performance.png。选择项有圆角底色，但其余按钮使用灰色系统控件。继续保留原生的单选、复选、按键与命令处理，仅在设置打开期间重绘。计划在静态阅读版与 CEF 版运行 tests/windows_preferences.py，检查主题文件、原生选中状态、页签切换、休眠入口、重启后回读。tests/window_capture.ps1 将核验明暗两套侧栏和内容区颜色。高对比度模式回退到系统控件配色，尚未实机测试。

### 2027-01-01 03:04 UTC · 首次截图与混合场景

[621bcbd](https://github.com/forever-zephyr/my_new_browser/actions/runs/53079097173) 的静态阅读版通过，产物 18377515796。查看 preferences.png 和 settings-night.png，侧栏、按钮和深浅色正确，但焦点线框过宽，网址编辑框仍有系统凹边。调整焦点提示和输入框内边距。新增 tests/windows_recent.py，临时启动两个回环 HTTP 服务器，恢复六个页面，其中一个固定、一个按来源保护。CEF 版另开临时标签。重访 4、2、3 后取消一次再确认，检查只有 5 重载且临时页不写入会话。待两种构建运行。额外拆分 OnAfterCreated 的焦点处理，避免重复调用整窗布局，保留恢复会话写入。

### 2027-01-01 03:09 UTC · 候选版对照与主题验收

53078805083 的两组五轮对照成功，完整数字见 [评审](chrome-ux-review.md) 和 [原始样本](windows-53078805083.json)。53079097173 的五个执行任务均成功。CEF 任务 164364440286 验证两种包各 20 次搜索框双击、扩展脚本和消息、分页加载、下载、登录偏好及权限。复看 screen-cef 18376234026 的 performance.png，性能页按钮可见，选项整行虚线框在后续 d89e6f5 中修改。

### 2027-01-01 03:14 UTC · 发布前验收

[d89e6f5](https://github.com/forever-zephyr/my_new_browser/actions/runs/53079886395) 五项任务均通过。164366972610、164366972607 的日志均有 Verified selective sleep，固定页和受保护来源未重载，临时网页未写入会话，只有第六个普通网页重新请求。CEF 和 Compact 的搜索输入均通过 20 次双击及草稿恢复。MV3 消息和存储、后台链接、取消退出与编辑器保留、下载暂停恢复和内容核验、地址栏选择、主题与临时权限均通过。复查 18376743255 两张阅读版设置截图，网址文字居中、侧栏圆角焦点和深色选项背景正确。计划推送 v1.1.0 并复测公开附件、升级和稳定性。

### 2027-01-01 03:26 UTC · v1.1.0 正式包

[53080811799](https://github.com/forever-zephyr/my_new_browser/actions/runs/53080811799) 基于 b054352，八项必需任务成功，候选专用对照按设计跳过。已用 gh release view v1.1.0 核实 [正式发布](https://github.com/forever-zephyr/my_new_browser/releases/tag/v1.1.0) 并非预发布或草稿。CEF 任务 164369971834 验证完整版与 Compact 仅语言资源差异，ZIP 为 236974642 和 222619208 字节，解压后分别 543123388 和 491634317 字节。静态阅读版 ZIP 为 605418 字节。两个 Chromium 包各 20 次搜索框双击、草稿恢复和新建八个空标签通过。新增首页请求为零。

[发布前 40 次启动](windows-53080811799.json) 来自 startup-results 18377532967。全新解压、复用、自动首页、搜索框提交各十次，进程启动到脚本回报中位数为 4086.5、594、554.5、609 毫秒。保留全部阶段时间以区分窗口可见和网页可用。正式的六项公开包复核已由 gh workflow run 启动，包括 windows-compare.yml 的 versions、cross、domain，windows-stability.yml 的 cef、compact 及 windows-upgrade.yml 的 previous=v1.0.2。

### 2027-01-01 03:29 UTC · 公开包与三种增量更新

[53081952165](https://github.com/forever-zephyr/my_new_browser/actions/runs/53081952165) 任务 164373546429 完成 tests/windows_release_upgrade.py。SHA256SUMS 中的 25 项与 GitHub 附件摘要一致，三个实际下载的 ZIP 校验通过。运行 v1.0.2 的更新器，分别验证下载暂存的补丁和退出后安装，逐项比对正式清单、测试配置与清单外文件，三个版本重启均成功。

| Windows x64 | 完整 ZIP SHA-256 | 增量包字节 |
|---|---|---:|
| Compact | 4a16ea03dbb4f8edcc13f1fb116351a321bfa9aa1627b8e690d01c6c6a1b7fb0 | 773977 |
| CEF | 366aec5e846de2b9ed7ef28b32b39bc799f3af7adf516ee28d899f2bc68d87f1 | 777452 |
| 静态阅读 | ab6ece44da170ce5febdb4716153058ce7b45b854469eaa2ebf7e47ff5855ff3 | 569376 |

复核正式 screen-cef 18378037495 的 preferences.png、settings-night.png、performance.png，输入框内文字、浅深色侧栏、选中项及三种资源操作均完整。性能截图在测试打开同站复用后取得，此选项和后台按需加载仍默认关闭。未测试系统高对比度、大字号、不同缩放比例或真实中文输入法。

### 2027-01-01 03:29 UTC · 下载后运行 80 次

从 Release 下载并核对 GitHub SHA-256 后运行 tests/windows_stability.py。每个单元格是 10 次从创建进程到脚本回报的中位数，单位毫秒，均正常退出。两组使用不同托管机，不能据此比较两种包的速度。

| Windows 2022 任务与样本 | 全新解压 | 复用目录 | 自动首页 | 点击搜索后回车 |
|---|---:|---:|---:|---:|
| [Compact 53081962006](https://github.com/forever-zephyr/my_new_browser/actions/runs/53081962006) · [18378930510](windows-53081962006.json) | 3953 | 453 | 422 | 461 |
| [完整版 53081975313](https://github.com/forever-zephyr/my_new_browser/actions/runs/53081975313) · [18377693107](windows-53081975313.json) | 4117.5 | 609.5 | 563 | 609 |

这批自动化没有复现点击搜索框崩溃。测试对话框使用程序消息，导航使用本地 HTTP，没有覆盖用户设备、所有输入法或公网延迟。
