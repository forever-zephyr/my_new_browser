## 推荐下载

Windows 用户需要正常浏览网页、执行脚本、加载本地扩展，可以下载 **mybrowser-windows-compact-x64.zip**。保留整个解压目录，双击 mybrowser.exe。需要更多内核界面语言，请选 **mybrowser-windows-cef-x64.zip**。两者内核和程序相同，Compact 仅保留英语、简体中文、繁体中文的内核语言包。只看静态文字可选阅读版。

## 本版变化

**首次解压可先输入**。Windows 完整版与 Compact 在无参数、尚无 data 目录时先显示可操作的本地首页，首次打开网页或工具时再启动 Chromium。此时可能等待几秒。已有配置继续按原方式启动。

**自动休眠默认关闭**。Ctrl+, → 性能 → 自动休眠可选 1、10、30、60 分钟。保留最近查看的 3 个普通网页，跳过固定、站点保护、临时、未查看和正在加载或下载的标签。唤醒会重新加载，不能保证保存表单和播放进度。重要网页请固定或用 Shift+Esc 保护。见 windows-idle-sleep.png。

**标签与地址栏**。固定标签收成图标。右键可以在右侧新建、关闭左侧或右侧的未固定标签。Ctrl+PgUp/PgDn 或标签栏滚轮切换，加 Shift 用键盘在同组内移动。按 F6、Alt+D 或 Ctrl+L 选中地址，Alt+Enter 新开页面。见 windows-tabs.png。

**本地扩展选项**。Ctrl+Shift+E 打开已加载的 Manifest V3 扩展设置。支持 options_ui.page 及 options_page，无工具栏按钮也可使用。选项页使用独立窗口，临时标签下不可用。兼容性取决于具体扩展及 API。

## 浏览与隐私

**Ctrl+Shift+N** 打开临时标签。临时标签共享独立的内存存储，最后一个关闭后结束，浏览器不会把临时网址写入历史、会话和最近关闭列表。下载文件、下载列表和网站端记录可能保留。

**网站权限** 可以查看、阻止或恢复当前 HTTPS 或本地回环来源的通知、麦克风和摄像头设置。授权仍由 Chromium 和系统控制。更改后请刷新网页。实际截图见 windows-settings.png、windows-temporary.png 和 windows-permissions.png。

普通标签下的“隐私与网站”可以切换 Chromium 的保存密码提示与自动登录偏好。已验证偏好重启后仍生效，实际登录行为取决于内核、系统和网站。关闭提示不会清除已有密码或停用填充。

**Shift+Esc 打开标签页资源窗口**。可查看各页状态、切换页面、保护站点，或确认后释放一个后台标签。完整版按需显示 Chromium 主任务的内存与 CPU，多个标签可能共用进程，读数不能相加。静态阅读版显示已提取的文本大小。

**完整版与 Compact 可选“节省内存，后台链接选中后再加载”**。默认关闭。开启后，中键打开文章只保存链接，首次选中才开始请求。受保护的站点仍按原方式加载。此开关与自动休眠独立。修正了后台网页可能在前台显示或抢焦点的问题。此版本沿用 Chromium 150，请根据内核维护情况决定是否访问敏感站点。

如果经常同时阅读同一网站的多篇文章，可以在“设置 → 性能”试用“尝试复用同站网页进程”。默认关闭，重启后生效。共用进程可能让同站网页互相拖慢。此选项与后台链接推迟加载相互独立。

## 常用功能

Windows 新标签页可以保存 6 个常用网站、隐藏快捷方式或使用纯色背景。地址栏从打开的标签、书签和允许记录的历史中给出本地建议，输入时不会请求候选网站。按 **Ctrl+Shift+A** 搜索标签，**Ctrl+Shift+B** 切换书签栏。文件夹、标题和新标签页偏好保存在 data/desktop.json，可通过桌面备份迁移。

三种 Windows 包都支持 **Ctrl+F** 页内查找、F3 跳转、拖动排序和标签右键菜单。固定的标签不会被批量关闭或休眠。地址栏保留每个标签的未提交内容，按 Esc 恢复当前网址。可以直接输入 localhost:端口。

