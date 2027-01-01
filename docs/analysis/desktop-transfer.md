# Windows 桌面迁移与扩展管理

## 2027-01-01 04:31 UTC · 基线

项目根目录，git status -sb 为 main 与 origin/main 一致，git log -3 的首项 bec1d84。gh release view 确认最新正式包 v1.1.0，源码 b054352。阅读 src/core/config.cpp、desktop.cpp、storage.cpp、src/win32/main.cpp、preferences.inl、extensions.cpp 和 tests/windows_extensions.py。原导出只写共享 Config，未含分组、主题或常用网站。旧导入选文件后立即替换整份配置。现有扩展登记表仅有路径、启用状态和清单。显示权限详情时重新读取清单，但按钮处理依赖打开对话框时的 changed 值。

计划沿用 C++20、nlohmann/json、Win32 和现有锁定的 CEF SDK。单独的桌面格式提供配置预览和书签合并，禁止把历史、会话、账号、登录状态、扩展授权和 WebDAV 数据放入备份。扩展按钮可隐藏，仍然通过菜单使用。候选标签在 GitHub Actions 的 Windows 2022 和 Ubuntu 24.04 上编译测试。此处尚无新测试结果。

## 2027-01-01 04:34 UTC · 第一轮开发

新建 src/core/profile.cpp、profile.hpp 和 src/win32/migration.inl。桌面备份使用独立的 mybrowser-desktop 格式，嵌入共享设置和桌面偏好，并存储布尔主题和启动首页选择。导入预览默认合并书签，已有同网址分组保留。替换模式保留本机历史记录和恢复会话选择。多文件写入前读取现有值，写入失败反向恢复已更改的文件。没有实现断电事务。新增 tests/core.cpp 用例及 tests/windows_migration.py，后者以系统文件选择器导出和导入，锁住第二个文件测试真实替换失败，核对取消和重新启动。计划使用 v1.2.0-desktop.1 在 Actions 执行，等待实测。
