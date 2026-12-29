# v0.2.0 发布来源与许可复核

2026-12-29 UTC · [发行页](https://github.com/forever-zephyr/my_new_browser/releases/tag/v0.2.0) · [构建记录](https://github.com/forever-zephyr/my_new_browser/actions/runs/52466317077)

## 范围与基线

这次复核覆盖四个平台包的来源、发布时执行的验证、预览签名及许可材料。依据为标签源码、GitHub 元数据和原构建日志。本轮未在本地运行程序、重新编译或解压发行包，也没有做独立漏洞审计。以下结果不构成对全部代码安全性、授权完整性或二进制与源码逐位一致性的保证。

### 06:54 UTC · 发布基线

在项目根目录读取 Git 历史和 GitHub 元数据。工作树起初干净，HEAD 为 `68eab21`，相对 v0.2.0 只改动了 `features.md`。本地注释标签指向 `0264d34c4fe204fd99d0db404ffb6607746fb862`。GitHub 的 push 事件、标签、提交、工作流路径及首次运行结果相符。仓库为 PUBLIC，GitHub 返回 `licenseInfo: null`，版本树根目录未见自研代码的授权文件。第三方许可只覆盖各自的材料，不能据此认定整套应用已获开源授权。

### 06:55 UTC · 文件一致性与发布者身份

[发布任务](https://github.com/forever-zephyr/my_new_browser/actions/runs/52466317077/job/162309053598)在 06:45:19 UTC 报告以下文件数。每行包含一份 BUILDINFO.json，合计 296 个归档文件条目，逐文件摘要覆盖其中 292 个。重复出现在不同包里的文档按所在归档分别计数。

| 归档 | 文件数 | 发行附件 SHA-256 |
|---|---:|---|
| Windows CEF | 250 | `42143f9efff1c845793a152ec8520d17144112046a7f6730837f1b5eeea0fcf7` |
| Windows 阅读版 | 15 | `1d3cb18f8b51afd6e163f2ea0c3bce35db703d9ccd7efb0912345d4ec841dfdf` |
| Linux | 16 | `2ca316107b478fe4100d8c4b0e7d649cbf86690bd88c627d3eed8eb0e0eaf587` |
| Android | 15 | `b5a5494e8164c729caa0302064c86d1a68352c03dcc152fc2910a42606bb63b8` |

- [ci/bundle.py](../../ci/bundle.py) 在打包前生成清单。[tests/bundles.py](../../tests/bundles.py) 在发布任务中将仓库、标签、运行编号和提交与 Actions 的环境逐项比对，校验文件集合及摘要。它还比较了两个 Linux 程序、阅读版 EXE 和 APK 的归档内外副本。CEF 只有归档，检查包含关键资源及清单的一致性。
- 发布前的 `sha256sum -c SHA256SUMS` 对 10 个附件均返回 OK。本轮读取发行附件 [SHA256SUMS](https://github.com/forever-zephyr/my_new_browser/releases/download/v0.2.0/SHA256SUMS)，逐项与 GitHub Release API 的 digest 字段核对，10 项均一致。GitHub 报告校验表自身的 SHA-256 为 `7f3c4acc0b47d864f135017f20fa13097cb8a670d3707f0938cdb4e8aba8c953`。这次未重新下载全部程序计算摘要，两份线上记录来自同一发布渠道。
- [源码提交](https://github.com/forever-zephyr/my_new_browser/commit/0264d34c4fe204fd99d0db404ffb6607746fb862) 的 GitHub 验证字段为 `verified=false`、`reason=unsigned`。Release API 返回 `immutable=false`。本版工作流未生成独立签名的来源证明。现有材料可用于核对文件一致性，未建立独立的发布者身份验证。这些事实本身不说明发生过篡改。

## 依赖和许可材料

[ci/notices.py](../../ci/notices.py) 打包 9 份许可材料，涵盖 CEF、JSON、curl、OpenSSL、musl、zlib、LLVM libc++、GPLv3 与 GCC 运行库例外。各平台包复制整个 licenses 目录，因此不能用许可文件数推断实际链接了多少库。清单也没有逐一映射 Chromium 的间接组件。尚未确认所有间接依赖的授权和再分发要求。

| 平台与原始日志 | 可复核的版本或行为 | 结论边界 |
|---|---|---|
| [Windows 阅读版](https://github.com/forever-zephyr/my_new_browser/actions/runs/52466317077/job/162307069700) | MSVC 19.44.35230.0。dumpbin 列出 COMDLG32、COMCTL32、WINHTTP、KERNEL32、USER32、GDI32、CRYPT32 | 静态 CRT 仍使用 Windows 系统 DLL。直接导入表不列出所有静态代码或运行时加载模块 |
| [Windows CEF](https://github.com/forever-zephyr/my_new_browser/actions/runs/52466317077/job/162307069574) | ci/cef.py 指定 CEF 150.0.26、Chromium 150.0.7871.323。SDK 的 SHA-256 为 `c9a56b734303c9958177cb2d64a8cfca3995e19a28cbcfabe586a2d9e69e5ac9` | 此摘要针对上游压缩包。未用 Chromium 源码独立重建 libcef.dll |
| [Linux](https://github.com/forever-zephyr/my_new_browser/actions/runs/52466317077/job/162307069623) | 常规版构建时为 GCC 13.3.0、libcurl 8.5.0。静态版为 GCC 14.2.0、curl 8.24.0，构建环境安装 musl-dev 1.2.5-r13、openssl-libs-static 3.5.10-r0、zlib-static 1.4-r0 | 常规版运行时的库由用户系统提供。静态版依赖更新需要重新构建。Alpine 3.22 本次拉取摘要为 `sha256:49340b346798875b5592e5d420241f2f9cfba5f47e62ebb1446a1b34734e898f`，工作流使用版本标签，未固定该摘要 |
| [Android](https://github.com/forever-zephyr/my_new_browser/actions/runs/52466317077/job/162307069637) | Gradle 8.9、compileSdk 35。包名 org.mybrowser.app，versionCode 17，三个 ABI 各含一份 libbrowser.so。CI 确认不可调试，权限列表只有 INTERNET | [模拟器](https://github.com/forever-zephyr/my_new_browser/actions/runs/52466317077/job/162307734914) 系统和应用均报告 com.google.android.webview 83.0.4103.106。该数字只描述此次模拟器，不是用户手机或 APK 内置的 Chromium 版本 |

### 06:59 UTC · Android 更新连续性

两次 CI 都记录了临时调试证书签名。下列是 apksigner 输出的公开证书 SHA-256，和 APK 文件本身的摘要不同。

| 发布版本 | versionCode | 签名证书 SHA-256 |
|---|---:|---|
| [v0.1.3](https://github.com/forever-zephyr/my_new_browser/actions/runs/52462416131/job/162294241465) | 13 | `1dd75558129171e69acf8006a612abb67ba0229fed925ac586b5fdb7f68e1695` |
| [v0.2.0](https://github.com/forever-zephyr/my_new_browser/actions/runs/52466317077/job/162307069637) | 17 | `16439d790d173f1b15a9bf369967e8dfa175d48e9ab4ea24ce3292739aa8559c` |

包名相同，签名证书已变化。v0.2.0 使用 Release 构建，关闭应用调试与使用临时签名可以同时成立。测试覆盖全新安装，未做跨版本覆盖安装。不要依赖原地升级。若需迁移，先导出并确认备份可读，保留重要网页内容和登录所需信息，再考虑卸载旧包。

## 配置数据去向

以下依据应用源码和已有功能测试。未进行运行时流量采集，不能据此断言操作系统、网页或预编译内核不会发起其他网络连接。

- [src/core/config.cpp](../../src/core/config.cpp) 的 address 会把搜索词发送给 DuckDuckGo。手工输入 HTTP 地址可以访问未加密网页。首次无配置时显示本地起始页，有配置则按保存的首页启动。CEF 的初始化与网页导航属于两个阶段。
- Config::dump 只序列化 schema、home、bookmarks、zoom、javascript。首页和书签包含完整 URL，可能带有查询参数。导出和 WebDAV 上传使用可读 JSON，没有应用层端到端加密。持有该文件或能读远端存储的一方可以看到这些网址。应用密码、Cookie、网页内容及登录状态不属于这五个字段。
- [src/core/storage.cpp](../../src/core/storage.cpp) 另存本地同步基线，包括远端文件位置及上次同步内容。Android 在应用私有偏好中保存配置、远端位置和基线。Windows 的 data/chromium/ 保存浏览器持久数据。需要分享程序时使用原始发行包，不要把使用过的 data/ 打入分享包。
- 原有 [Linux 集成测试](../../tests/integration.py) 覆盖 HTTPS WebDAV、导入导出和同步冲突，日志中两个 CLI 均通过。Windows 和 Android 的测试范围以页面、标签和界面为主，尚未在这两端验证实际外部 WebDAV 服务。

## 复查步骤

在仓库根目录使用已配置的 pm 代理和 gitas 账号。下面列出与本次读取等价的命令，末尾只显示筛选过的日志行。原始日志的可用期限取决于 GitHub 保留策略。打包、执行及测试仅在 GitHub Actions 中进行。

```bash
repo=forever-zephyr/my_new_browser
run=52466317077
pm gitas -a zep git show --no-patch --format=fuller v0.2.0
pm gitas -a zep git ls-tree -r --name-only v0.2.0
pm gitas -a zep git diff --stat v0.2.0..68eab21
pm gitas -a zep gh repo view "$repo" --json visibility,licenseInfo
pm gitas -a zep gh api "repos/$repo/actions/runs/$run" --jq '[.head_branch,.head_sha,.conclusion,.run_attempt]'
pm gitas -a zep gh api "repos/$repo/commits/0264d34c4fe204fd99d0db404ffb6607746fb862" --jq '[.commit.verification.verified,.commit.verification.reason]'
pm gitas -a zep gh api "repos/$repo/releases/tags/v0.2.0" --jq '.immutable,(.assets[]|[.name,.size,.digest])'
pm gitas -a zep gh release download v0.2.0 -R "$repo" -p SHA256SUMS -O -
for job in 162294241465 162307069637 162307734914 162307069623 162307069700 162307069574 162309053598
do
  pm gitas -a zep gh api "repos/$repo/actions/jobs/$job/logs" |
    grep -Ei 'Signer #1 certificate SHA-256|versionName=|Verified non-debuggable|Current WebView package|Found libcurl|Installing (musl-dev|openssl-libs-static|zlib-static)|Digest: sha256|CLI passed|compiler identification is MSVC|Verified archive|files, version and contents verified|: OK'
done
```

本轮使用现有的 [发布流程](../../.github/workflows/release.yml) 和 [归档测试](../../tests/bundles.py) 作为证据，未添加或运行新的程序。代理偶尔在输出后写出 ptrace 提示，本记录依据返回的 Git 对象、结构化元数据和远端任务结果，不把代理进程状态作为测试结论。

## 后续优先级

1. 在下一次需要覆盖升级前使用稳定的受控签名证书，确认跨版本更新和数据保留。历史预览包需单独安排迁移。
2. 由权利人确定自研代码授权。为各平台生成实际组件和许可清单，先补齐 CEF 发行物及 Chromium 第三方材料的映射。
3. 发布时提供可独立验证的构建来源证明，记录构建镜像及依赖版本。再由独立环境重建并比较未签名载荷，单独记录签名及归档元数据造成的差异。
