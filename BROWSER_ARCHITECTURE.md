# 个人轻量浏览器设计指南

> **实施更新**　当前 Windows 版本改用原生 Win32，Linux 为 CLI，Android Lite 复用系统 WebView，Full 和 Compact 独立携带 Chromium。本文保留早期选型和性能实验设计，实际交付范围见 [README](README.md) 和 [功能清单](features.md)。

## 当前实现和实测

Windows 完整版由原生宿主和独立 CEF SDK 组成。[内核构建说明](docs/ENGINE_BUILD.md)记录从公开源码到 SDK 的工作流、应用复用方式和验证范围。阅读版、Linux CLI 与 Android 系统 WebView 不需要此 SDK。

内核任务从 GN 生成的 Ninja 依赖图提取 C/C++ 编译单元。每台构建机重新同步固定源码和工具，只复用同一次运行中通过编译命令与 SHA-256 校验的对象文件。最终任务执行链接与 SDK 打包。应用任务从独立环境解压 SDK，构建并启动浏览器，核对 ENGINE.json 和实际脚本请求。

Windows 在主窗口内用系统 GDI 局部超采样绘制矢量图标、山景、标签和工具栏。地址栏和首页搜索各用独立的原生 EDIT 控件。原生标签记录只保存标识、标题等状态。第一次导航由 CEF 异步创建网页，或由阅读版启动 WinHTTP 请求。切换已加载页面只处理前后两个网页窗口，关闭沿用 CEF 的未保存提示。Android Lite 用同一份原生起始页展示空标签，第一次导航时才构造 WebView，切换只暂停和移除视图，关闭时才销毁。配置在更新时解析并建立书签索引。两端都没有添加新闻流、账号、预加载服务或自动丢弃后台网页的策略。

当前完整包将网页作为 Win32 子窗口嵌入，选用 CEF 的 Chrome 运行模式。由 CEF 管理页面关闭生命周期，宿主在 OnBeforeClose 释放引用。启动器将相同 DLL 加载到多个进程。界面库按 SDK 配置延迟加载，画刷在主进程创建。主进程只对预先列明的运行文件设置 Chromium 安装文件能力，不向程序目录和 data/ 递归授权。

### Windows 配置迁移

Win32 的设置与菜单共用 src/win32/migration.inl。仅在用户选择文件后读取，读取缓冲区按实际文件大小分配。跨端 JSON 继续由 Config 管理。src/core/profile.cpp 维护独立的 mybrowser-desktop schema 1，包含共享设置、Desktop、主题和启动首页选择。书签标题与单层分组按网址存放，删除或替换后修剪失效键。用户的历史、会话、账号和扩展登记表不进入备份。

src/core/bookmark_html.cpp 按 Chromium 导出的 DL、H3、A 行解析，使用有界文件夹栈，按完整 URL 去重。只提取文本与 HTTP(S) 地址，忽略图标，不创建渲染器。确认合并时仅给新网址带入标题和分组。完整恢复保留本机历史和会话，启动选择单独应用。写入前准备所有新旧内容，分文件原子替换，失败后逆序回滚已完成项。断电或回滚本身失败仍可能留下部分更改。测试入口见 [桌面迁移验收](docs/analysis/desktop-transfer.md)。

### Windows 搜索与本地扩展

首页搜索、工具栏和标签仍在宿主进程中运行。首次点击由编辑框直接处理，焦点消息仅重绘边框。每个空白标签在内存保存一份输入。回车携带标签标识提交，在宿主消息循环中核对标签和输入框可见性。输入法组合期间不拦截确认键。回车和箭头共用去边空白、URL 判断、UTF-8 查询编码和导航路径。

完整网页模式使用 src/win32/extensions.cpp 管理本地解包目录。审批时保存路径、启用状态和标准化的 JSON 清单，最多 16 项，文件总长上限 512 KiB。启动时重新读取清单、检查版本和一致性，将通过的路径交给 CefApp 的浏览器进程回调。使用 disable-field-trial-config 退出上游测试实验组合。外部命令行选项仍禁用，使用 CEF 原有沙箱。目录丢失或清单变化时跳过加载。用户需要保护本地文件，因为这不是扩展签名机制。扩展目录和登记文件不进入共享配置。

扩展管理与权限确认采用 src/win32/extensions.rc 中的原生对话框，资源编入浏览器 DLL。确认页展示来源与可滚动的权限列表。确认后重新读取清单，比对通过才原子保存。移除记录不删除源文件。管理窗口操作时重新读取清单，权限变化需要重新确认。扩展工具栏偏好 pinned 缺省为真，只影响已加载的按钮。布局只为可见的固定项分配空间，图标到首次显示才解码。启用和停用仍由重启后的 CEF 加载流程处理。

验证入口为 tests/windows_search.py、tests/windows_extension_ui.py 和 tests/windows_extensions.py。测试通过系统文件选择器登记只匹配本地 HTTP 服务的内容脚本。网页读取 DOM 标记，分别回报修改后和未修改的结果。详细验证范围见[Windows 记录](docs/analysis/windows-ui.md)。

### Windows 新标签对照

