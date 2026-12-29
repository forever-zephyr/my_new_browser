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
