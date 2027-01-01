# Chromium 和 CEF 的 Windows x64 源码构建记录

目标是在本公开仓库的免费标准 GitHub Actions 机器上生成可供 Win32 浏览器使用的 SDK。以下时间使用 UTC。源码输入、提交和 GN 配置见 [engine.json](../../ci/engine.json)，工作流与产物验收见[构建指南](../ENGINE_BUILD.md)。本地只编辑、阅读和进行 Git 操作。实际编译、图解析和验证均在 Actions 的独立检出中执行。

## 2026-12-29

- 08:59–15:00 · [788f24f 的单机尝试](https://github.com/forever-zephyr/my_new_browser/actions/runs/52486662886/job/162374327053)。固定 Chromium 150.0.7871.323、CEF 150.0.26 和 depot_tools。同步后在 windows-2025 上编译约 5 小时 46 分钟，日志达到 Blink 的第 26,284/73,477 步。GitHub 在 6 小时上限取消任务，未导出 SDK，未保留对象文件。步骤耗时差异大，不能据此推算剩余耗时或最终包大小。
- 15:09–15:32 · [5899da3 的构建图探测](https://github.com/forever-zephyr/my_new_browser/actions/runs/52548927848/job/162585846731)成功。Ninja 1.13.2，Windows 压缩包 SHA-256 为 `07fc8261b42b20e71d1720b39068c2e14ffcee6396b76fb7a795fb460b78dc65`。在 Chromium 的 `out/Release_GN_x64` 目录，对 `ninja -t targets all` 与 `ninja -t inputs -E cefclient bootstrap bootstrapc` 求交，得到 45,519 个 cxx 和 2,837 个 cc 对象。按路径散列二分后有 32,703 个共同依赖，单独把共同依赖分成一组仍有超时风险。真实 zlib 对象及其依赖编译成功。这个实验没有链接 libcef.dll。
- 15:35 · [04f9a20 的分层实验](https://github.com/forever-zephyr/my_new_browser/actions/runs/52553918623/job/162603176204)启动。对照 [Ninja 的 DOT 输出实现](https://github.com/ninja-build/ninja/blob/v1.13.2/src/graphviz.cc) 和 [Chromium 的 Windows 编译规则](https://chromium.googlesource.com/chromium/src/+/f9bafaff6cd140ac12949071a417ed464f9808c5/build/toolchain/win/toolchain.gni)（均于当日查阅），按最长对象依赖链分层，保留非编译节点和顺序依赖。实验脚本为 [engine_graph.py](../../ci/engine_graph.py) 与 [engine_objects.py](../../ci/engine_objects.py)。此时工作树中的多任务编排仍在修改，未参与该运行。

- 15:52 · 上述 04f9a20 实验返回 1。GN 生成 30,802 个目标，CEF 报告 113 个补丁已应用、1 个跳过、0 个失败。依赖图读取时因标签分隔符的引号处理错误，未能覆盖全部对象，任务在编译前终止。修复提交 488bcee 增加了缺失数量诊断和[真实对象回归](../../tests/engine_objects_live.py)。

- 16:16 · [488bcee 的回归](https://github.com/forever-zephyr/my_new_browser/actions/runs/52557527157/job/162615832079)通过。9 层依次为 6,089、3,373、268、49、8,830、28,779、476、8、484 个对象。48,356 条编译命令和规则均匹配。实际编译一个 zlib 对象，压缩包 6,667 字节，错误命令和错误清单均被拒绝。删除原件后从包中还原，Ninja 报告 `no work to do`。该测试在单台机器上完成。

计划把第 1 层分为 2 个任务，第 2–4 层合在 1 个任务，第 5 层分为 4 个任务，第 6 层分为 14 个任务，第 7–9 层合在 1 个任务。相同深度的对象按路径摘要排序后轮流分配。跨层合并只用一个 Ninja 进程，防止同阶段的多个任务相互依赖。由独立机器汇总并执行最终链接，验证跨机复用与完整应用。

## 复核方法

在仓库根目录向 GitHub 发起 `gh workflow run engine.yml --ref main -f mode=graph`。在 Actions 日志中核对源提交、实际编译规则、每层对象数量、编译命令覆盖数和往返结果。完整运行使用 `mode=hosted`。检查每批实际输出、最终 SDK 摘要与独立浏览器任务。只认可通过最终验证的发行附件。仅有上游 SDK 的[应用预览测试](https://github.com/forever-zephyr/my_new_browser/actions/runs/52487084857)不能证明内核源码编译成功。

### 16:20 起 · 首次完整分层运行

[aca4480 的 hosted 任务](https://github.com/forever-zephyr/my_new_browser/actions/runs/52562253571)使用提交中的固定输入和矩阵，标准 windows-2025 主机，每个编译和链接任务限时 360 分钟。手动触发完整流程。以下数量只统计按图分组的 cc/cxx 对象，不代表总耗时进度。

- 17:17 · [a0](https://github.com/forever-zephyr/my_new_browser/actions/runs/52562253571/job/162632281971) 与 [a1](https://github.com/forever-zephyr/my_new_browser/actions/runs/52562253571/job/162632282448) 分别导出 3,045 和 3,044 个对象，均通过。
- 18:53 · [b0](https://github.com/forever-zephyr/my_new_browser/actions/runs/52562253571/job/162669891886) 日志记录在另一台机器上还原上述两个完整集合，再编译并导出 3,690 个对象。跨机校验和复用成功。
- 19:49 · c0–c3 全部通过并上传 8,830 个对象，累计 18,609 个。第 6 层的 14 个任务开始排队和运行，并发上限为 7。
- 22:09 · [d13](https://github.com/forever-zephyr/my_new_browser/actions/runs/52562253571/job/162764423880) 拉取 depot_tools 时 Schannel 报告连接提前中断，Git 返回 128。尚未执行 Chromium 编译。其他任务按原计划继续。后续版本为该下载增加两次有限重试，不更改提交或 TLS 校验。本次运行继续使用原提交。
- 23:49 · 20 个分组成功，只有 d13 未完成。使用 `gh run rerun 52562253571 --failed` 重跑失败任务和后续依赖。新版本的[独立预检](https://github.com/forever-zephyr/my_new_browser/actions/runs/52625258120)通过，未故意注入网络错误。

## 2026-12-30

- 02:19–03:11 · [d13 重跑](https://github.com/forever-zephyr/my_new_browser/actions/runs/52562253571/job/162899419413)成功后，[e0](https://github.com/forever-zephyr/my_new_browser/actions/runs/52562253571/job/162964846333)复用了所有前置分组并导出最后 968 个对象。22 个分组全部完成。
- 04:02–04:04 · [链接任务](https://github.com/forever-zephyr/my_new_browser/actions/runs/52562253571/job/162994919702)读入 22 个分组，完成剩余 10,609 个 Ninja 步骤。其中第 10,602、10,603、10,608 步分别链接 bootstrapc.exe、bootstrap.exe、libcef.dll。导出 CEF minimal SDK，档案 SHA-256 为 `e3e195a3becd797c22c78ce742641976648d8240857f99e4500b66f70a220a62`，原始源码工作流提交为 `aca4480ebe6fdd0fdbf64e1ed44154aaf5f93cae`。
- 04:07 · [Windows 应用验收](https://github.com/forever-zephyr/my_new_browser/actions/runs/52562253571/job/163018382670)通过 SDK、CMake 和核心测试，生成候选浏览器 ZIP，首次启动在新标签页出现前返回 0x80000003。停止发布。后续诊断锁定同一来源、运行号与 SDK 摘要，仅重建并验证浏览器。
- 04:14–04:19 · [初次重验](https://github.com/forever-zephyr/my_new_browser/actions/runs/52676675978/job/163020964124)默认日志为空，35 秒后仍未见窗口。[详细日志](https://github.com/forever-zephyr/my_new_browser/actions/runs/52677446146/job/163023418813)记录 `FATAL:sandbox/policy/win/sandbox_win.cc:576`，对应 [AppContainer 配置失败](https://chromium.googlesource.com/chromium/src/+/f9bafaff6cd140ac12949071a417ed464f9808c5/sandbox/policy/win/sandbox_win.cc#576)。据[上游 LPAC 部署说明](https://chromium.googlesource.com/chromium/src/+/f9bafaff6cd140ac12949071a417ed464f9808c5/docs/design/sandbox.md#lpac-file-system-permissions)、[安装文件能力名](https://chromium.googlesource.com/chromium/src/+/f9bafaff6cd140ac12949071a417ed464f9808c5/sandbox/policy/win/lpac_capability.h)和 [Windows SID 接口](https://learn.microsoft.com/windows/win32/api/securitybaseapi/nf-securitybaseapi-derivecapabilitysidsfromname)（当日查阅），验证 ZIP 缺少安装文件 ACL 的假设。方案不关闭沙箱或授予全目录访问权。
- 04:25 · [036d3b4 编译失败](https://github.com/forever-zephyr/my_new_browser/actions/runs/52678542572/job/163026922817)。Windows RPC 头中的 small 宏与工具栏变量同名。将 [ACL 处理](../../src/win32/cef_files.cpp)隔离在独立编译单元，保留[解压后权限测试](../../tests/cef_files.ps1)。
- 04:30–04:48 · [857a44a](https://github.com/forever-zephyr/my_new_browser/actions/runs/52678914637) 已能显示主窗口，首页请求到达，脚本没有回调。额外的根目录权限和[上游测试 ACL 对照](https://github.com/forever-zephyr/my_new_browser/actions/runs/52681207028)均未解决渲染进程退出问题，移除目录授权。保留仅限程序文件的权限。
- 04:55 · [dbef1cb](https://github.com/forever-zephyr/my_new_browser/actions/runs/52682008788) 在一次性测试副本启用无服务器的 CEF 本地诊断，[断言筛选](../../tests/cef_crash.py)显示 Windows 加载 mybrowser.dll 失败，错误码 1114。未上传转储文件。对照 [CEF 延迟加载配置](https://github.com/chromiumembedded/cef/blob/34573699afcaa0ef039de4fcd52ae1eff62fdd75/cmake/cef_variables.cmake.in)，使用 SDK 的延迟加载选项并移除全局 GDI 初始化。
- 05:00–05:15 · [cf73b2f](https://github.com/forever-zephyr/my_new_browser/actions/runs/52682811765) 的两次 V8 请求均成功。中键关闭已加载的 Alloy 子窗口时应用退出，改用[页面就绪判断](https://github.com/forever-zephyr/my_new_browser/actions/runs/52683650322)仍超时。[转发已接受的关闭请求](https://github.com/forever-zephyr/my_new_browser/actions/runs/52684639222)仍触发 Chromium 的生命周期检查。保留内核检查，改用 CEF Chrome 运行模式管理子窗口。未对 Alloy 问题做更深层的根因归属。
- 05:20 · [26c1f88 独立验收](https://github.com/forever-zephyr/my_new_browser/actions/runs/52685488002/job/163049665142)通过。Windows 2022 机器使用原始 SDK 编译应用，解压启动，两次收到 /v8-ready，新建 8 个空标签未新增首页请求，切换、中键关闭、书签、退出及权限隔离验证通过。启动时沙箱参数非空，测试不等同于对每个 Chromium 服务的隔离性审计。
- 05:20 · [SDK 预发布](https://github.com/forever-zephyr/my_new_browser/releases/tag/cef-52562253571-2)包含 240,016,848 字节的 SDK、237,463,900 字节的浏览器 ZIP、校验表和来源文件。SDK 的 GitHub 附件摘要与链接任务记录相同。为修复宿主曾临时使用仅允许原始提交、运行和摘要的 recheck 模式。正式发布前已移除临时入口，转为保存[来源文件](../../ci/source-sdk.json)。之后应用发布不依赖短期 Actions 产物。
- 05:29 · [v0.2.1-cef.2](https://github.com/forever-zephyr/my_new_browser/actions/runs/52686418449/job/163052505797) 从公开 SDK 发行页下载并通过预检。查看该任务的 loaded-page.png 和 new-tab.png，实际网页位于原生控件下，只有一套地址栏。当前版本的[内核预检](https://github.com/forever-zephyr/my_new_browser/actions/runs/52687053468)也通过。
- 05:33 · [v0.2.1](https://github.com/forever-zephyr/my_new_browser/releases/tag/v0.2.1) 已发布，提交 `a1272a7fa26e6f752ad743f3f5ba56ee583fa78d`。[7 个任务](https://github.com/forever-zephyr/my_new_browser/actions/runs/52687044225)全部通过。[Windows 任务](https://github.com/forever-zephyr/my_new_browser/actions/runs/52687044225/job/163054589701)报告 source-build 和上文相同的 SDK 摘要，完成两次 V8 请求、标签、书签、权限隔离与退出测试。没有用到 MB_CEF_TEST_LOG。[发布任务](https://github.com/forever-zephyr/my_new_browser/actions/runs/52687044225/job/163056409872)核对 4 个归档的版本、文件清单与内容摘要，校验表中 10 项全部 OK。通过 GitHub Releases API 读取附件的 size 和 digest，逐项与发布页的 SHA256SUMS 对照一致。两份数据来自同一发布渠道，未独立复现全部构建。

| 归档 | 文件数 | 字节数 | SHA-256 |
|---|---:|---:|---|
| Windows 完整版 | 259 | 237464387 | `425031e688d084044cae1efd25db12aa3a0f42cf43be131d7ea6765f0ba83d5d` |
| Windows 阅读版 | 15 | 290090 | `69e65081fe989e33bfac015c31140084f1ba512f644765094f59c42017191d3c` |
| Linux CLI | 16 | 2953229 | `7bb3434c6dd01b7579e87413b8dc6d92fb8ccddc953490bd631b987ae2bc581d` |
| Android WebView | 15 | 558368 | `14609f1a7db66f8d1152339d4bb794d019d6bd4579cc81f7c9fe4c3f36aa6c38` |

### 范围和后续

本次独立内核仅覆盖 Windows x64。Android 使用设备维护的 WebView，APK 使用临时证书，无法保证覆盖安装。Linux 仍为文本 CLI。Windows 完整版需要 NTFS 文件权限及随包 DLL，未测试 FAT/exFAT、只读目录或企业限制环境。未进行独立安全审计，也没有测定相对 Chrome 的提速比例。后续更换内核要重新核对兼容性和图规模，执行编译、链接和真实应用验收，再更新来源清单。

## 2026-12-31 12:32 UTC · Windows 原生指针调试跟踪

基线 30d65b6。对照 [等待样本](desktop-parity.md) 的 [52964559665](https://github.com/forever-zephyr/my_new_browser/actions/runs/52964559665) 在公开 v0.7.0 包验证 libcef.dll 的 SHA-256 为 7646547cd7523be378099ed6e629b0d37f69db45ac6339e79c4ad1bc776fd016。scripts/analysis/desktop-parity/frame_hints.py 输出 RVA 0x98c6029 所在函数中有 mutex lock failed。0x9a4291a 与 0x9a42ba0 对应相邻两个函数，附近为 instance_tracer.cc、owner_id 和 scheduler_loop_quarantine_support.cc。这里提取的是编译时常量，未出现报告锁失败的运行时异常。

[CEF 150 的参数合并](https://github.com/chromiumembedded/cef/blob/34573699afcaa0ef039de4fcd52ae1eff62fdd75/tools/gn_args.py#L578-L611) 在非官方 Windows 非组件构建中强制打开实例追踪，覆盖外部 GN_DEFINES。[Chromium 对应实现](https://github.com/chromium/chromium/blob/f9bafaff6cd140ac12949071a417ed464f9808c5/base/allocator/partition_allocator/src/partition_alloc/pointers/instance_tracer.cc) 的 TraceImpl 与 UntraceImpl 共用全局 std::mutex，记录包括 32 帧栈地址。结合[声明](https://github.com/chromium/chromium/blob/f9bafaff6cd140ac12949071a417ed464f9808c5/base/allocator/partition_allocator/src/partition_alloc/pointers/instance_tracer.h)，去掉这项额外调试记录会改变 raw_ptr 的布局，需要全量重编。它与 BackupRefPtr 保护、堆采样、栈采样分别实现。此处为工作假设，仍需等量测试。

计划 gh workflow run engine.yml -f mode=hosted，Windows 2025 标准公开机器。仅内核工作流在生成 GN 工程时临时覆盖固定版本生成器的单行调试默认值，随后还原，核对 args.gn、对象身份、SDK 导出与导入，不关闭 BackupRefPtr、沙箱或站点隔离。旧 SDK 维持原来源锁，不能混用。Windows 2022 编译同版宿主并走完整回归和四组共四十次实际启动，之后独立预发布。

[52965325331](https://github.com/forever-zephyr/my_new_browser/actions/runs/52965325331) 在 12:33 UTC 用 fc7e631 启动，a0 和 a1 已分配运行机器。该运行与旧版 SDK 的发布分开。

- 13:35 UTC · [a0](https://github.com/forever-zephyr/my_new_browser/actions/runs/52965325331/job/163987898139) 和 [a1](https://github.com/forever-zephyr/my_new_browser/actions/runs/52965325331/job/163987897762) 成功。两台主机均输出 Verified Release_GN_x64: enable_backup_ref_ptr_instance_tracer=false，分别导出 3045 和 3044 个对象，压缩后 44171589 和 47681590 字节。与先前相同的九层对象数为 6089、3373、268、49、8830、28779、476、8、484。

## 2027-01-01 02:07 UTC · 重编内核通过

[完整工作流](https://github.com/forever-zephyr/my_new_browser/actions/runs/52965325331) 于 2026-12-31 12:33:07–22:52:41 UTC 完成，约 10 小时 20 分，首次尝试即成功。22 个编译分组、[链接](https://github.com/forever-zephyr/my_new_browser/actions/runs/52965325331/job/164248789704)、[应用验收](https://github.com/forever-zephyr/my_new_browser/actions/runs/52965325331/job/164271705059) 与[预发布](https://github.com/forever-zephyr/my_new_browser/releases/tag/cef-52965325331-1) 全部通过。test_profile 拒绝缺失、重复、错误配置和明确禁用指针保护的配置。test_transport 的临时重打包仅用于传输测试。

gh release view cef-52965325331-1 --json url,assets,isDraft,isPrerelease 与 gh release download cef-52965325331-1 --pattern SHA256SUMS --output - 核对三项摘要。SDK 239136943 字节，SHA-256 为 84f8e7bf894f7213b979f4dd608072db02567a07064a020506462b029ce40c17。来源清单 755 字节，摘要 67f02347722cd6ffaca1b2c9bdc3ac66e9e0668773b97c5ff5052a9c9aab6feb。以原始字节更新 ci/source-sdk.json，并将新配置固定到 ci/engine.json，去掉临时的工作流环境选择。

[四组启动样本](windows-52965325331.json) 来自 18365785774。Windows 2022 托管机，搜索点击提交、自动首页、复用目录、全新解压的进程启动至脚本回报中位数分别为 375、359.5、359.5 和 4289 毫秒。所有 40 次正常退出。还通过中文搜索、20 次双击、MV3 工作线程和消息、按需加载、下载、取消退出、登录偏好和临时权限。不同批次主机不能用于归因或证明所有挂起都已消除。下一步用 gh workflow run engine-image.yml -f platform=windows-x64 -f repository=foreverzephyr/my-new-browser-engine -f publish=true 发布独立标记并验证匿名拉取。

## 2027-01-01 02:11 UTC · Docker Hub 新构建

[53073762920](https://github.com/forever-zephyr/my_new_browser/actions/runs/53073762920) 使用 0634516。[发布任务](https://github.com/forever-zephyr/my_new_browser/actions/runs/53073762920/job/164347115097) 通过两个镜像测试，发布 windows-x64-150.0.7871.323-52965325331-1。[匿名拉取任务](https://github.com/forever-zephyr/my_new_browser/actions/runs/53073762920/job/164347388816) 用时 11 秒，镜像摘要 0538c40f35e439dd3c19675e5c0197eccb37a44df8e14ae1c2cf96987d7eb884，SDK 字节数和摘要与上文相同。用 gh variable set 和 gh variable get 切换并读回 WINDOWS_ENGINE_IMAGE，同步 ci/engine-images.json。原镜像 344cf3a5fe8ba09bcc969289f1229a8bea9a17e0378b5658281cf9070dec11bc 未删除。Android 两项保持原值。

[从镜像重建宿主](https://github.com/forever-zephyr/my_new_browser/actions/runs/53073762920/job/164347551923) 成功。应用读取的内核摘要与源码 SDK 一致，新增 8 个空标签前后进程数均为 6，额外主页请求为 0。中文提交、连续双击、MV3、退出取消、下载、临时存储、权限和更新回滚均通过。此次独立回归未替代正式标签的启动测试。
