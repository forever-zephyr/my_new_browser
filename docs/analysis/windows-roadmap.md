# Windows 后续开发与验收

## 2026-12-31 00:09 UTC · 规划与基线

项目根目录，main 与 origin/main 为 1a2568a，工作树干净，最近的 v0.3.1 正式任务 52815777766 成功。按用户选择的规划继续 Windows 浏览器，P0 为扩展工具栏图标、Popup 和下载管理，P1 为历史、书签管理、恢复已关闭标签和会话恢复，P2 为深色模式、主题、标签休眠和内存优化，P3 为内核增量升级和应用自动更新。各阶段在 GitHub Actions 的 Windows 2022 环境从压缩包验证，不使用本地构建或个人配置。

P0 沿用 ci/source-sdk.json 固定的 Chromium 150.0.7871.323 及 CEF 150.0.26。前次 Tavily 不可用，本次直接查阅当日固定上游的 [ID 生成](https://github.com/chromium/chromium/blob/f9bafaff6cd140ac12949071a417ed464f9808c5/components/crx_file/id_util.cc)、[图像接口](https://github.com/chromiumembedded/cef/blob/34573699afcaa0ef039de4fcd52ae1eff62fdd75/include/cef_image.h)和[下载接口](https://github.com/chromiumembedded/cef/blob/34573699afcaa0ef039de4fcd52ae1eff62fdd75/include/cef_download_handler.h)。Win32 解包目录 ID 取规范化路径的 UTF-16 字节，清单明确给出 key 时使用解码后的公钥。下载事件在 UI 线程回调，不能保留 CefDownloadItem。计划验证弹窗能读到自身的 chrome.runtime.id，以及接收、暂停、继续、取消、清除和目标文件内容。

## 2026-12-31 00:13 UTC · 扩展验证设计

新增 action.cpp、popup.inl、阅读示例和 tests/windows_extensions.py 的浏览器交互。计划在 v0.4.0-cef.1 由 ci/windows.ps1 cef launch 解压启动，临时生成纯色 PNG，tests/window_capture.ps1 核对实际绘制像素。通过独立计算的目录 ID 检查弹窗内 chrome.runtime.id，验证单独关闭和主窗口联动退出。未验证商店、activeTab 或 action.onClicked。
