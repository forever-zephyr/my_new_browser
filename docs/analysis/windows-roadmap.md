# Windows 后续开发与验收

## 2026-12-31 00:09 UTC · 规划与基线

项目根目录，main 与 origin/main 为 1a2568a，工作树干净，最近的 v0.3.1 正式任务 52815777766 成功。按用户选择的规划继续 Windows 浏览器，P0 为扩展工具栏图标、Popup 和下载管理，P1 为历史、书签管理、恢复已关闭标签和会话恢复，P2 为深色模式、主题、标签休眠和内存优化，P3 为内核增量升级和应用自动更新。各阶段在 GitHub Actions 的 Windows 2022 环境从压缩包验证，不使用本地构建或个人配置。

P0 沿用 ci/source-sdk.json 固定的 Chromium 150.0.7871.323 及 CEF 150.0.26。前次 Tavily 不可用，本次直接查阅当日固定上游的 [ID 生成](https://github.com/chromium/chromium/blob/f9bafaff6cd140ac12949071a417ed464f9808c5/components/crx_file/id_util.cc)、[图像接口](https://github.com/chromiumembedded/cef/blob/34573699afcaa0ef039de4fcd52ae1eff62fdd75/include/cef_image.h)和[下载接口](https://github.com/chromiumembedded/cef/blob/34573699afcaa0ef039de4fcd52ae1eff62fdd75/include/cef_download_handler.h)。Win32 解包目录 ID 取规范化路径的 UTF-16 字节，清单明确给出 key 时使用解码后的公钥。下载事件在 UI 线程回调，不能保留 CefDownloadItem。计划验证弹窗能读到自身的 chrome.runtime.id，以及接收、暂停、继续、取消、清除和目标文件内容。

## 2026-12-31 00:13 UTC · 扩展验证设计

新增 action.cpp、popup.inl、阅读示例和 tests/windows_extensions.py 的浏览器交互。计划在 v0.4.0-cef.1 由 ci/windows.ps1 cef launch 解压启动，临时生成纯色 PNG，tests/window_capture.ps1 核对实际绘制像素。通过独立计算的目录 ID 检查弹窗内 chrome.runtime.id，验证单独关闭和主窗口联动退出。未验证商店、activeTab 或 action.onClicked。

## 2026-12-31 00:16 UTC · 下载实现

核对固定版本的 [CEF 下载委托](https://github.com/chromiumembedded/cef/blob/34573699afcaa0ef039de4fcd52ae1eff62fdd75/libcef/browser/download_manager_delegate_impl.cc)。Continue 传空路径和 true 交给 Chromium 的另存为选择器，取消由内核处理。主界面在 UI 线程保留进度副本和控制回调，关闭来源标签前检查进行中的任务。计划由 tests/windows_downloads.py 通过本机 HTTP 服务发送分段附件，核对暂停、继续、取消、拒绝保存、清除及完整的 2 MiB 内容。

## 2026-12-31 00:20 UTC · 工具栏与弹窗通过

[52868509031](https://github.com/forever-zephyr/my_new_browser/actions/runs/52868509031)，提交 0287fb2。Windows CEF 任务 163667869150 通过。CTest 1/1、十次启动、中文搜索、按钮导航、清单复核和七次扩展状态检查均成功。日志有三条 Extension popup runtime ID matches Chromium path ID。复看 screen-cef 中 extension-action.png，纯色图标位于星标和扩展管理按钮之间。该截图只能证明工具栏绘制，弹窗运行由标题断言验证。

P1 使用单独的 activity.json 保存最近 300 个地址及可选会话，地址只接受 HTTP(S)。计划用两个 Windows 包分别验证管理窗口、关闭后重开、跨进程恢复与延迟加载。保留共享 Config 的五字段格式。

## 2026-12-31 00:23 UTC · 另存为交互失败

[52868976831](https://github.com/forever-zephyr/my_new_browser/actions/runs/52868976831) 任务 163669431039 通过编译、链接、启动和扩展回归。下载任务在读文件时 FileNotFoundError。screen-cef 的 downloads.png 显示已暂停 3%、65536 B，路径仍为默认 fixture.txt。此前脚本在对话框创建时立即 WM_SETTEXT。改为等待系统预填建议名后逐字符输入，确认控件值稳定，完成时额外校验内核路径并等待实际文件。此处尚不能判定是对话框初始化时序还是宿主行为。

## 2026-12-31 00:24 UTC · 首次桌面验证

[52869681773](https://github.com/forever-zephyr/my_new_browser/actions/runs/52869681773) 的 Linux 与打包任务通过。静态阅读版在 tests/windows_activity.py 等待首次写入时读取了还没有 history 的故意损坏样例，触发 KeyError。改用结构完整、仅会话地址协议不合法的样例，等待浏览器完成写入，保留单元测试中的缺字段检查。

## 2026-12-31 00:26 UTC · 外观与后台标签

新增两套 GDI 配色，菜单切换后用独立文件保留。后台网页主动休眠前提示可能丢失未保存状态。测试将拒绝和同意各一次，检查深色截图背景、重启主题、休眠过程网络请求、切回触发的新请求，采集休眠前后进程与私有字节。当前无自动休眠计时器。

## 2026-12-31 00:28 UTC · 更新格式

Tavily 前次配额不可用。直接核对 [GitHub Release API](https://docs.github.com/en/rest/releases/releases?apiVersion=2022-11-28) 的 digest 字段和 [Windows tar](https://learn.microsoft.com/en-us/windows/tar/) 的 ZIP 支持。按上一正式版的 BUILDINFO.json 对比文件级摘要，保留完整 ZIP。ci/windows_delta.py 仅收录变化文件和新清单，并逐文件验证合并结果。tests/windows_delta.py 覆盖内核变化、未变文件、删除文件、版本倒退和配置目录拒绝。更新源限本项目的正式发布，信任边界为 HTTPS 与 GitHub 账户及发布流水线，摘要不等同独立签名。

## 2026-12-31 00:32 UTC · P0 至 P2 合并验收

[52869928673](https://github.com/forever-zephyr/my_new_browser/actions/runs/52869928673) 下载路径、2 MiB 内容比对、取消和拒绝通过。该轮仍有旧历史样例失败和一次启用前扩展启动无响应。已加超时诊断。随后 [52870283768](https://github.com/forever-zephyr/my_new_browser/actions/runs/52870283768) 的两档 Windows、Linux、SDK 与打包任务均通过，构建提交 5a0387d。CEF 任务 163673862944 由 7 进程、199008256 私有字节变为 5 进程、136192000 字节。静态任务 163673862844 前后均为单进程 3047424 字节。只有两个简单回环网页，不能外推到日常负载。复核 screen-static 的 night.png 确认主题切换，恢复和手动休眠均用真实 HTTP 次数断言。尚无法重现前一次偶发启动等待。

P3 新增独立 mb-update.exe。Windows 打包步骤通过 tests/windows_update.py 在隔离副本调用本机测试入口，包含真实 ZIP、被占用文件、损坏文件、旧文件清理、备份、回滚、运行中更新助手替换及自定义文件保留。仅计划，待 CI。

## 2026-12-31 00:35 UTC · 更新助手首次验证

[52871219529](https://github.com/forever-zephyr/my_new_browser/actions/runs/52871219529) 在静态阅读版首个 corrupt 用例中通用验证失败，未产生可定位行号。增量 ZIP 生成测试、Linux、Windows CTest 已通过。改用显式 SHA-256 provider，系统 tar 使用 Unicode 工作目录和固定相对 ZIP 名，补充源码行号以及分阶段诊断。另加 WinHTTP 请求公开 latest 元数据、下载阅读版 ZIP 和核对摘要的联网用例，待验证。

## 2026-12-31 00:37 UTC · 真实联网检查

[52871602492](https://github.com/forever-zephyr/my_new_browser/actions/runs/52871602492) 的 Windows 静态任务 163678290250 通过。原生 WinHTTP 下载 v0.3.1 的阅读版 ZIP，共 301934 字节，SHA-256 为 c4e35befefa19e1fabbbfa92a84cf03862146d69fcc256fd18d94ade72e797b7，与 GitHub Release 的摘要一致。三个场景均通过，覆盖拒绝损坏、文件占用回滚和运行中助手的替换。两项代码调整同时生效，未单独归因上轮失败。正式构建将额外从浏览器菜单启动打包助手，检查手动联网结果和拒绝开启自动更新后无设置写入。

### 再验步骤

在仓库根目录由 .github/workflows/release.yml 的 Windows 2022 任务依次调用 ./ci/windows.ps1 static 和 cef 的 prepare、compile、link、package、launch 阶段。package 执行 python -u tests/windows_update.py 对应档位。launch 解压 ZIP 至隔离目录，调用 tests/windows*.py 操作真实窗口。发行任务在 Ubuntu 24.04 从上一稳定版获取两个 ZIP，执行 python3 ci/windows_delta.py previous、python3 tests/bundles.py、python3 ci/package.py 及 sha256sum -c SHA256SUMS。差分只支持完整安装目录，不包含配置。实测界面见 52870283768 的 screen-cef/night.png 与 history.png，后者可见 SECOND 匹配 /second。

## 2026-12-31 00:41 UTC · 两档更新执行验证

同轮 CEF 任务 163678290162 通过损坏、文件占用、成功替换三种场景，弹窗三次、附件校验、恢复和休眠通过。休眠前后分别是 7 进程 206422016 字节和 5 进程 135323648 字节。八个本地标签未新增主页请求，进程数保持 6，私有内存增加 0.68 MiB。以此为 v0.4.0 正式验证基线。旧版 v0.3.1 没有更新助手，首次迁移使用完整 ZIP。

## 2026-12-31 00:46 UTC · v0.4.0 未发布

[52872537031](https://github.com/forever-zephyr/my_new_browser/actions/runs/52872537031) 静态任务验证了线上 ZIP 和回滚，但手动检查更新时，测试未能在 15 秒内跨进程定位无主提示框。改由助手返回进程退出码，浏览器通过 UI 计时器异步接收并显示有主窗口的结果，仍要求真实 GitHub 检查成功。下载、安装留在助手进程。Android 任务 163681280439 从 repo.maven.apache.org 解析多项 POM 时收到 HTTP 429。仅在 Actions 将 Google 托管的 Maven Central 镜像放在 Central 之前，保留原仓库、插件和签名配置。

该轮 CEF 也在跨进程窗口检查超时，另有一次搜索箭头模拟点击后未提交。日志中进程仍响应，搜索框保留了完整网址；未观察到进程崩溃。继续保留原始鼠标按下、抬起和 HTTP 到达断言，复测。

## 2026-12-31 00:55 UTC · v0.4.1 已发布

[52873390204](https://github.com/forever-zephyr/my_new_browser/actions/runs/52873390204)，提交 95acacc4c792170544284338746ad202d37a1552，八个任务成功。两档 Windows 从菜单运行更新程序，成功检查正式版本。CEF 任务 163684292045 通过十次启动、20 次双击、箭头 HTTP 导航、三次扩展运行时身份验证、2 MiB 下载和会话重开。休眠前后私有字节为 211283968 和 142311424，进程从 7 到 5。八个空白标签增量 0.29 MiB，无额外主页请求。未再观察到上一轮箭头超时，原因仍未确认。Android 预览签名、模拟器和权限检查通过。

发布任务 163686242936 核对 CEF 264 个文件、阅读版 16 个、Linux 16 个及 Android 15 个。gh release view v0.4.1 --json assets,isDraft,isPrerelease 与 gh release download v0.4.1 --pattern SHA256SUMS --output - 的 15 个摘要逐一一致。Windows 完整包 237768040 字节，SHA-256 为 078d591cf37962cd097fa7b5d0049d75e0bf266d0032d8dc1a0cb5ef7c5d88f8，差分更新 8 个文件，共 702024 字节。阅读版整包 539736 字节，差分 507479 字节。

新增 windows-upgrade.yml，可用 gh workflow run windows-upgrade.yml -f previous=v0.3.1 发起单独的公开发布后演练，验证两个实际增量附件的下载、等待退出、替换文件、保留用户数据、与完整包一致和重启。旧版没有助手，仅在隔离副本为旧版添加同版本号的更新程序，不能据此认定旧包原生支持自动更新。

## 2026-12-31 00:58 UTC · 公开增量包复验成功

[52874449710](https://github.com/forever-zephyr/my_new_browser/actions/runs/52874449710) 任务 163687673301 在 Windows 2022、提交 2607052 执行 tests/windows_release_upgrade.py。以 v0.3.1 两种原始 ZIP 的隔离副本加上按旧版本号构建的迁移助手演练升级。助手真实联网获取的阅读版差分为 507479 字节，SHA-256 为 81fa96577c831646833317e80f748eb812e6be4999dc8bef309d20de53117ae7。完整版差分为 702024 字节，SHA-256 为 c2b8ea3460f2bf1fb58677d5f3c6526ea2a0272866e7eafed65fb250f89b6193。退出前仍是旧版清单，退出后两档的 BUILDINFO.json 和所有受管文件均与正式整包一致，用户目录测试文件、目录外自定义文件保留，重新打开首页并正常退出。未模拟断电或真实用户配置。首次升级请使用完整 ZIP。
