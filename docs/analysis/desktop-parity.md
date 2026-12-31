# 轻量浏览器后续开发与验证

## 2026-12-31 07:31 UTC · 起点

仓库根目录，git status -sb 为 main 与 origin/main 同步，基线 2b87050，只有前次评审与索引已暂存。gh run list 确认发布 52873390204、升级验证 52874449710 都已完成。目标按 [Chrome 操作与资源评审](chrome-ux-review.md) 执行，从导航、原生工具栏与标签行为开始，后续依次覆盖常用网站和本地联想、资源管理、设置与隐私、扩展及密码管理评估、内核与基准对照。记录以实际运行的提交为准，不能由旧版本结果推定新版本通过。

使用 ci/source-sdk.json 固定 Chromium 150.0.7871.323、CEF 150.0.26，Windows 2022、C++20。按项目约束只在 GitHub Actions 构建和运行应用。核对 CEF 34573699 的 [打开方式](https://github.com/chromiumembedded/cef/blob/34573699afcaa0ef039de4fcd52ae1eff62fdd75/include/cef_request_handler.h)、[图标通知](https://github.com/chromiumembedded/cef/blob/34573699afcaa0ef039de4fcd52ae1eff62fdd75/include/cef_display_handler.h)、[图片及音频接口](https://github.com/chromiumembedded/cef/blob/34573699afcaa0ef039de4fcd52ae1eff62fdd75/include/cef_browser.h)。计划通过 release.yml 的 desktop 测试标签验证 Linux 单测和两种 Windows ZIP，并核对界面图像和真实 HTTP 请求。

## v0.5 首次实现

变更共享回环地址判断、Activity 可选 pinned 数组、窗口的草稿状态与退出顺序，新增 navigation.inl 和 tab_actions.inl。计划由 tests/core.cpp、tests/windows_activity.py 覆盖地址、固定索引、保留草稿与选区、切换和真实拖动消息。现有测试仍覆盖首次启动、下载和扩展，其他交互继续增加针对性回归。退出取消不保证已关闭网页的动态状态。未新增任何运行库。
