# My New Browser

一个共享 C++20 配置与同步逻辑的个人浏览器。Windows 提供原生 Win32 的 Chromium 完整版、Compact 和静态阅读版，Android 提供系统 WebView 版和独立 Chromium 预览版，Linux 提供文本浏览 CLI。当前版本优先解决多端浏览、便携数据和配置迁移。

## 源码与内核

[共享 C++](src/core/) · [Windows](src/win32/) · [Android](android/) · [Linux](src/linux/) · [构建脚本](ci/) 均在本公开仓库。自研部分暂未指定开源许可证，第三方许可保持不变。

Windows 完整版使用本项目从源码构建的 **Chromium 150.0.7871.323 和 CEF 150.0.26**。只需下载浏览器 ZIP，SDK 供开发者使用。v0.2.0 使用过上游预编译包。[内核构建指南](docs/ENGINE_BUILD.md) · [实测记录](docs/analysis/engine.md) · [SDK 及校验表](https://github.com/forever-zephyr/my_new_browser/releases/tag/cef-52965325331-1)

## 下载与启动

[Chrome 操作与资源评审](docs/analysis/chrome-ux-review.md) · [首页截图](https://github.com/forever-zephyr/my_new_browser/releases/latest/download/windows-home.png) · [夜间模式](https://github.com/forever-zephyr/my_new_browser/releases/latest/download/windows-night.png)

从 [最新 Release](https://github.com/forever-zephyr/my_new_browser/releases/latest) 选一个平台包。每个包包含独立目录、START-HERE.txt、使用说明、示例配置、第三方声明和许可原文。不要只提取 CEF 版的 EXE。更新前先备份已有配置。

| 压缩包 | 解压后如何使用 | 网页能力 |
|---|---|---|
| [Windows x64 Compact](https://github.com/forever-zephyr/my_new_browser/releases/latest/download/mybrowser-windows-compact-x64.zip) | 完整解压后启动 mybrowser.exe，适合使用中英文界面 | 与完整版使用相同内核和扩展，精简界面翻译资源 |
| [Windows x64 完整版](https://github.com/forever-zephyr/my_new_browser/releases/latest/download/mybrowser-windows-cef-x64.zip) | 解压到本人可写的 NTFS 目录，保留 DLL、资源和 locales，双击 mybrowser.exe | 自带 Chromium、Blink、V8 和 CEF 沙箱 |
| [Windows x64 静态阅读版](https://github.com/forever-zephyr/my_new_browser/releases/latest/download/mybrowser-windows-static-x64.zip) | 双击 mybrowser.exe，只依赖 Windows 系统 DLL | 文本和链接，不执行脚本 |
| [Linux x64 CLI](https://github.com/forever-zephyr/my_new_browser/releases/latest/download/mybrowser-linux-x64.tar.gz) | 用 tar 解压，进入目录后执行 ./mybrowser -i https://example.org/ | 文本和链接，含静态与常规两个构建 |
| [Android 通用版](https://github.com/forever-zephyr/my_new_browser/releases/latest/download/mybrowser-android-webview-universal.zip) | 在 Android 8+ 设备上解压后点按 APK 安装，支持 arm64-v8a、armeabi-v7a、x86_64 | 系统 WebView 提供完整网页渲染 |

Release 还保留单独的 EXE、Linux 可执行文件与 APK。SHA256SUMS 可用于校验下载文件。macOS 目前只预留接口。

下文的 Windows 完整版功能同样适用于 Compact，二者仅内核界面语言资源不同。静态阅读版不运行 JavaScript 和扩展。

Windows 完整版启动时为 Chromium 的 `lpacChromeInstallFiles` 能力设置文件权限。仅对指定的 EXE 和 DLL 授予读取、执行权限，对指定的运行资源授予读取权限。权限随这些文件保留，程序不向目录、书签或配置授予该权限。请使用新目录完整解压，避免硬链接、符号链接或操作系统保护的目录。更新时只迁移自己的 `data/`。

### 如何核对下载包

先比对 Release 上的 SHA256SUMS。Windows 可使用 PowerShell 的 `Get-FileHash .\mybrowser-windows-cef-x64.zip -Algorithm SHA256`，Linux 可使用 `sha256sum mybrowser-linux-x64.tar.gz`。每个归档的 BUILDINFO.json 记录来源仓库、提交、工作流运行编号和包内其余文件的 SHA-256。发布任务会逐项复核。Windows 完整版的 ENGINE.json 中应有 `origin: source-build`，其中的 sha256 对应[项目 SDK](ci/source-sdk.json)，浏览器 ZIP 的摘要见该版 SHA256SUMS。摘要验证的是文件一致性，不能证明代码安全或独立证明作者身份。

本项目公开了自研源码，尚未为自研部分指定开源许可证。依赖原文见 licenses/，核验范围和未覆盖部分见 [第三方清单](THIRD_PARTY.md)。CEF 和静态 TLS 组件需要随版本更新。浏览敏感站点前请确认浏览器、系统和实际使用的网页内核都在维护期内。

### Android Lite 为什么只有几 MB

APK 内含应用界面和三个架构的 C++ 共享核心，调用 Android 系统提供的 WebView。常见的 Android WebView 基于 Chromium，包含 Blink 和 V8。APK 没有重复分发独立 Chromium。实际引擎来源和版本由设备决定，可从 **菜单 → 浏览器内核** 查看当前 WebView 提供程序的包名与版本。请在系统中启用并更新 WebView。

Android 需要安装 APK。文件名含 preview 表示使用本次 CI 的临时调试证书签署 Release 构建，应用调试已关闭，升级前先导出配置。若系统报告签名冲突，先确认已备份，再卸载旧版、安装新版并导入配置。正式签名包使用仓库 Actions 签名配置。

### Android 自带内核预览版

ARM64 设备可选择独立的 Chromium 150.0.7871.323 构建。安装包名为 org.mybrowser.full，能与 Lite 共存。Full 与 Compact 共用包名，每次 CI 预览签名可能不同，切换或升级前备份数据。请下载 mybrowser 开头的 ZIP，解压后安装里面的 APK。android-full.zip、android-compact.zip 供构建使用，不要安装其中的未签名文件。

- [Full 安装包](https://github.com/forever-zephyr/my_new_browser/releases/download/android-52757492077-1/mybrowser-android-arm64-full-preview.zip) 保留完整语言资源，约 199 MB。
- [Compact 安装包](https://github.com/forever-zephyr/my_new_browser/releases/download/android-52757508097-1/mybrowser-android-arm64-compact-preview.zip) 只保留英语、简体中文和繁体中文界面，约 175 MB。与 Full 使用相同的 libchrome.so。
- 通过 [Docker Hub](https://hub.docker.com/r/foreverzephyr/my-new-browser-engine) 复用的内核和不同的语言配置见 [构建指南](docs/ENGINE_IMAGES.md)。同一内核支持不同语言的网页。自带内核的安全更新需要更新整个应用。

独立版使用 Chromium 自带的 Android 界面与欢迎页，启动器显示 My Browser Full。它不包含 Lite 的 JNI 配置、WebDAV 和同款工具栏。下文自研 Android 界面说明只适用于 Lite。运行验证使用 ARM64 容器，模拟了厂商共享内存接口，未在实体手机上验证。

### Linux 解压示例

~~~bash
tar -xzf mybrowser-linux-x64.tar.gz
cd mybrowser-linux-x64
./mybrowser --version
./mybrowser -i https://example.org/
~~~

默认入口 mybrowser 是 musl 静态版，tar.gz 保留可执行权限。HTTPS 需要系统 CA 证书。可选的 mybrowser-glibc 依赖兼容 Ubuntu 24.04 的运行库与 libcurl。

## 使用桌面和手机界面

窗口标题或 Android 顶部显示构建版本。没有保存配置时，图形界面从本地新标签页启动。Windows 旧配置沿用原有首页或恢复会话逻辑，可在设置中调整。点击 ＋ 显示本地起始页，首次导航时再创建网页实例或发起阅读请求。输入 HTTP(S) 地址、域名或搜索词并回车，搜索词会提交给 DuckDuckGo。

- Windows 点击横向标签切换，中键或 × 关闭，右侧箭头列出所有标签。Ctrl+L 定位地址栏，Ctrl+T 新建，Ctrl+W 关闭，Ctrl+Tab 和 Ctrl+Shift+Tab 切换，Ctrl+1 到 Ctrl+8 选择标签，Ctrl+9 选末页。F5 刷新，Alt+左右方向键前进后退。点星号或 Ctrl+D 收藏。导入、导出和 WebDAV 在菜单的“配置与同步”中。
- Android 顶栏数字显示标签数，点按切换或关闭，长按关闭当前页。系统返回键优先返回上一页，无历史时可关闭多余标签。菜单里可刷新、前进、管理书签、查看内核。在“设置”中管理首页、缩放、脚本、配置和 WebDAV。

- 菜单可设置首页、导入或导出 JSON、同步 WebDAV。完整网页模式另可调整缩放和 JavaScript 设置。Windows 的 JavaScript 设置从新标签起生效。
- Win32 阅读版底部选择带编号的链接。它和 Linux CLI 只提取静态 HTML 的文本和常用链接，适合 UTF-8 文档。脚本生成页面、登录表单、复杂 DOM、视频和还原视觉排版请使用完整网页模式。
- Windows 将配置保存在可执行文件旁的 data/settings.json，CEF 的持久化数据位于 data/chromium/。更新时先退出程序，替换程序和运行库，保留 data/。不要同时启动两个实例写同一目录。系统加密的登录信息不保证跨设备可用。
- Android 的配置在应用私有目录，导入导出使用系统文件选择器。只同步显式的浏览偏好和书签，不同步 Cookie、密码、历史、缓存和页面内容。

### Windows 导入与备份

按 **Ctrl+, → 导入与备份**。导入前会显示书签总数和可新增数量，默认选择合并，按 Esc 可退出。建议先把备份存到程序 data 目录以外的可信位置。文件里的网址、标题和分组都是明文。

| 想做什么 | 操作与范围 |
|---|---|
| 从 Chrome 带走书签 | 在 Chrome 按 Ctrl+Shift+O，打开书签管理器右上角菜单，选择“导出书签”。回到本程序，点“从 Chrome 导出的 HTML 文件导入书签”。只合并网址、标题和最内层文件夹。 |
| 在两台 Windows 电脑之间迁移 | 在原电脑点“备份桌面配置”，到新电脑点“从备份导入”。选择替换可带走首页、书签与分组、缩放、脚本偏好、常用网站、主题、启动首页选择、受保护站点及性能设置。重启后全部生效。 |
| 与 Android Lite 或 Linux 交换配置 | 使用“导出跨端配置”和“导入跨端配置”。格式与原有 WebDAV 一致，只包含下文列出的五个字段。标题和文件夹属于桌面数据。 |

合并按完整网址去重，重复项保留本机标题和分组。Chrome 导入只识别逐行 UTF-8 书签导出格式，上限 16 MiB、64 层列表。只收录 HTTP(S)，跳过非网页链接与重复项，忽略图标，标题和分组各保留最多 128 个 UTF-8 字节。合并后最多 1000 个书签，settings.json 和 desktop.json 各限 512 KiB。按 **Ctrl+Shift+O** 或在地址栏输入标题查找，按 **Ctrl+Shift+B** 显示书签栏。

桌面备份不包含访问历史、会话、Cookie、密码、WebDAV 凭据、扩展文件和授权。替换会覆盖本机书签及所选格式的偏好，本机历史和会话恢复开关保留。已选“恢复上次打开的标签页”且有可恢复标签时，仍优先恢复本机标签。迁移扩展时请在新设备重新加载并核对权限。

[设置窗口](https://github.com/forever-zephyr/my_new_browser/releases/latest/download/windows-transfer.png) · [导入预览](https://github.com/forever-zephyr/my_new_browser/releases/latest/download/windows-import.png) · [验证记录](docs/analysis/desktop-transfer.md)

### Windows 首页搜索

[查看实际窗口截图](https://github.com/forever-zephyr/my_new_browser/releases/latest/download/windows-home.png) · [验证记录](docs/analysis/windows-ui.md)

直接点中央搜索框即可输入，按 Enter 或点击右侧箭头提交。要改用地址栏，按 Ctrl+L。Esc 清除首页草稿或恢复当前网址。每个空白标签页保留独立草稿，关闭后不写入磁盘。输入搜索词并提交会访问 DuckDuckGo，单击和输入不会发起搜索。

### Windows 完整版和 Compact 加载本地 Chrome 扩展

[查看扩展管理窗口截图](https://github.com/forever-zephyr/my_new_browser/releases/latest/download/windows-extensions.png)

1. 把可信的 Manifest V3 扩展解压到本地目录。建议放到程序旁的子目录中，路径不能包含逗号。
2. 按 **Ctrl+Shift+E**，也可点击工具栏的拼图图标或新标签页的 **本地扩展**。在管理窗口里选 **加载本地扩展**，打开该目录下的 `manifest.json`。
3. 核对名称、来源目录、API 权限、站点和内容脚本范围。确认后完全退出浏览器并重新打开。包中自带的 [阅读样式示例](examples/reading/) 默认关闭，启用它后访问 https://example.org/ 可看到蓝色标题。
4. 在左侧选中已登记的扩展，右侧会显示目录和权限。可停用、重新启用或移除记录。变更在重启后生效，移除记录会保留原文件。

**待确认** 表示清单已变化，核对新权限后再启用。**不可用** 表示目录或清单无法读取，请先恢复文件或移除记录。选择已登记目录会定位到原记录。确认页默认选中“取消”，如果确认期间清单发生变化，本次操作不会保存。

只加载自己信任的来源。扩展脚本有能力读取和更改匹配的网站。清单复核无法防止脚本文件单独被替换。请同时保护扩展目录和 `data/extensions.json`。该文件不会通过 WebDAV 同步。程序目录下的扩展使用相对路径，迁移时一并带上对应子目录。外部目录使用绝对路径。

已加载且声明 action 的扩展默认固定到工具栏。按 **Ctrl+Shift+E** 选中扩展，点击“从工具栏隐藏”或“固定到工具栏”，关闭管理窗口即可看到变化。隐藏后扩展继续运行，仍可从主菜单的“本地扩展”打开。停止运行请点“停用”并重启。临时标签不显示这些按钮。

点击扩展按钮可打开 default_popup 本地页面，按 Esc 关闭。窗口较窄时可从菜单打开。随包阅读示例包含弹窗。隔离测试还验证了 service worker、runtime.sendMessage 和 storage.local 读写。尚未模拟 action.onClicked 或 activeTab 授权。

支持范围以本项目 CEF 的扩展 API 为准。尚未接入 Chrome 网上应用店、CRX 安装和扩展自动更新。管理窗口显示的是下次启动的配置，单个扩展是否实际生效还取决于 Chromium 的校验和策略。静态阅读版不运行扩展。

## Linux CLI

以下示例把选定的 Linux 可执行文件命名为 mybrowser。命令输出写到标准输出，日志写到标准错误。

~~~bash
./mybrowser --version
./mybrowser --verison
./mybrowser -h
./mybrowser
./mybrowser -d -color -i --data-dir ./data https://example.org/
./mybrowser home https://example.org/
./mybrowser bookmark https://example.org/news
./mybrowser bookmarks
./mybrowser export settings.json
./mybrowser import settings.json
~~~

默认打开首页，首次默认为 https://example.org/ 。命令行可直接接网址或搜索词。交互模式下输入链接编号跳转，b 后退，r 刷新，* 切换收藏，q 退出。数据目录默认在执行文件旁，--data-dir 指定其他可写目录。-d、-debug、--debug、-v 开启详细日志。-color 单独启用终端颜色，重定向和 NO_COLOR 下保持纯文本。

## 配置和 WebDAV

~~~json
{
  "schema": 1,
  "home": "https://example.org/",
  "javascript": true,
  "zoom": 100,
  "bookmarks": ["https://example.org/news"]
}
~~~

配置只接受以上五个字段。大小上限 512 KiB，缩放为 50 至 200 的整数，最多 1000 个不重复的 HTTP(S) 书签。会被同步的 URL 可能包含私人信息，请只用可信的 WebDAV 空间。应用密码不进入 JSON。

在 WebDAV 服务端先建好父目录。填写**完整的 HTTPS 文件地址**，禁止嵌入凭据、查询参数和片段，不跟随认证重定向。使用 Basic 认证与独立应用密码，CLI 从环境读取。下例适用于 Bash。

~~~bash
export MB_DAV_URL=https://dav.example.org/personal/browser.json
export MB_DAV_USER=alice
read -rs -p '应用密码 ' MB_DAV_PASSWORD
export MB_DAV_PASSWORD
./mybrowser -d -color --data-dir ./data --dav "$MB_DAV_URL" sync
unset MB_DAV_PASSWORD
~~~

| 操作 | 行为 |
|---|---|
| sync | 远端文件首次不存在时创建。已同步过的设备以最后一次相同内容为基线，仅一端改变就采用该端。两端同时修改时停止并报告冲突 |
| pull | 显式用远端替换本地配置，适用于第二台设备首次接入 |
| push | 显式用本地替换远端配置，仍要求服务端通过条件写入检查 |

第一次连接已有且不同的远端配置时，先导出备份，再选 pull 或 push。创建使用 If-None-Match，更新要求强 ETag 和 If-Match。若服务端只返回弱 ETag、拒绝条件写入或发生并发修改，客户端会提示失败。同步由用户发起，不常驻轮询。

## 开发、验证与发布

- 共享逻辑在 src/core，Win32 窗口和 WinHTTP 适配在 src/win32，终端及 libcurl 适配在 src/linux。Android 的 Java 层调用 JNI，复用 C++ 的配置校验、地址解析、收藏和冲突决策。新增平台首先实现文件选择、网络传输及页面生命周期。
- 本地仓库只编辑源码。GitHub Actions 根据 v 开头的标签执行构建与测试，稳定版本通过后发布至本仓库的公开 Release。构建号由标签去掉 v 后注入，预览标签仅供验证。
- CI 在新目录解压各平台归档。Linux 用真实 Apache HTTPS WebDAV 验证双端同步，静态 ELF 必须没有 INTERP 和 NEEDED。Windows 静态版核对 DLL 导入并打开真实本地网页。Android 从 ZIP 内安装 APK，检查 ABI、签名、版本、系统 WebView 和模拟器 UI。独立 ELF 或 EXE 超过 20 MiB 时保留原件并生成 UPX 副本。ZIP、APK 和第三方共享库不作 UPX 处理。
- 正式 APK 需要 GitHub Actions Secrets 中的 KEY_JKS、ANDROID_KEY_PASSWORD、ANDROID_STORE_PASSWORD 和变量 ALIAS。仅向签名步骤注入，禁止把密钥提交到仓库。
- 阅读 [功能状态](features.md)、[第三方依赖](THIRD_PARTY.md)、[架构设计与后续方向](BROWSER_ARCHITECTURE.md)。设计文档里的 CEF Views 和 SQLite 是早期方案，当前实现使用 Win32 控件和小型 JSON 配置文件。

### 内核复用与 Android Full

Windows 应用构建已经复用固定 SDK。已启用 [Docker Hub 内核分发](docs/ENGINE_IMAGES.md)，按摘要取回同一份 SDK。Android Lite 继续使用系统 WebView。独立的 Android Full 面向 arm64-v8a，采用 Chromium 的原生 Android 界面，与 Lite 的设置和 WebDAV 分开。构建及验证进度见[专门记录](docs/analysis/android-full.md)。

### Windows 完整版下载

点击工具栏下载箭头或按 **Ctrl+J**，可以查看本次运行的下载、暂停、继续、取消和打开保存目录。下载由系统选择保存位置。开始后工具栏指示进度，不自动弹出管理器。清除记录保留磁盘上的文件。下载期间请保留来源标签，退出时会提示确认取消。下载列表不经 WebDAV 同步。

### Windows 历史与会话

按 **Ctrl+H** 可查找、删除或清空最近访问的 300 个不同网址，也可关闭记录。**Ctrl+D** 收藏当前页，**Ctrl+Shift+O** 管理书签，**Ctrl+Shift+T** 重开本次运行最近关闭的网页，最多保留 20 条。历史与会话窗口可勾选启动恢复，默认关闭。恢复时只加载选中页，其他标签以 Zz 标记，切换时才重新请求。

历史和会话用明文保存在 data/activity.json，可能包含完整的查询参数，请保护好便携目录。关闭记录不清除旧记录。清空历史仅清除本程序的访问列表和最近关闭记录，保留书签、打开的标签以及 Chromium 自己的缓存和站点数据。会话只恢复地址和选中位置，不保存表单、滚动位置和后退栈。

[查看星夜主题实测截图](https://github.com/forever-zephyr/my_new_browser/releases/latest/download/windows-night.png)

在 **菜单 → 设置 → 外观** 切换深色主题，选择保存在 data/theme.txt。仅改变浏览器主界面，网页和系统对话框保留原配色。**休眠后台标签** 会先提示确认，保留网址并释放后台页面。切换时重新加载，网页表单、播放进度等可能丢失。请先保存重要操作。下载中和加载中的 Chromium 标签会跳过。

### Windows 便携版更新

从包含 mb-update.exe 的完整压缩包启动，可在设置 → 工具与更新中检查更新，或明确启用自动更新。默认关闭自动更新，启用后每次启动检查本项目的 GitHub 正式版，下载并在退出后安装。需要系统自带的 tar.exe、可写的程序目录和足够的暂存空间。等待完成提示再打开程序。单独下载的阅读版 EXE 不含更新助手。

更新器核对发布附件的 SHA-256 和逐文件清单。上一个版本可用按文件生成的增量包，跨版本回退到完整包。修改过随包文件会阻止更新。请将自己的扩展放到独立子目录，保留 data，并在重要更新前备份。旧文件保留在 .mb-backup-*。信任来源是本项目的 GitHub 发布权限和 HTTPS，没有独立代码签名。

### Windows 标签操作

右键标签可固定、复制、单独休眠、关闭其他未固定标签或关闭右侧标签。完整版还提供单标签静音、同源网站图标和加载时停止按钮。拖动可在相同固定状态的标签间排序。开启会话恢复后保留固定状态。地址栏草稿独立于已提交的网址，Esc 恢复本页地址。localhost、127.0.0.1 与 [::1] 加端口可直接输入，默认使用 HTTP。

在 Windows 网页内按 Ctrl+F 或 F3 打开查找条，Enter 或 F3 跳到下一项，Shift+Enter 或 Shift+F3 返回上一项，Esc 关闭。阅读版在提取的文本中查找。完整版支持 Ctrl+加号、Ctrl+减号和 Ctrl+0，缩放偏好会保存。默认的 /favicon.ico 使用通用标签图标以避免重复探测。

### Windows 本地联想与标签搜索

在地址栏输入标题或网址片段，方向键选择候选，Enter 确认。直接按 Enter 仍按原始输入访问或搜索。Esc 收起并恢复当前网址。候选优先切换到已打开的标签，其次取书签和历史记录，最多 6 项。关闭历史记录后不会再用历史提供建议。按 **Ctrl+Shift+A**，或从标签列表打开“搜索标签页”，按标题和网址查找。

### 新标签页与书签栏

Windows 新标签页右下角的“自定义此页”可保存最多 6 个网站，也可从菜单进入。填写名称和网址，点“保存网站”。选中已有项目可改名或删除。可隐藏常用网站或切换为纯色背景。没有显示常用网站时保留首页和书签等原有入口。快捷方式只显示名称首字，不预取网页。

用 Ctrl+Shift+B 显示或隐藏书签栏。按 Ctrl+Shift+O 选择书签，填写文件夹名称后点“保存文件夹”。留空保存即移出文件夹。单层分组、常用网站和外观偏好在 data/desktop.json 中以明文保存，不随 WebDAV 发送。书签网址仍按原设置同步。

### 资源实测

[v1.3.0 正式包与测试记录](docs/analysis/desktop-optimization.md) · [标签栏截图](https://github.com/forever-zephyr/my_new_browser/releases/download/v1.3.0/windows-tabs.png) · [自动休眠截图](https://github.com/forever-zephyr/my_new_browser/releases/download/v1.3.0/windows-idle-sleep.png)

Windows 完整版同机交替五轮，新解压首页可见中位数由 v1.2.0 的 2859 ms 降至 110 ms，首次提交后需等待内核加载。启动至首个网页脚本回报为 3906 和 3719 ms，波动范围重叠。十个网站同时加载后为 513 和 512 MiB，未测到稳定下降。v1.3.0 手动保留最近三个网页后约 266 MiB。自动休眠另用真实一分钟验证，默认关闭。

另一组与 Chrome 159 的同机对照中，一个网页加八个空标签时，本项目约 152 MiB，Chrome 约 314 MiB。十站都加载后分别为 511 和 396 MiB。测量为本地短文与全部浏览器进程的私有提交内存，不能代表所有网站、物理常驻内存或续航。

[v1.2.0 实测](docs/analysis/chrome-ux-review.md) 中，Windows 完整版与 Chrome 159 同机交替五轮。一个网页加八个空标签的私有提交内存中位数约 149 和 327 MiB，十站加载完约 508 和 405 MiB。另一组 v1.2.0 十站全开 507 MiB，手动保留最近三页后降至 264 MiB。数据来自回环短文，实际结果取决于站点和设备。

[公开包验收](docs/analysis/desktop-transfer.md) 包含三种 Windows 增量升级与重启、真实 Chrome 导出和 1000 条中文书签联想。Compact 在重启后查询最后一个标题的同步处理时间中位数为 1.63 毫秒，不含屏幕绘制。查找期间测试站点没有收到请求。

[v1.1.0 与 v1.0.2 同机交替五轮](docs/analysis/chrome-ux-review.md)。首次导航至输入框脚本回报中位数从 1297 降至 1187 毫秒，后续导航仍为 219 毫秒。十站全开时 v1.0.2 为 507 MiB，v1.1.0 为 511 MiB，没有测到节省。v1.1.0 手动保留最近三页后由 511 降至 265 MiB。另一次与 Chrome 159 对照，十站全开分别为 521 和 401 MiB。测试使用回环短文页面，不能外推到真实站点和所有设备。

[v1.0.2 与 Chrome 159 五轮同机对照](docs/analysis/chrome-ux-review.md)中，一个网页加八个空标签时，全部进程私有内存中位数为 152 和 327 MiB。十个不同站点完全加载后为 515 和 402 MiB。首次导航到网页脚本回报分别需要 1157 和 750 毫秒。My Browser 手动休眠九页后降至 195 MiB，唤醒时需重载。使用的是本地测试网页，无法推断大型应用、视频和耗电表现。

[v1.1.0 正式版](https://github.com/forever-zephyr/my_new_browser/releases/tag/v1.1.0)使用与 v1.0.2 相同的内核。重新下载的 Windows 完整版和 Compact 各通过 40 次启动、脚本回报与退出，含各十次点击首页输入和回车。三种 Windows 版本均已验证从 v1.0.2 增量升级、保留数据和重新启动。测试无法覆盖所有机器与输入法。详见[验证记录](docs/analysis/desktop-parity.md)。

### Android 系统 WebView 版的后台标签

在标签列表点非当前网页旁的 Zz 并确认，保留网址并释放该 WebView。点休眠标签重新加载。仅对加载完毕的 HTTP(S) 网页显示此操作。菜单的“降低后台网页优先级”默认关闭，开启后系统内存不足时可能回收不可见的网页。请先保存表单，媒体播放可能中断。此功能只适用于 WebView 版。

### Windows 标签与地址栏

固定页在左侧只占一个图标位，隐藏关闭按钮。中键仍可关闭。右键可在右侧新建、复制或关闭左侧和右侧的未固定页。新建的普通页始终排在固定组之后。按 Ctrl+Shift+A 可按标题或网址找回被挤出可见范围的页面。搜索结果会标明固定、待加载和休眠状态。

| 快捷键 | 操作 |
|---|---|
| F6、Alt+D、Ctrl+L | 聚焦地址栏并选中内容。首次单击也会全选，拖动可局部选取 |
| Alt+Enter | 在新标签打开地址栏输入的地址或搜索，临时浏览继续使用临时标签 |
| Ctrl+PgUp、Ctrl+PgDn | 切换标签。指针在标签栏上时也可使用滚轮 |
| Ctrl+Shift+PgUp、Ctrl+Shift+PgDn | 在固定组或普通组内左右移动当前标签 |

Windows 完整版与 Compact 的首次无参数启动，如果解压目录尚无 data，可直接在本地首页输入、切换空白页和关闭窗口。首次提交网页或打开设置等工具时再启动 Chromium，期间可能需要等待数秒。已有配置时仍按原启动与恢复策略运行。[分段计时和验证](docs/analysis/desktop-optimization.md)。

按 Ctrl+Shift+E 打开本地扩展管理器，选中已加载的 MV3 扩展后可打开“扩展选项”。支持 options_ui.page 和 options_page，包括没有工具栏按钮的扩展。每次只打开一个扩展窗口，切换前请保存并关闭。选项页使用普通配置，在临时标签中不可用。与 Chrome 内置设置页的显示方式及可用 API 可能不同。

### Windows 资源与站点保护

**自动休眠默认关闭**。按 Ctrl+, → 性能 → 自动休眠，可选离开 1、10、30 或 60 分钟。保留最近浏览的三个普通网页，跳过固定、站点保护、未访问、临时、加载中、下载中及有地址草稿的标签。完整版还会跳过检测到表单键盘输入、非 GET 导航或摄像头、麦克风访问的页面。切回时重新加载，不保证保留所有表单和音视频进度。编辑文档、听音乐或开会前请固定标签或保护站点。更改时长会重新计时，关闭自动休眠会停止计时。

**同时读多个网站时**，按 **Ctrl+, → 性能 → 保留最近 3 个网页，休眠更早的…**。先确认数量再释放内存。按最近查看次序保留普通网页，拖动标签不影响顺序。固定、受保护、临时、未查看的后台页等会额外保留。此操作只执行一次。切回已休眠的标签会重新加载，可能丢失表单或播放进度，请先保存工作。

按 **Shift+Esc** 打开“标签页资源”。可切换标签、对选中站点开启保护或手动休眠后台网页。保护按协议、主机及端口生效，覆盖该来源下所有路径，保存在本地 desktop.json。它只阻止本应用的休眠操作。完整版的主任务可能共用进程，显示值不要相加。阅读版只显示提取文本的大小。

Windows 完整版的“标签页资源”窗口可选“节省内存，后台链接选中后再加载”。默认关闭。打开后，中键等方式新建的后台链接先保留网址，选中时才加载。受保护站点、前台链接和已加载网页保持原行为。例如先中键打开一批文章，再逐个阅读。第一次切换到待加载的标签需要等待网页响应。[查看资源窗口](https://github.com/forever-zephyr/my_new_browser/releases/download/v1.0.2/windows-resources.png)。

v1.0.2 五轮测试中，中键打开九个后台链接后，默认立即加载占用 485 MiB，选中后加载占用 148 MiB。后者此时尚未访问九个目标页面。首次选中到本地测试页脚本回报约 172 毫秒。实际等待时间随网站和网络变化。

### Windows 设置中心

[浅色设置](https://github.com/forever-zephyr/my_new_browser/releases/latest/download/windows-settings.png) · [深色设置](https://github.com/forever-zephyr/my_new_browser/releases/latest/download/windows-settings-night.png) · [性能选项](https://github.com/forever-zephyr/my_new_browser/releases/latest/download/windows-performance.png)

使用菜单 → 设置或按 Ctrl+, 打开启动与首页、外观、性能、隐私与网站、工具与更新、导入与备份。启动时可选择本地新标签页、首页或恢复上次标签。填写完整的 HTTP(S) 网址后点“保存网址”，保留首页按钮的目标。其他开关更改时立即保存。关闭历史记录只影响后续记录和历史联想，已保存的历史、会话和网站数据仍可能保留。

Windows 完整版使用 Ctrl+Shift+N 打开临时标签。标题和标签会有“临时”标识。临时页里的 Ctrl+T、复制和中键链接仍在临时会话中。从菜单选择“新普通标签页”回到普通模式。所有临时标签共享一份独立的内存存储，关闭最后一个后结束。已下载的文件、当前进程中的下载列表、手动更改的偏好和网络服务端日志可能保留。临时浏览没有匿名联网功能。

完整版加载 HTTPS 或本地回环网页后，可从菜单 → 当前网站权限，或设置 → 隐私与网站进入。可查看通知、麦克风和摄像头状态，选择阻止或恢复默认。更改后刷新网页。恢复默认会清除此来源的对应例外，系统和企业策略仍可能限制权限。

### 登录偏好

Windows 完整版普通标签下的“设置 → 隐私与网站”提供 Chromium 的保存密码提示和自动登录偏好。内核或系统策略不允许修改时，相关选项不可用。关闭保存提示不会清除已经保存的密码，也不会关闭填充。请勿将浏览器的便携数据目录作为跨机密码备份。

### 已加载的同站标签（实验功能）

Windows 完整版在 **Ctrl+, → 性能** 下可以勾选“尝试复用同站网页进程”，重启后生效。适合经常打开同一网站多篇文章时试用。它默认关闭，不会推迟加载或主动休眠页面。内核仍会决定是否复用。共用进程的页面可能互相拖慢或一起停止响应，重度网页建议保留默认设置。只想先收集链接时可以单独选“后台链接选中后再加载”。

在 [v1.0.2 完整版五轮同机对照](docs/analysis/chrome-ux-review.md) 中，十个同站网页都已加载时，进程总数从 15 降至 10，私有内存中位数从 514 降至 386 MiB。此收益不适用于不同站点，重脚本网页需要单独测试。

### Windows Compact

v1.2.0 的 Compact 下载约 223 MB，比完整版少约 14.4 MB，解压后少 49.1 MiB。mybrowser-windows-compact-x64.zip 包含与完整版相同的 Chromium、V8、沙箱和扩展功能，内核的界面语言包只保留英语、简体中文、繁体中文。完整解压到新目录后打开 mybrowser.exe。需要其他界面语言资源请选 cef 包。两种包分别升级，不要把一个版本直接覆盖解压到另一个版本的目录。
