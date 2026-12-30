# Windows 窗口与扩展

## 2026-12-30 16:09 UTC · 基线

项目根目录，起点 49bc9e0，初始工作树干净。旧版中央 SearchBox 是 BS_OWNERDRAW 按钮，点击时 WM_COMMAND 将焦点交给 Address。旧 tests/windows.py 只检查首页可见性和配置导航。新增 tests/windows_search.py 与 windows-search.yml，Windows Server 2022 标准托管机按工作流中固定的 SHA-256 取回 v0.2.1 CEF 和 Reader，模拟鼠标按下、抬起、输入公开测试词、回车和新建标签。用 gh workflow run windows-search.yml --ref main 触发。未获用户机器的崩溃转储，不能预断根因。

Tavily 的两组配额均返回 HTTP 432。改查固定上游公开源码。只阅读 UI 指南中的对比度、焦点和键盘规则，遵循项目要求，不在本地执行设计或构建程序。

## 2026-12-30 16:13 UTC · 旧版事件顺序

[初测](https://github.com/forever-zephyr/my_new_browser/actions/runs/52788637999) 两个进程均通过第一次点击及焦点检查，未退出，提交后 30 秒未见预期 URL。测试用 PostMessage 连发第二、三次点击，焦点可能在最后两个点击尚未处理时已满足。旧版失焦会清空地址栏。改为同步发送点击再输入，区分测试顺序与应用故障。
