# Windows 性能与交互迭代

## 2027-01-01 05:26 UTC · 计划与基线

项目根目录，git fetch origin main、git status -sb 与 git branch -vv 确认 d0bc4af 工作树干净，gh release view 最新为 v1.2.0，Windows CEF ZIP SHA-256 5c0f26012ee02b57a5d2e0609a76cb5f17c5916143a962fbf21f8070043b595f。建立 development/desktop-1.3 和 integration/1.3。开发候选先在 Actions 分项验证，首次合入 integration 后执行全平台、Windows 重启和性能验证，只有通过的集成版本可合入 main。正式标签再完整构建及复测。沿用 ci/source-sdk.json 的 CEF 150.0.26 与 Chromium 150.0.7871.323，不调整沙箱、进程隔离或系统保护。代码本地仅阅读编辑，测试限 GitHub 托管机。

阅读 [v1.2.0 报告](desktop-transfer.md)、[资源对照](chrome-ux-review.md)、src/win32/{main.cpp,cef_files.cpp,tab_actions.inl,toolbar.inl,extensions.cpp} 与 tests/windows_{stability,compare,recent}.py。旧报告新解压到脚本约 3.85 秒、复用约 0.5 秒。旧启动记录从文件授权完成后开始，无法把进程启动前段与宿主工作区分。旧版十站全开约 508 MiB。研究方向为测量创建窗口、启动器与内核开销、减小内存、可配置自动休眠、优化原生标签和地址栏、支持扩展选项页。新旧版基准对照需在同一作业内交替运行。