完整版与 Compact 增加同源网站图标、单标签静音、加载时停止、Ctrl+0 重置缩放和后台打开链接。开始下载后工具栏显示进度，用 **Ctrl+J** 打开下载管理器。**Ctrl+Shift+E** 仍可管理本地 Manifest V3 扩展，重启后生效。已验证本地内容脚本、弹窗与 service worker 消息、storage.local 读写。商店安装、action.onClicked 及 activeTab 授权尚未接入。

**Ctrl+H** 查看历史与设置启动恢复，**Ctrl+Shift+O** 管理书签，**Ctrl+Shift+T** 重开关闭的网页。手动休眠和取消退出后的页面重载可能丢失表单或媒体进度，请先保存工作。

首次使用请下载下表中的完整 ZIP。名称带 -from- 的增量 ZIP 只包含变化文件，供更新器使用，无法独立启动。可分别从 v1.2.0 的 Compact、完整版、阅读版更新到对应版本。完整 Windows ZIP 含 mb-update.exe，可手动检查更新或选择开启自动更新。更新从 GitHub 正式发布下载，核对 SHA-256，退出后替换文件。自动更新默认关闭。

Windows 完整版和 Compact 继续使用本项目在 GitHub Actions 从源码编译的 Chromium 150.0.7871.323、Blink、V8 和 CEF 150.0.26。下载浏览器 ZIP 即可，无需单独安装 SDK。运行库来源和摘要见包内 ENGINE.json。开发者可查阅[源码 SDK](https://github.com/forever-zephyr/my_new_browser/releases/tag/cef-52965325331-1)和[构建记录](https://github.com/forever-zephyr/my_new_browser/blob/main/docs/analysis/engine.md)。

原生 Win32 工具栏和本地新标签页保留，网页子窗口交由 CEF Chrome 运行模式管理。请解压到自己可写的 NTFS 目录。程序为 Chromium 沙箱设置指定运行文件的读取或执行权限，不向配置目录授予该权限。

[同机内存、响应和休眠实测](https://github.com/forever-zephyr/my_new_browser/blob/main/docs/analysis/chrome-ux-review.md) 包含历次测量与测试边界。下方 windows-resources.png、windows-suggestions.png 和 windows-find.png 展示本版 Windows 的实际窗口。

## 选择一个压缩包

| 平台包 | 用法 |
|---|---|
| mybrowser-windows-compact-x64.zip | Windows Chromium 三语言版。支持完整网页和本地扩展 |
| mybrowser-windows-cef-x64.zip | **Windows 完整版**。完整解压后双击 mybrowser.exe，自带 Chromium 与 V8，保留全部子目录和 DLL |
| mybrowser-windows-static-x64.zip | Windows 轻量文本阅读，解压后双击 mybrowser.exe，不执行网页脚本 |
| mybrowser-linux-x64.tar.gz | 使用 tar -xzf 解压，在包目录中运行 ./mybrowser -i https://example.org/ 。默认入口为纯静态 CLI，另含常规版 mybrowser-glibc |
| mybrowser-android-webview-universal.zip | Android 8+ 解压后点按 APK 安装。也可直接下载单独的 APK |

Android 通用版可在标签列表里手动休眠非当前网页，切回时重新加载。菜单也提供默认关闭的后台优先级选项。

本次 Android 通用包调用设备的系统 WebView，不内置独立 Chromium。另有[自带内核的 ARM64 预览包](https://github.com/forever-zephyr/my_new_browser/blob/main/README.md#android-自带内核预览版)。打开菜单 → 浏览器内核，可查看实际提供程序和版本。文件名含 preview 时使用临时调试证书签名，应用调试已关闭，请在升级前先导出配置。

每个包都包含 START-HERE.txt、示例配置和许可证。SHA256SUMS 覆盖发布附件。桌面升级请保留 data/。

BUILDINFO.json 提供构建提交和包内文件摘要。自研源码公开可读，尚未指定开源许可证。验证范围见 THIRD_PARTY.md。