[原实现](https://github.com/forever-zephyr/my_new_browser/actions/runs/52464344918)和[改动后](https://github.com/forever-zephyr/my_new_browser/actions/runs/52465469905)均使用 Windows 2022 CI，解压发布格式的包，配置同一个本地、禁用缓存的 HTTP 页面。首个页面加载后等 2 秒采样，新建 8 个标签，最后一个就绪后等 3 秒再采样。统计同路径 mybrowser.exe 进程的 PrivateMemorySize64 之和。旧版等待各首页加载完成，新版等标签出现，随后另行验证主动导航和 V8 脚本。

| 模式 | 新增首页请求 | 进程数变化 | 私有提交内存增量 |
|---|---:|---:|---:|
| CEF 原实现 | 8 | 6 → 14 | 178.21 MiB |
| CEF 本地新标签 | 0 | 6 → 6 | 0.39 MiB |
| 阅读版原实现 | 8 | 1 → 1 | 0.18 MiB |
| 阅读版本地新标签 | 0 | 1 → 1 | 0.02 MiB |

这组旧版数据使用上游 SDK。两次运行使用不同的托管机器，每项为单次观测。这里的私有提交内存与物理常驻内存不同。收益来自不加载尚未使用的首页，不能外推到打开相同数量的真实网站后的占用、页面加载速度或 JavaScript 性能。CEF 进程仍需执行框架初始化。Android 仅验证界面与按需加载行为，未测量内存收益。

## 早期技术选型草案

以下内容保留当时的调研和可选方向，实际平台范围以本文开头为准。

首版建议在 **Linux 上用 C++20、CEF Views 和 Alloy 风格的网页视图**做一个桌面浏览器。用 CMake 和 Ninja 构建，SQLite 保存书签、历史和会话。窗口与网页都交给 CEF 管理，暂不引入 Qt。先验证日常浏览、中文输入和多标签恢复，再决定哪些地方值得深入 Chromium。

这条路线优先照顾桌面端的网页兼容性、跨平台复用和自定义标签管理。代价是需要随应用分发 Chromium 运行库，并持续更新。如果最看重安装包大小，优先看[系统 WebView 方案](#engines)。

**最值得先做的实验**是保存 50 个标签后重启浏览器。界面立即显示 50 个标签的标题，只加载上次选中的网页。分别测量窗口可操作时间、总内存和第一次切换到未加载标签的延迟。这个实验能同时说明节省了什么，以及把多少等待时间留到了下一次点击。

## 目录

1. [怎么定义轻量，为什么选这套技术](#goals)
2. [从输入网址到屏幕显示](#navigation)
3. [进程、线程与渲染管线](#processes)
4. [浏览器引擎和多端路线](#engines)
5. [桌面界面、CEF 风格与渲染方式](#desktop)
6. [项目分层与核心接口](#modules)
7. [标签页休眠、释放与恢复](#tabs)
8. [网络过滤、用户数据与权限](#data)
9. [性能测试与优化顺序](#performance)
10. [工程目录与开发里程碑](#roadmap)
11. [官方文档和源码阅读顺序](#references)

<a id="goals"></a>

## 1. 怎么定义轻量，为什么选这套技术

“轻量”有几种不同含义。先选出你最在意的两三项，技术路线就容易判断了。

| 目标 | 优先采取的措施 | 需要接受的代价 |
|---|---|---|
| 安装包小 | 复用系统 WebView 或共享运行时 | 各端引擎版本和接口不同 |
| 冷启动快 | 推迟加载后台页面、历史索引和非必要服务 | 第一次使用某些功能时会有延迟 |
| 大量标签占用低 | 将标签记录与网页实例分开，按需创建和释放 | 被释放的网页需要重新加载 |
| 后台省电 | 减少定时唤醒和后台页面活动 | 要保护音乐、通话和实时任务 |
| 网页交互流畅 | 保留硬件加速，减少主线程阻塞和多余脚本 | 需要针对实际页面测量 |
| 长期维护省力 | 少改内核，复用上游发布版本 | 一部分内核级功能暂时无法控制 |

**首版的取舍**是优先优化多标签内存、启动速度和空闲 CPU，同时保留桌面 Chromium 兼容性。CEF 自带的 Views 能省去一套独立 UI 依赖。单凭移除 Qt 无法推断总内存能省多少，更无法据此推断 JavaScript 会快多少。

<a id="navigation"></a>

## 2. 从输入网址到屏幕显示

以在地址栏输入 `https://example.com/` 为例。图中展示一次典型导航，实际执行时，资源下载、解析和绘制会交错进行。

```text
地址栏 → 识别网址或搜索词 → 浏览器主进程发起导航
                              │
                 缓存、Service Worker 等可能直接响应
                              │ 需要联网时
                 DNS、连接复用或建连、TLS、HTTP
                              │
                       接收响应并提交导航
                              │
              ┌───────────────┼───────────────┐
          HTML → DOM      CSS → 样式规则     JS → V8
              └───────────────┼───────────────┘
                    样式计算 → 布局 → 绘制
                              │
                       光栅化 → 合成 → 显示
```

| 组件 | 负责什么 | 直接影响的体验 |
|---|---|---|
| 浏览器主进程 | 导航、窗口、权限、页面生命周期 | 输入网址、开关标签、弹窗 |
| Chromium 网络栈 | 连接、证书验证、HTTP 缓存、Cookie | 页面何时开始收到数据 |
| Blink | HTML、CSS、DOM、布局及众多 Web API | 页面结构、文字排版、点击行为 |
| V8 | JavaScript 和 WebAssembly | 脚本计算、事件处理、应用逻辑 |
| Skia | 绘图与光栅化相关工作 | 文字、图片和图形如何变成像素 |
| 合成器与 Viz | 组合页面和浏览器提交的画面 | 滚动、动画和最终显示 |

### 为什么单独用 V8 无法构成浏览器

V8 能执行表达式、函数和 WebAssembly 模块。网页里的 `document.querySelector()` 要访问 DOM，`fetch()` 需要网络和权限机制，`setTimeout()` 依赖宿主的任务调度。Chromium 将这些能力和 V8 连接起来。

V8 会根据运行情况在 Ignition 字节码解释器、Sparkplug 基线编译器、Maglev 和 TurboFan 等优化层级之间选择。并非每个函数都会经历全部阶段。即使把某段计算速度提高一倍，如果用户正在等待服务器响应或图片解码，页面也可能几乎没有变化。

**定位卡顿时先看时间花在哪里。** 地址栏输入时窗口卡住，先查应用 UI 线程。网页按钮点击后迟迟没反应，查渲染主线程的长任务。页面一直白屏，先看网络请求和首屏依赖。滚动不连续，再看布局、绘制、光栅化和合成。

<a id="processes"></a>

## 3. 进程、线程与渲染管线

### 进程怎样协作

```text
浏览器主进程    窗口、导航、权限、资源调度
    ├── 渲染进程 A    Blink、V8、页面主线程及合成线程
    ├── 渲染进程 B    其他站点或跨站框架
    ├── 网络服务      连接池、HTTP、缓存、证书验证
    ├── GPU 进程      图形资源、光栅化及合成相关工作
    └── 辅助服务      音频、存储等，按平台和配置变化
```

Chromium 内部使用 Mojo 等机制通信。嵌入 CEF 时，应用通常使用 CEF 回调和进程消息接口。主进程负责协调，渲染进程中的网页代码不能直接获得宿主的文件或系统权限。

**一个标签页不等于一个进程。** 跨站 iframe 可能让一个标签使用多个渲染进程，满足条件的页面也可能共享进程。关闭一个页面后，进程和缓存可能继续存在。内存评估要覆盖整个进程树。

### 应用自己负责哪些线程

| 执行位置 | 适合做 | 避免做 |
|---|---|---|
| CEF UI 线程 | 更新控件、切换标签、处理页面创建和关闭 | 同步读写数据库、等待网络 |
| CEF IO 线程 | 查询已编译的内存规则，快速返回请求决策 | 每个请求查一次磁盘、现场解析整份规则 |
| 后台工作线程 | 加载图标、编译规则、计算统计信息 | 直接修改 CEF 视图 |
| 数据库任务队列 | 事务、批量写入、迁移、查询 | 让界面线程等待写入完成 |

优先复用 CEF 消息循环及 `CefTaskRunner`。回调在哪个线程执行，以锁定版本的头文件为准。后台任务完成后把结果投递回正确线程。用稳定的标签 ID 和实例代号识别过期回调，避免已关闭页面的标题覆盖新页面。

### GPU 加速是否值得保留

默认保留 GPU 合成、可用的硬件视频解码和浏览器原有的加速路径。静态网页、视频播放和快速滚动的瓶颈不同。遇到驱动问题时按设备做对照测试，记录 CPU、掉帧、功耗和 GPU 占用，再决定是否需要回退。

<a id="engines"></a>

## 4. 浏览器引擎和多端路线

| 技术路线 | 主要平台 | 网页引擎 / 脚本引擎 | 适用情况与代价 |
|---|---|---|---|
| **CEF** | Linux、Windows、macOS | Blink / V8 | 桌面端共用 C++ 接口，需分发并更新运行库 |
| WebView2 Evergreen | Windows | Blink / V8 | 可复用共享运行时，受公开 API 和运行时版本约束 |
| WebKitGTK | Linux | WebKit / JavaScriptCore | 易接入 GTK 生态，需验证发行版依赖和网站兼容性 |
| WKWebView | macOS、iOS | WebKit / JavaScriptCore | 系统集成好，与 Chromium 的行为有差异 |
| Android WebView | Android | 通常为 Blink / V8 | 自身包体小，需适配不同 WebView 版本 |
| GeckoView | Android | Gecko / SpiderMonkey | 可构建独立浏览器，应用需要携带引擎 |
| Qt WebEngine | 主流桌面平台 | Blink / V8 | 已有 Qt 应用接入方便，增加 Qt 部署依赖 |
| Chromium 源码 | 桌面、Android 等 | Blink / V8 | 可深入修改调度和产品功能，构建、升级、回归成本最高 |

### 推荐的多端组合

- **Linux、Windows、macOS** 先共用 CEF Views 和 C++ 业务层。操作系统专属功能通过少量平台代码接入。
- **Android** 使用 Kotlin、Android Views 和 Android WebView，通过 JNI 复用适合共享的 C++ 逻辑。
- **iOS** 使用 Swift、UIKit 和 WKWebView，通过 Objective-C++ 或合适的互操作层复用核心逻辑。

书签、会话格式、过滤规则和资源策略可以共享。输入法、权限提示、下载交互、页面生命周期和系统存储按平台实现。iOS 方案使用 JavaScriptCore，因此这套组合无法保证全平台统一 V8。

### 什么时候改走 Chromium 源码路线

如果必须复用完整 Chrome 产品功能，可以评估从 `chrome/` 产品层裁剪。如果需要自行定义浏览器宿主并控制更底层的网页生命周期，可以从 `content/shell/` 学习 `WebContents`、`BrowserContext` 和 `NavigationController`。

建议先写下具体受阻的能力、可重现的性能问题和预期收益，再评估是否值得长期维护补丁。直接修改 V8 还需要证明瓶颈确实在脚本引擎内。

<a id="desktop"></a>

## 5. 桌面界面、CEF 风格与渲染方式

这部分有三个独立选择，分别决定窗口由谁管理、网页视图使用哪些能力、像素如何到达屏幕。

### 5.1 界面框架

| 界面方案 | 优点 | 主要工作量 |
|---|---|---|
| Win32、AppKit、GTK 等平台方案 | 系统交互和外观更容易贴合各平台 | 各端分别维护窗口、控件和嵌入逻辑 |
| **CEF Views** | 复用 Chromium 的跨平台 C++ UI 体系，无需额外部署 Qt | 自行组合标签栏、导航栏和页面容器 |
| Qt Widgets + CEF | 控件成熟，复杂设置界面开发方便 | 处理两套框架的集成与部署 |
| 手写绘制和输入系统 | 高度自定义 | 中文输入法、选区、字体、高 DPI、无障碍和焦点都要处理 |

CEF Views 使用 Chromium 的 UI 体系。若你要求每个平台都采用系统自带控件，应选第一行。若目标是减少独立依赖，同时复用大部分桌面代码，选 CEF Views。

### 5.2 Runtime Style

CEF 官方接口对同一个 Views 窗口内的网页视图组合有明确限制。

| 窗口风格 | 可容纳的网页视图 |
|---|---|
| Chrome | 最多一个 Chrome 风格的 BrowserView，还可以容纳多个 Alloy 风格的 BrowserView |
| Alloy | 只能容纳 Alloy 风格的 BrowserView，可以有多个 |

推荐从 **Alloy 窗口 + Alloy BrowserView** 开始。这样可以自己控制标签栏和页面容器。选择 Alloy 并不会自动缩小 Chromium 二进制文件。

```text
CefWindow
└── CefPanel
    ├── 标签栏       自定义标签、关闭按钮、新建按钮
    ├── 导航栏       前进、后退、刷新、CefTextfield、菜单
    └── 内容容器     切换当前可见的 CefBrowserView
```

### 5.3 窗口化与离屏渲染

普通桌面浏览器优先使用窗口化渲染。需要把网页贴进游戏场景、专用图形界面或自定义纹理时，再考虑离屏渲染（OSR）。

以 1920 × 1080、每像素 4 字节、每秒 60 帧为例，若每一帧都通过 CPU 传递整张画面，原始像素量约为 **498 MB/s**。实际传输量取决于更新区域和共享纹理等机制。这个估算能说明为什么要避免无谓的整帧复制。

**Linux 注意事项**　CEF 自己创建顶层 Views 窗口，与嵌入外部 Wayland 父窗口是两种场景。锁定 CEF 版本后，分别验证 Wayland 和 X11/XWayland 下的中文输入、菜单、剪贴板、多屏缩放与窗口关闭。上游进展见 [Wayland 嵌入跟踪项](https://github.com/chromiumembedded/cef/issues/2804)。

<a id="modules"></a>

## 6. 项目分层与核心接口

建议把业务逻辑放在不依赖 CEF 头文件的 C++ 模块里。桌面首版只实现一个 CEF 后端，后续接入移动端时再根据实际差异扩展接口。

```text
桌面 CEF Views       Android 原生 UI       iOS 原生 UI
      └───────────────────┼────────────────────┘
                   共享 C++ 业务层
          标签、会话、收藏、规则、资源策略
                          │
                页面命令与异步事件接口
             ┌────────────┼────────────┐
            CEF      Android WebView   WKWebView
```

| 模块 | 持有的数据和职责 |
|---|---|
| BrowserManager | 启动、窗口、引擎初始化、全局退出顺序 |
| TabManager | 标签 ID、排序、当前选中项、页面实例关联 |
| SessionManager | 最近一次会话、异常退出恢复、延迟加载 |
| ResourceManager | 内存压力、候选标签排序、保护条件和释放决策 |
| ProfileManager | 用户配置空间、浏览上下文、隐私窗口 |
| RuleEngine | 站点白名单、资源匹配、规则快照 |
| Storage | SQLite 事务、查询、迁移和批量写入 |
| EngineAdapter | 把通用命令转换为具体引擎调用，将回调转换为业务事件 |

### 一个最小的页面接口

以下 C++ 片段说明接口边界，省略具体引擎和错误处理。

```cpp
#include <cstdint>
#include <string>

enum class PageState {
    Unloaded, Loading, Live, Closing, Discarded, Crashed
};

struct TabRecord {
    std::uint64_t id{};
    std::uint64_t generation{};
    std::string url;
    std::string title;
    PageState state = PageState::Unloaded;
    bool pinned = false;
    bool keep_alive = false;
};

class IBrowserPage {
public:
    virtual ~IBrowserPage() = default;
    virtual void Navigate(std::string url) = 0;
    virtual void GoBack() = 0;
    virtual void GoForward() = 0;
    virtual void Reload() = 0;
    virtual void Stop() = 0;
    virtual void SetVisible(bool visible) = 0;
    virtual void RequestClose() = 0;
};
```

当前选中的标签由窗口保存。页面是否存在、是否选中、是否正在播放音频分别记录，这样后台播放和选中但仍在加载的情况都能表示。

页面创建、导航、关闭和崩溃通过异步事件返回。每次重建页面时增加 `generation`。例如标签 17 曾经释放过一次，旧实例迟到的标题更新带着第 1 代编号，当前实例已经是第 2 代，业务层就可以忽略旧标题。

### CEF 接口速查

| 要办的事 | 首先查看 |
|---|---|
| 初始化应用、处理子进程 | `CefApp`、`CefExecuteProcess`、`CefInitialize` |
| 创建窗口和网页 | `CefWindow`、`CefBrowserView`、`CefClient` |
| 导航、前进、后退 | `CefFrame`、`CefBrowser` |
| 标题、地址、加载进度 | `CefDisplayHandler`、`CefLoadHandler` |
| 弹窗、创建、关闭 | `CefLifeSpanHandler`、`CefBrowserHost` |
| 导航与子资源过滤 | `CefRequestHandler`、`CefResourceRequestHandler` |
| 下载和权限 | `CefDownloadHandler`、`CefPermissionHandler` |
| 用户数据隔离 | `CefRequestContext` |
| 调度到指定线程 | `CefTaskRunner`、`CefPostTask` |

<a id="tabs"></a>

## 7. 标签页休眠、释放与恢复

### 从恢复 50 个标签开始

假设上次退出时打开了 50 个页面，当前选中第 8 个。下次启动按以下顺序处理。

1. 从 SQLite 读出窗口、标签顺序、标题、URL 和选中项。隐私窗口不参与恢复。
2. 创建标签栏，显示全部 50 条记录。先只为第 8 个标签创建网页实例。
3. 用户第一次点击第 20 个标签时，立即切换选中状态，显示加载反馈，再创建其网页实例。
4. 保留最近访问的页面。内存紧张时，优先评估久未访问且允许重载的页面。
5. 首次切回已释放的页面时重新导航，同时记录等待时间和恢复失败情况。

这个例子只说明创建了多少网页实例。实际产生多少进程、节省多少内存，必须测量。

### 隐藏、冻结和释放有什么区别

| 操作 | 网页状态 | 切回时的代价 |
|---|---|---|
| 隐藏 | 网页仍然存在，后台活动可能被引擎节流 | 通常只需切换视图 |
| 冻结 | 暂停部分可冻结任务，页面状态通常仍驻留 | 需要恢复调度，具体取决于引擎 |
| 释放 | 关闭实例，保留可恢复的标签记录 | 重新加载，内存中的应用状态可能丢失 |
| 延迟创建 | 尚未加载该网页 | 第一次访问时才加载 |

CEF Views 可以通过 `CefView::SetVisible()` 控制可见性。`CefBrowserHost::WasHidden()` 只适用于禁用窗口渲染的场景。不要将它用于普通窗口化页面，也不要把隐藏计为冻结成功。Chrome 产品层的完整标签管理能力不能假定在 CEF 中都有对应接口。

### 释放前的判断顺序

1. **先排除受保护页面。** 当前标签、用户指定常驻、播放音视频、通话、上传、编辑中的页面，以及无法安全重放的表单提交都应优先保留。
2. **无法判断时保守处理。** 应用并不能可靠识别所有网站的未保存状态。首版可从手动释放或允许自动重载的站点清单开始。
3. **再按使用情况排序。** 结合最后访问时间、最近切换频率、重载成本和系统内存压力选择候选。保留数量根据设备实测调整。
4. **逐步回收。** 每次只处理少量候选，等待引擎完成关闭，再重新观察系统压力，避免一次释放过多。
5. **提供常驻开关。** 让使用者可以明确保护在线文档、后台任务和重要会话。

### 关闭是一个异步过程

```text
Live → 保存恢复信息 → Closing → 收到 OnBeforeClose → Discarded
                       └── 用户取消关闭或页面仍在使用 → 保留实例
Discarded → 用户重新选中 → Loading → Live
```

应用应允许网页正常处理离开提示。仅发出关闭请求时，不能立即销毁关联数据。以 `OnBeforeClose` 作为实例即将销毁的确认，区分“释放页面但保留标签”和“用户删除整个标签”。如果关闭过程中用户又切回该标签，应在关闭结果确定后再决定是否重建，避免出现两个实例。

只保存 URL、标题和滚动位置，无法恢复完整的 JavaScript 堆、撤销历史、上传进度或所有前进后退记录。对提交订单等操作，避免自动重放请求。

<a id="data"></a>

## 8. 网络过滤、用户数据与权限

### 8.1 请求过滤

网页网络请求沿用 Chromium 的连接池、缓存、Cookie 和证书验证机制。应用在公开回调中决定是否允许资源加载，避免额外维护一套网页网络栈。

```text
请求 → 站点例外规则 → 域名与资源类型判断 → URL 规则 → 允许或取消
```

第一版用哈希集合和按域名标签划分的后缀规则即可。需要匹配大量关键词时再评估 Aho-Corasick，复杂表达式可以评估 RE2。是否值得引入这些依赖取决于规则量与实测开销。

- 在后台解析规则，生成只读快照。更新成功后整体替换，失败时沿用上一版。
- `OnBeforeResourceLoad` 通常运行在 IO 线程，尽量只做内存查询。来自 Service Worker 等来源的请求可能没有关联的浏览器或框架对象。
- 提供按站点暂停过滤的入口。登录、支付、验证码和媒体播放应进入兼容性测试清单。
- 比较性能时分别测量关闭过滤和启用过滤的结果，以区分引擎差异与少加载资源产生的收益。

### 8.2 用户配置和存储

| 数据 | 推荐保存位置 |
|---|---|
| Cookie、HTTP 缓存、IndexedDB、网站本地存储 | 引擎管理的独立配置目录 |
| 书签、历史、访问次数、会话、下载记录 | 应用 SQLite 数据库 |
| 界面偏好、快捷键、简单设置 | 配置文件或 SQLite，选择一个权威来源 |
| 机密凭据 | 操作系统凭据库或适合平台的受保护存储 |
| 隐私窗口 | 独立的临时浏览上下文，不写入普通业务历史和恢复记录 |

CEF 通过 `CefRequestContext` 管理浏览上下文。普通与工作配置应使用不同的持久化目录，遵守当前版本的根缓存路径约束。SQLite 可以采用 WAL、批量事务和独立写入队列。不要直接修改 Chromium 的内部数据库。

隐私模式仍要考虑下载文件、应用日志和系统级记录。需要明确说明哪些内容会留在设备上，日志默认避免记录完整查询参数和敏感页面内容。

### 8.3 权限与更新

- 摄像头、麦克风、定位和通知权限按来源管理，弹窗中明确显示申请网站，并允许撤销。
- 保留沙箱、站点隔离、证书验证和正常的多进程架构。网页调用宿主功能时只提供必要接口，检查来源和参数。
- 发布包记录 CEF 与 Chromium 版本。升级时回归导航、输入法、下载、会话恢复和权限流程。自用浏览器也需要及时更新内核。

<a id="performance"></a>

## 9. 性能测试与优化顺序

**目前没有实测结果。** 不能从去掉 Qt、选择 Alloy 或减少网页实例数量，直接推算相对 Chrome 的提速比例。尤其是 Chrome 本身也可能延迟恢复或回收后台标签。

### 9.1 如何做一次公平的对照

1. 固定机器、系统、电源模式、屏幕缩放、网址集合和网络条件。使用 Release 构建，记录 Chromium 主版本、GPU 后端和启动参数。
2. 同时准备两个对照。用同一 CEF 版本的最小示例观察应用额外开销，用日常配置的 Chrome 比较最终体验。记录 Chrome 的内存节省设置。
3. 将冷启动和热启动分开。固定起点和终点，例如从启动进程到地址栏能接受输入。首次内容绘制与可交互时间单独记录。
4. 先使用固定的本地测试页控制波动，再用真实网站验证。每个场景重复多次，记录中位数；样本足够时再报告 P95，保留异常和失败次数。
5. 每次只改变一个因素。比较延迟加载时保持过滤规则一致，比较过滤效果时保持恢复策略一致。

### 9.2 测试清单

| 场景 | 主要指标 | 不能忽略的代价 |
|---|---|---|
| 空白页启动 | 窗口可交互时间、进程树总内存 | 是否把全部工作推迟到第一次输入 |
| 恢复 50 个标签 | 可操作时间、首个内容出现时间、峰值及稳定内存 | 第一次切换未加载标签的延迟 |
| 10 个已加载页面轮换 | 标签切换延迟、重载次数 | 是否频繁回收刚访问过的页面 |
| 静置 30 分钟 | CPU 时间、唤醒次数、内存变化 | 音乐或后台任务是否中断 |
| 滚动和播放视频 | 掉帧、CPU、GPU、功耗 | 驱动兼容性和视频质量 |
| 文档编辑、表单、通话 | 数据完整性、误释放次数 | 对未保存内容的影响 |
| 长时间反复开关页面 | 稳定内存、进程数、句柄或文件描述符数量 | 资源是否持续增长 |

Linux 优先汇总同一时刻整个进程树的 PSS，另看私有内存和 GPU 占用。直接累加 RSS 容易重复统计共享页。内存下降比例可按 `(对照值 - 实验值) / 对照值 × 100%` 计算，并同时报告原始数值。

### 9.3 首轮实验记录表

| 指标 | Chrome | 最小 CEF 示例 | 自研版 | 备注 |
|---|---|---|---|---|
| 冷启动至可输入（ms） | 待测 | 待测 | 待测 | 标明冷启动条件 |
| 空白页总 PSS（MiB） | 待测 | 待测 | 待测 | 同等静置时间 |
| 恢复 50 个标签后的总 PSS（MiB） | 待测 | 不适用 | 待测 | 同时记录实际加载数 |
| 已驻留标签切换（ms） | 待测 | 不适用 | 待测 | 切换至页面可见 |
| 被释放标签恢复（ms） | 待测 | 不适用 | 待测 | 切换至内容可交互 |
| 静置 30 分钟的 CPU 时间（s） | 待测 | 待测 | 待测 | 进程树累计值 |

### 9.4 工具与优化次序

| 现象 | 首选工具 | 优先检查 |
|---|---|---|
| 启动或切换卡顿 | Perfetto、Tracy、Linux perf | UI 线程同步任务、数据库和初始化顺序 |
| 开关页面后内存持续增长 | Linux smaps_rollup、heaptrack | 实例引用、图标缓存、未完成任务 |
| 网页交互慢 | DevTools Performance、Speedometer | 长任务、脚本、布局和重绘 |
| 脚本计算慢 | JetStream、CPU 采样 | 是否真由 JS 或 WebAssembly 主导 |
| 滚动、动画掉帧 | Perfetto、MotionMark | 合成、光栅化和驱动路径 |

先做延迟创建、会话恢复、异步存储和按需释放，再考虑请求过滤和资源调度。等热点稳定后再评估 LTO、ThinLTO 和 PGO。给应用开启这些编译优化，只会影响参与本次编译及链接的代码，无法重新优化预编译的 Chromium 运行库。

<a id="roadmap"></a>

## 10. 工程目录与开发里程碑

建议目录可以按下面的职责划分。首版只创建正在使用的模块。

```text
my_new_browser/
├── CMakeLists.txt
├── cmake/                 CEF 版本、平台配置、打包
├── src/
│   ├── app/               入口、进程初始化、退出
│   ├── core/              标签、会话、配置、调度策略
│   ├── engine/cef/        CEF 适配和回调
│   ├── ui/views/          窗口、标签栏、地址栏
│   ├── storage/           SQLite、数据迁移
│   ├── filter/            资源匹配和规则快照
│   └── platform/          操作系统专属能力
├── tests/                 单元测试和浏览器交互测试
├── benchmarks/            场景、测试页面、结果
└── resources/             图标和本地化资源
```

| 阶段 | 实现内容 | 通过条件 |
|---|---|---|
| 0.1　Linux 单窗口 | 锁定 CEF，跑通官方示例，做地址栏和基础导航 | 中文输入、剪贴板、前进后退、正常退出均可靠，留下性能基线 |
| 0.2　日常浏览 | 多标签、弹窗、书签、历史、下载、权限 | 关闭取消、页面崩溃和异常退出可处理 |
| 0.3　会话与资源 | 延迟恢复、手动释放、页面保护、内存监测 | 完成 50 标签对照，保护编辑内容和后台音频 |
| 0.4　个性化 | 站点过滤、例外规则、独立配置空间 | 能定位误拦截，配置空间之间不串数据 |
| 0.5　桌面多端 | Windows、macOS、Wayland 验证和打包 | 核心流程在各平台回归通过，能可靠升级 CEF |
| 0.6　移动端 | Android WebView、WKWebView 适配 | 共用数据格式，明确各端能力差异 |
| 后续评估 | 自编译 CEF 或维护 Chromium 补丁 | 有公开接口无法满足的具体需求，收益可复测，升级成本可承担 |

**最小可用版本的终点**是一个能稳定浏览日常网站、正常退出、下次启动能恢复标签，同时有基准数据可供比较的 Linux 浏览器。达到这个状态后，再决定下一步是扩展平台，还是继续压低资源占用。

<a id="references"></a>

实际发行包的启动方式及 Android 系统 WebView 的版本查看方法见 [下载与启动](README.md#下载与启动)。各平台归档由 ci/bundle.py 在对应构建任务中生成，发布前从干净目录解压并验证。

## 11. 官方文档和源码阅读顺序

1. [CEF 示例项目](https://github.com/chromiumembedded/cef-project) 与 [cefsimple](https://github.com/chromiumembedded/cef/tree/master/tests/cefsimple)　先看构建、子进程入口、窗口创建与关闭。
2. [cefclient](https://github.com/chromiumembedded/cef/tree/master/tests/cefclient)　按功能查找下载、弹窗、输入和多窗口示例。
3. [Runtime Style 定义](https://github.com/chromiumembedded/cef/blob/master/include/internal/cef_types_runtime.h)、[BrowserView](https://github.com/chromiumembedded/cef/blob/master/include/views/cef_browser_view.h) 与 [View](https://github.com/chromiumembedded/cef/blob/master/include/views/cef_view.h)　确认窗口组合限制和可见性接口。
4. [BrowserHost](https://github.com/chromiumembedded/cef/blob/master/include/cef_browser.h) 与 [生命周期回调](https://github.com/chromiumembedded/cef/blob/master/include/cef_life_span_handler.h)　重点阅读关闭流程、`OnBeforeClose` 和 `WasHidden` 的适用条件。
5. [请求上下文](https://github.com/chromiumembedded/cef/blob/master/include/cef_request_context.h) 与 [资源请求处理](https://github.com/chromiumembedded/cef/blob/master/include/cef_resource_request_handler.h)　核对配置隔离与回调线程。
6. [Chromium 多进程架构](https://www.chromium.org/developers/design-documents/multi-process-architecture/)、[RenderingNG](https://developer.chrome.com/docs/chromium/renderingng-architecture) 与 [页面生命周期](https://developer.chrome.com/docs/web-platform/page-lifecycle-api)　理解浏览器内部工作和网页可观察到的状态。
7. [V8 官方文档](https://v8.dev/docs) 与 [Chromium Content Shell](https://chromium.googlesource.com/chromium/src/+/main/content/shell/)　需要深入引擎实现时再读。
8. [WebView2](https://learn.microsoft.com/en-us/microsoft-edge/webview2/)、[Android WebView](https://developer.android.com/develop/ui/views/layout/webapps/webview)、[WKWebView](https://developer.apple.com/documentation/webkit/wkwebview) 与 [WebKitGTK](https://webkitgtk.org/)　用于各平台适配评估。

以上 CEF 源码链接指向上游开发分支。实际编译时以项目锁定的发行版本、随包头文件和对应版本示例为准。

## 内核版本与应用构建的边界

Windows 的复用单位是带头文件、导入库、运行时与资源的 CEF SDK。应用仓库重新编译 Win32 宿主和共享核心。Android Lite 的 WebView 由系统提供。Android Full 采用 Chromium chrome_public_apk 目标，与本版 JNI、Java、快照和资源一起构建。完整包支持独立签名和分发，修改原生功能和编译参数时按配置重新构建。两端版本锁、Docker 传输和回滚方式见[内核镜像说明](docs/ENGINE_IMAGES.md)。

同一 ARM64 原生内核共 352128904 字节。Compact 在 Chromium 的 GN 资源规则中缩减界面可选语言、AAPT 资源和语言 PAK，保留 en-US、zh-CN、zh-TW。两份安装包的原生库摘要相同。发布 APK 从 489167285 字节降至 407465917 字节，缩减约 16.7%。下载 ZIP 从 198941784 字节降至 174659044 字节，缩减约 12.2%。这组数据只能说明包体变化，网页速度和常驻内存未做对照测试。

独立版本由 GitHub 托管的 ARM64 Android 容器验收，测试系统使用 memfd，并显式模拟 vendor API 202604。关闭 WebView、安装从 ZIP 取出的 APK、确认欢迎页，验证本机页面 DOM 和 JavaScript 回调。容器不代表普通手机，未验证商用服务、系统升级、跨签名升级或所有 Android 版本。详见[过程记录](docs/analysis/android-full.md)。

### Windows 扩展按钮和页面

启动时对已批准的 action 建立快照。action.cpp 解析本地 PNG 与弹窗资源，以 Windows CNG 计算 Chromium 使用的扩展 ID。popup.inl 使用共享配置的独立 CEF 子窗口，主框架只能在该扩展来源内导航。关闭宿主时等待 OnBeforeClose 再退出。宿主没有提供 Chrome 原生工具栏的点击事件和临时权限。实际兼容性通过 tests/windows_extensions.py 在打包版本验证。

下载由所有普通标签共享一个 CefDownloadHandler。downloads.inl 只复制当前回调中的状态，按下载 ID 关联任务，存活期间持有 CefDownloadItemCallback。选择保存路径交给 CEF，宿主不执行附件。列表仅在内存中保留，不提供跨重启续传。

### 本地浏览记录

Activity 与 WebDAV 使用的 Config 独立，校验恢复数量、活动索引和 URL 协议。历史去重后按最近访问排序，延迟 600 ms 合并写入，退出前保存待写状态。会话恢复默认关闭。后台标签只保留 URL，选中时才请求页面。管理窗口通过 library.rc 在两种 Win32 构建中复用，书签增删仍写入共享配置。测试见 tests/core.cpp 与 tests/windows_activity.py。

手动休眠由用户主动触发，CEF 后台页使用 CloseBrowser(false) 并等待 OnBeforeClose，保留离开页面的确认。下载与加载中的网页会跳过。阅读模式释放 Page 内容。选回标签时通过原导航入口重新加载。tests/windows_activity.py 同时采样同目录进程数和私有字节，验证切换后真实 HTTP 请求次数，不将单次数据视为所有机器的性能承诺。

### Windows 增量更新

发布任务用 ci/windows_delta.py 对比上一正式 ZIP 和新 ZIP 的 BUILDINFO.json。变化的内核 DLL 或资源以整个文件替换，未改动的文件复用。独立 C++ 更新器仅从固定仓库的 latest API 选择严格递增的三段数字版本。优先下载匹配当前版本的差分包，缺失则用整包。WinHTTP 禁止 HTTPS 降级。验证 GitHub 附件大小与 SHA-256 后才调用系统 tar.exe。退出浏览器后校验本地和待装文件，按顺序备份和替换，最后更新清单。异常时逆序恢复，无法保证断电恢复。更新器不写用户资料或未知文件。默认不联网检查。

### Windows 导航与关闭

标签使用稳定 ID。浏览器回调只更新实际网址，地址栏编辑状态按标签单独保存。CEF 的 disposition 经窗口消息传给标签创建函数。网站图标只请求网页声明的同源 HTTP(S) 资源，按 CEF 图标模式使用缓存，异步返回时核对标签和资源地址。退出时串行请求关闭页面，下载来源排在后面。取消退出后，先前已关闭的页面可按网址重新加载，不能恢复表单内容。固定标签按会话顺序记录，睡眠跳过固定标签。工具栏局部失效按失效区域分配临时位图。

页内查找由 src/win32/find.inl 实现。按需创建单个 Win32 子对话框，合并 120 毫秒内连续输入，关闭或切换页面时销毁。完整版调用 CefBrowserHost::Find 与 CefFindHandler，阅读版在只读编辑框内容中按 UTF-16 偏移定位并滚动。状态提示短时覆盖网页下沿，正常浏览归还 20 个逻辑像素。工具提示共用系统控件。

下载窗口只在用户打开时创建。普通进度通过窗口拥有的 250 毫秒计时器合并，按行更新。任务结构改变时以下载 ID 恢复选择，避免清理记录时误操作另一项。工具栏以最新活动任务为准，进度未知时仅显示标记。窗口关闭后不运行列表计时器。

地址联想只遍历已打开的标签、书签和本地历史，不预取网站、图标或远程建议。候选只在地址栏编辑期间显示，列表按需创建，首条不会自动提交。历史开关决定是否读取已有历史。独立标签搜索按稳定编号切换，避免列表显示期间关闭页面导致索引漂移。

src/core/desktop.cpp 负责桌面本机偏好和大小限制。快捷方式不复用历史，地址仅允许 HTTP(S)，按需创建至多 6 个原生按钮。书签分组由 URL 映射到单层名称，修改书签或同步后剔除失效映射。书签栏按窗口宽度显示，额外项目可以从全部书签进入。纯色模式跳过底部景观绘制。desktop.json 由原子写入接口持久化，保持 settings.json 与 Android 共享模式兼容。

Android WebView 版把休眠标签保存为内存中的网址和标题。后台标签离开容器并确认后销毁 WebView，选回时使用已有的受限设置重新创建。用户可选降低不可见渲染器的优先级。多个网页可能共享进程，实际回收由 Android 控制。渲染器退出后在对应实例回调中移除视图并销毁，不对失效 WebView 再发起导航。

src/win32/resources.inl 在资源对话框中持有 CefTaskManager 并用 1.5 秒 UI 计时器更新可见列表。CefTaskInfo 的主任务指标与进程树专用字节口径不同。资源对话框不终止系统进程。站点保护按 HTTP(S) 来源匹配，忽略主机大小写并合并显式默认端口，不保存路径或查询；存储上限为 128 个来源。无法判断全部媒体和表单状态，保留手动确认。

当 desktop.json 中 lazyBackground 为 true，后台链接的目标不在 protectedSites 时，Win32 主窗口仅新增带网址和待加载状态的 Tab。首次选中才调用 createWeb。已有网页不受影响。该策略没有后台扫描计时器，也不会为节省内存关闭任意含表单、通话或播放状态的网页。

后台网页在 CEF 创建与加载回调中校正可见性，非当前页不能获取网页焦点。Shift+Esc 通过同一 UI 消息循环打开资源窗口，避免阻塞 Chromium 主任务采样。窗口按状态、占用、标签标题分列，条目和读数未变时保留原有列表。关闭窗口时释放采样器和行文本。

### 创建网页与近期标签

CEF 创建子窗口时用客户区减去工具栏和书签栏的实测尺寸。OnAfterCreated 只在窗口大小或坐标改变时重新定位，再接入选中页的焦点和导航状态。切换标签隐藏上一个网页，后台创建及加载回调按稳定 ID 校正发出事件的窗口，避免逐个访问所有标签的 CEF 宿主。保留空标签按需创建、临时上下文和沙箱，不预取目标网页。

“保留最近 3 个网页”只记录当前进程内普通网页的查看次序。进入菜单命令时按最近查看次序选出更早的页面，不定时扫描、不上传记录。确认前保存候选 ID、网址和查看次序，确认后再校验，避免嵌套消息循环期间切换或导航导致误操作。跳过当前、固定、受保护、临时、未查看和已休眠的页面。CEF 版还检查创建、加载、关闭和下载状态，调用 CloseBrowser(false) 允许网页请求离开确认。阅读版释放提取内容。保护条件可能让实际保留的网页超过三个。测试见 tests/windows_recent.py。

### 桌面设置中心

设置窗口复用工具栏的 Win32 GDI 调色板与图标。界面绘制与输入逻辑分离，单选、复选和按钮保留原生控件及消息。高对比度开启时沿用系统控件绘制和配色。tests/windows_preferences.py 与 tests/window_capture.ps1 验证选中状态、明暗主题和重启后设置。

src/win32/preferences.inl 按需创建原生对话框，复用工具栏、历史、资源和更新的设置。activity.json 的可选 startup 取 local 或 home，restore 为真且有标签时优先恢复。旧文件缺少 startup 时沿用原来的首页判断。只编辑首页网址时先固定原启动选择。桌面偏好、历史及启动选择不随 WebDAV 传输。首页网址和 JavaScript 仍在共享配置中。

临时标签仅在 CEF 版提供。第一个临时标签按空 cache_path 创建 CefRequestContext，拒绝全局或共享普通资料的上下文。其他临时标签共同持有它，休眠时保留，关闭最后一页后释放。异步链接按来源标签 ID 继承模式，来源已关闭时放弃导航。历史回调按真实来源过滤，activity.json 跳过临时项并重算普通标签的索引。临时页面不会进入最近关闭列表。只有会话存储隔离，同一主窗口仍能列出两类标签。

src/win32/permissions.inl 从当前主框架读取实际来源与 CefRequestContext，按来源请求 GetContentSetting。只写入 BLOCK 或 DEFAULT，保留 Chromium 自身的授权流程。设置值属于当前普通或临时上下文，不写入同步配置。网页跨来源跳转后需重新打开权限窗口。

登录偏好通过全局 CefRequestContext 的布尔偏好接口管理，写入后重新读取。宿主只触及 credentials_enable_service 与 credentials_enable_autosignin，所有实际密码处理和系统策略仍由 Chromium 管理。独立密码库、导入导出和跨机迁移未实现。

### 同站网页复用实验

Windows 完整版在 CefInitialize 之前读取 desktop.json。只有 reuseSiteProcesses 为 true，BrowserApp 才把 ProcessPerSiteForDSE 加入已有的 disable-features 列表。目标是允许 Chromium 150 把受主框架数和内存限制的同站复用策略用于更多网站。未使用全局单进程或无上限的同站合并。普通与临时浏览使用独立请求上下文。不同标签若共用一个渲染进程，长任务和进程退出也可能影响同组页面。版本升级后需重新核查上游行为和 [同机对照](docs/analysis/chrome-ux-review.md)。

### Windows Compact 归档

ci/windows.ps1 从同一次编译形成的 stage 创建 cef 和 compact 两份 ZIP。后者只删除额外语言包，内核 UI 保留 en-US、zh-CN、zh-TW，网页文字仍使用原有 ICU 数据。tests/windows_compact.py 比对 SHA-256，除语言包外只允许启动说明和构建清单不同。更新器按 BUILDINFO.json 的 target 选择同名 ZIP 或增量文件。首次 Compact 发行跳过没有来源包的差分生成。此裁剪针对分发和解压体积，不推断运行内存的变化。

### 内核中的调试开销

Windows 自编 SDK 从 52965325331-1 起保持 Chromium 150.0.7871.323 与 CEF 150.0.26 的版本，单独关闭 CEF 强制添加的 enable_backup_ref_ptr_instance_tracer。它原本会给 raw_ptr 跟踪实例分配标识，写入全局表，并为新记录收集调用栈。这个诊断选项独立于 BackupRefPtr 内存保护。切换此编译选项要重新生成并编译全部相关对象。应用继续按摘要复用成品 SDK，见[构建实测](docs/analysis/engine.md)。

### 性能测试与运行边界

Windows CEF 宿主在 OnBeforeCommandLineProcessing 中保留已有的 disable-features 列表，追加 HeapProfilerReporting，避免为宿主用不到的性能报告采样。启用同站复用时再追加 ProcessPerSiteForDSE。主线程的栈采样器初始化更早，两项机制互相独立。此调整没有关闭沙箱、站点隔离或挂起检测，尚不能将此前的首次导航等待归因于采样。

tests/windows_stability.py 以全新目录、已有目录、自动首页和首页搜索提交各十次核对窗口、首次文档、脚本回报和退出。tests/windows_compare.py 对照单 IP、单域名、十个独立域名以及两种省内存开关，记录跨进程总私有字节数。不同域名送到同一回环服务器，每份网页和脚本回报都核对 Host，避免单域名对照遗漏跨站差异。窗口首次可见、从启动到网页脚本、从发出导航到脚本是三个时间点，不能混用。见[实测记录](docs/analysis/chrome-ux-review.md)。

### Windows v1.3 的启动、休眠与操作

首次无参数且无 data 目录时，RunWinMain 先创建同一个 Win32 主窗口，使用原生消息循环处理文本输入与空标签。第一次网页提交或工具命令会唤醒主线程，退出初始循环，走 CefExecuteProcess、文件权限准备与 CefInitialize，再交由 CefRunMessageLoop 处理。传参的子进程直接进入 CEF，已有配置沿用原初始化顺序。MB_STARTUP_TRACE 只在显式开启时记录阶段和标签编号。tests/windows_compare.py 分开计算可见首页、首个请求、脚本就绪及十站私有提交内存。初始化时间可能转移至首次操作。

desktop.json 中 sleepMinutes 缺省为 0。src/win32/idle_sleep.inl 用一个窗口计时器，按 GetTickCount64 记录各标签进入后台的时刻，按 lastViewed 排除最近三页。到期后再次检查加载、下载、站点保护、固定、临时与编辑状态。收到 beforeunload 时取消自动关闭。不能完整判断媒体播放或表单改动。关闭后保留网址，切换时恢复，不保存网页执行状态。

标签栏使用同一份可见单元范围进行绘制与鼠标命中，恢复会话时稳定地将固定组移至左侧。右键和标签选择按标签编号定位，避免异步关闭后下标漂移。扩展设置页通过管理器在打开前复核本地清单，使用独立 PopupClient 限制主框架来源，复用普通 CEF 配置。详见[桌面优化记录](docs/analysis/desktop-optimization.md)。