用 Tavily 检索 CEF OnMediaAccessChange 与 MV3 options_ui，核对 [锁定版 CEF 回调](https://github.com/chromiumembedded/cef/blob/34573699afcaa0ef039de4fcd52ae1eff62fdd75/include/cef_display_handler.h) 和 [Chrome 选项页](https://developer.chrome.com/docs/extensions/develop/ui/options-page)。媒体源访问回调不能证明一般音视频播放状态。选项页允许 options_ui.page 和 options_page，宿主可在独立窗口显示本地文件。尚待验证。

## 2027-01-01 05:32 UTC · 实验一

Tavily 查阅 V8 optimize_for_size 并由固定版 Chromium DEPS 定位 [V8 定义](https://github.com/v8/v8/blob/d9b4f81cb6f4941a85d31b20f9646eb64a45e604/src/flags/flag-definitions.h) 和 [CEF 设置](https://github.com/chromiumembedded/cef/blob/34573699afcaa0ef039de4fcd52ae1eff62fdd75/include/internal/cef_types.h)。候选 v1.3.0-cef.1.opt 尝试 --optimize-for-size，保留 JIT。增加启动阶段测量，移除首次选中标签前重复的空布局。tests/windows_compare.ps1 固定 v1.2.0 摘要。取五轮十站、保留最近三页与延迟数据，收益不明确则移除实验参数。

## 2027-01-01 05:39 UTC · 自动休眠

[53095183354](https://github.com/forever-zephyr/my_new_browser/actions/runs/53095183354) 在测 7761a8e，后续开发先恢复默认 V8 参数。src/win32/idle_sleep.inl 以离开标签的时刻计时，一个窗口计时器，仅在开启并有最近三页以外的后台页时运行。支持关闭、1、10、30、60 分钟，默认关闭。跳过未访问、临时、固定、受保护、加载中、地址编辑、下载中的页面。CEF 另外跳过检测到可编辑字段键盘输入、非 GET 导航、采集音视频源的页面，收到离开确认则取消自动关闭。不能完全识别播放和未保存状态。tests/windows_recent.py 计划在 Win32 两档验证真实一分钟、取消、保留和重载，测试步骤延长到九分钟。

## 2027-01-01 05:43 UTC · 扩展选项

自动休眠候选 27645be 已启动 [53095715800](https://github.com/forever-zephyr/my_new_browser/actions/runs/53095715800)，Ubuntu 核心回归通过。扩展选项候选用 src/win32/action.cpp 校验 options_ui.page 或 options_page 本地资源，仅对普通会话启动时列入加载且清单仍一致的扩展显示可用按钮。选项使用独立的可调整大小窗口，仅允许同扩展来源的顶层导航。未模拟 Chrome 设置页内嵌方式。tests/windows_extensions.py 增加无 action 扩展、临时标签禁用、清单更改、真实 runtime 和 storage.local 验证。

## 2027-01-01 05:53 UTC · 两次实测与交互候选

[实验一](windows-53095183354.json) 的 Windows 2022 同机交替五轮，基线与 V8 优先体积模式的十站私有内存中位数为 513.43、512.15 MiB，启动至脚本同为 4078 ms，差异小于轮间波动，撤回该参数。进入宿主前 47 ms，运行文件授权 0 ms，准备总时长 2719 ms，CEF 初始化 204 ms，控件 15 ms。主要时间位于进入宿主到准备路径之间，需进一步定位。自动休眠候选两档实测通过，CEF 作业 164417245517 单例释放一个后台页前后进程 12→11，私有字节 380727296→349036544。单例不能推算所有网站。

增加统一标签格布局，固定页 46 个逻辑像素，普通页 120–232，右键新建及左右关闭、滚轮、快捷键与地址栏选择。tests/windows_tab_ux.py 用 12 个本地文章标签、真实弹出菜单及键盘检查。候选阶段开启 -rc. 的 40 次启动门槛。

## 2027-01-01 06:00 UTC · 交互回归与首次启动试验

[扩展候选](https://github.com/forever-zephyr/my_new_browser/actions/runs/53096068710) 通过，作业 164418322835 确认两类选项页、运行时来源、无按钮时 storage 读写。af04baa 的 [桌面测试](https://github.com/forever-zephyr/my_new_browser/actions/runs/53097150049) 在阅读版作业 164421714778 右键关闭左侧后等待 12 个标签超时。右侧新建曾先追加到末尾再移动至目标，窄窗口发生两次滚动。改为按源编号一次插入目标位置，保留相同测试坐标。

通过 Tavily 查阅 CEF 主线程生命周期并复核[固定版 cef_app.h](https://github.com/chromiumembedded/cef/blob/34573699afcaa0ef039de4fcd52ae1eff62fdd75/include/cef_app.h)。试验仅在命令行严格等于可执行文件路径且未创建 data 时，先运行同一窗口的原生输入、草稿与空标签。主线程收到首个需要内核的操作后才进入 CEF 初始化并投递命令。子进程、有参数或已有配置时沿用原流程。首次网页仍需承担内核载入开销，可能有同步等待。tests/windows_search.py 新增首次输入、合成输入法、草稿、无配置文件及一次初始化断言。通过独立测量首页和网页脚本来区分转移的等待与真实提速。

## 2027-01-01 06:09 UTC · 开发分支交付集成

af04baa 的 CEF 作业 164421714790 同样失败在关闭左侧后的选中页检查。[55206a3](https://github.com/forever-zephyr/my_new_browser/actions/runs/53097714214) 的 Windows 作业 164423502101 和 164423502110 退出 0，两档确认紧凑固定、滚轮、右侧新建、左侧关闭、溢出、地址全选、Alt+Enter、键盘移动与重启会话。Compact 和完整 CEF 分别记录 Verified typing and tab drafts before first engine load。查看阅读版截图 18385012989/compact-tabs.png，固定页位于左侧，选中末页可见。Linux、SDK、打包作业成功。独立对照任务 164426082947 还在执行。

集成前补充首次只输入并关闭时单进程和不写 data 断言，以及包含未提交地址的旧页保护回归。候选标签格式 v1.3.0-rc.N.opt，同时运行五包核对、模拟器、启动和同机基准。正式标签门槛保持独立，增量生成仍仅适用于正式版本。测试工作流基线调整到 v1.2.0。

## 2027-01-01 06:20 UTC · 开发候选基准与集成入口

[55206a3 五轮原始对照](windows-53097714214.json) 来自作业 164426082947，附件 18384857926，Windows Server 2022。v1.2.0 与开发版原生首页可见中位数 2625→110 ms，开发版内部原生输入循环就绪 94 ms，进入 CefExecuteProcess 至返回 2406 ms。提交后首个网页脚本从 1094 增至 3734 ms，整个进程启动至脚本为 3828→3844 ms，主要是把等待转移至首次命令。十站全开 505.90→516.22 MiB，手动保留最近三页后 261.47→268.11 MiB。两组范围重叠，不能宣称十站全部活跃时节省内存。

项目根目录使用 git switch integration/1.3、git merge --no-ff development/desktop-1.3、git push -u origin integration/1.3、git tag -a v1.3.0-rc.1.opt 和显式标签推送。首次合入 beb1f09，父提交 d0bc4af 与 6e0d1b9，合并后树与开发分支均为 8ac621a44e998b554ff7a74d23a1eedcdf2fbe3f。[集成流程](https://github.com/forever-zephyr/my_new_browser/actions/runs/53098893243) 中 Android UI 作业 164427652682 通过 JNI、WebView、第二个标签、设置及取消与手动休眠重建。阅读版 164427219954 通过未提交地址保护。已取得 [启动记录](windows-53098893243.json)，附件 18385975639。

## 2027-01-01 06:23 UTC · RC1 未通过

CEF 作业 164427219971 新解压、复用、直接首页、搜索提交各 10/10，首次只输入时 Compact 与完整版分别为 1 个进程、3203072 和 3211264 私有字节，均能关闭且不生成 data。扩展与窄屏交互通过。随后 tests/windows_recent.py:46 轮询 activity.json 时读取报 PermissionError 13，发生在加载恢复标签期间，未进入睡眠计时断言。同期出现本机 HTTP 对端断开连接。短暂占用与原子替换是可能原因，日志未定位具体持有进程。集成未通过，未合入 main。

在 development/desktop-1.3 修正 Controls.wait。仅对有文件名且 Windows 报拒绝或共享锁的 PermissionError 沿用原 15 秒截止时间重试，不忽略内容、断言或持续错误。应用配置写入逻辑不变。计划第二次合入集成后使用新标签全量重跑。

## 2027-01-01 06:44 UTC · RC2 全量通过并合入

在项目根目录将 c49da3b 合入 integration/1.3，产生 a2257ed。用 gh run view 53100134450 --json conclusion,headSha,headBranch 复核 [v1.3.0-rc.2.opt](https://github.com/forever-zephyr/my_new_browser/actions/runs/53100134450) 结论为 success，对应 a2257edce4b47a6d969b2ba92f51940110f3804c，开发和集成的树均为 0e8c4be93a562e8c348e84fbf297b542e4e234ee。九项适用作业均成功。

- 作业 164434788033 解包验证 CEF 264、Compact 39、阅读版 16、Linux 16、Android 15 个文件，检查各自版本、摘要、原件一致性与 SHA256SUMS。Android UI 作业 164431560463、Linux 164431064871、阅读版 164431181134 均通过。
- Windows 2022 作业 164431181158 的[启动报告](windows-53100134450-startup.json)来自附件 18386830153。新解压、复用、直接首页、首页搜索分别 10/10，启动至脚本中位数 4179.5、515、500、516 ms。Compact 和完整包仅输入后关闭时均为单进程，私有字节 3145728 和 3125248。一分钟自动休眠使该用例进程 13→12，私有字节 441475072→410107904。地址草稿、固定页、临时页和站点保护均通过。
- 作业 164434788066、附件 18386531547 的[五轮对照](windows-53100134450.json)中，v1.2.0 与集成版首页可见中位数 2781→110 ms，启动至脚本 3797→3859 ms。十站 517.82→521.15 MiB，保留最近三个后 270.32→269.01 MiB。十站全开没有稳定收益。

确认正式分支仍为 d0bc4af 后，执行 git switch main、git merge --ff-only integration/1.3、git push origin main。git ls-remote origin refs/heads/main 确认仍是同一已测提交 a2257ed。推送注释标签 v1.3.0 触发[正式构建](https://github.com/forever-zephyr/my_new_browser/actions/runs/53102248150)。后续文档和测量归档单独跟踪，不修改发布标签。

## 2027-01-01 06:59 UTC · 正式发布与升级

[正式版](https://github.com/forever-zephyr/my_new_browser/releases/tag/v1.3.0) 由 a2257ed 构建，八项适用作业成功。gh release view v1.3.0 显示 32 个附件，非草稿、非预发布。作业 164441265190 核验五个完整压缩包并确认 SHA256SUMS 的 31 项匹配，含 windows-tabs.png、windows-idle-sleep.png。CEF ZIP 237018101 字节，SHA-256 为 1d711b1d7ea7f1cae755bc012cdf6ac8ea97331de0664d72d0c8e296d9d2ef79。Compact ZIP 222662665 字节，SHA-256 为 b1b604e41169df4fcdac170eb008450b94a3b52bbce2611beb75af7f56151231。Android 仍为设备 WebView 预览版，未重新编译独立内核。

Windows 作业 164437728307 的[正式构建启动记录](windows-53102248150.json)来自附件 18386278788。四组 40/40，首次仅输入的两个包分别为 3186688 和 3252224 私有字节。自动休眠用例从 13 个进程、416292864 私有字节降至 12 个进程、383721472 私有字节，保留地址草稿。

执行 gh workflow run windows-upgrade.yml -f previous=v1.2.0。[作业 164442025774](https://github.com/forever-zephyr/my_new_browser/actions/runs/53103679224) 重新下载三个旧版与新版 ZIP，完整包和增量摘要验证成功。阅读版、CEF、Compact 增量分别为 606552、820911、817434 字节。验证实际升级后与全量包一致，合成的设置、书签目录、书签栏状态及用户文件保留并重新启动。

## 2027-01-01 07:02 UTC · 公开包启动、导入和数据保留

在 main 对公开包执行 gh workflow run windows-stability.yml -f release=v1.3.0 并分别给出 -f edition=cef 和 -f edition=compact。核对发布附件 SHA-256 后每档独立测试 40 次。以下为启动至网页脚本回报的中位数，单位毫秒，每格 10/10 成功。两档为不同托管机，不能按表内差值推断 Compact 的速度优势。

| 下载包与结果 | 新解压 | 复用 | 直接首页 | 点击搜索回车 | 作业和附件 |
|---|---:|---:|---:|---:|---|
| [CEF](windows-53103705772.json) | 4734.5 | 594 | 547 | 609 | 164442109452 / 18387004537 |
| [Compact](windows-53103691377.json) | 3937.5 | 594 | 547 | 594 | 164442062679 / 18386583320 |

gh workflow run windows-bookmarks.yml -f release=v1.3.0 的[两项回归](https://github.com/forever-zephyr/my_new_browser/actions/runs/53103727046)通过。164442174649 从实际 Chrome 导出的合成 HTML 为 1253 字节，SHA-256 为 503a34896bcfe865cad571bbcc61d4df23c74e67cb20b04c66cf3a4e5c8891a2，验证预览、去重、取消、标题、文件夹和恢复。164442174915、附件 18387462310 的[千条书签](windows-53103727046.json)在官方 Compact ZIP 的首次输入前、导入后、重启后分别采到 1/4/4 个进程和 3.00/84.75/76.66 MiB 私有内存。首次尚未初始化 Chromium，不能把全部差值算作书签开销。重启后末条查询和无结果查询的同步中位数为 2.227 与 1.151 ms。只在确认最后一项后请求 /entry/999。

## 2027-01-01 07:06 UTC · 公开下载后五轮同机对照

gh workflow run windows-compare.yml -f release=v1.3.0 分别附加 -f workload=versions 和 -f workload=cross。两项均成功，使用 GitHub 公布的 ZIP 摘要与 tests/windows_compare.ps1 固定的 v1.2.0 基线。tests/windows_compare.py 在隔离的 Windows 2022 托管机用十个保留域名回环服务，逐一验证页面和脚本请求，再采集全部同名进程的私有提交字节。每组同机交替五轮，下表为独立中位数，不能把两张表跨机相减。

[版本对照](windows-53103668486.json) · [作业 164441991765](https://github.com/forever-zephyr/my_new_browser/actions/runs/53103668486) · 附件 18387606538

| 指标 | v1.2.0 | v1.3.0 |
|---|---:|---:|
| 新解压首页可见 ms | 2859 | 110 |
| 提交到首个脚本 ms | 1047 | 3610 |
| 启动到首个脚本 ms | 3906 | 3719 |
| 后续导航 ms | 250 | 250 |
| 十站全开 MiB | 513.40 | 512.16 |
| 手动保留最近三页 MiB | 263.60 | 266.42 |
| 唤醒至脚本 ms | 235 | 234 |

v1.3.0 内部进入原生输入循环中位数 94 ms。首次执行 CefExecuteProcess 中位数 2375 ms。启动至脚本两组范围为 3406–5156 和 3531–5593 ms，不能据此承诺网页提速。十站全开的组间差异也小于波动。释放旧页面仍然是主要节省来源，手动保留三页后的内存约为全开的一半。这个十站数据不代表一分钟自动休眠测试的内存结果。

[Chrome 对照](windows-53103715749.json) · [作业 164442139673](https://github.com/forever-zephyr/my_new_browser/actions/runs/53103715749) · 附件 18386902854

| 进程私有提交内存 | v1.3.0 | Chrome 159.0.8154.59 |
|---|---:|---:|
| 一个网页 MiB | 152.93 | 155.37 |
| 加八个空标签 MiB | 152.24 | 314.00 |
| 十站全开 MiB | 510.57 | 396.25 |

Chrome 使用 ChromeDriver 和全新配置，本程序使用 Win32 控件，空标签的内容和驱动不同。测试网页为短文与输入框，未测长期使用、大型网站、影音、高 DPI 真机输入法、功耗或物理常驻内存。未重新编译内核，未关闭沙箱和站点隔离。后续工作可评估多站渲染常驻开销与首次命令的等待反馈。发布后六个工作流均成功，新增归档仅包含测试版本、合成目标、阶段和测量，没有个人配置。
