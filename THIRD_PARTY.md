# 第三方代码与部署清单

复核日期 2026-12-30。范围为直接链接的运行库、公开源码和许可证、发布脚本选择的文件及依赖检查。GitHub 星数为查阅时的近似值，用于判断社区规模，不代表安全审计结果。没有引入 WebView2、收费控件、广告 SDK、分析 SDK 或闭源同步 SDK。

| 依赖 | 约星数 | 来源及许可 | 使用边界 |
|---|---:|---|---|
| nlohmann/json 3.12.0 | 51,193 | [MIT](https://github.com/nlohmann/json/blob/55f93686c01528224f448c19128836e7df245f72/LICENSE.MIT) | 固定提交的单头文件，仅在共享配置层解析受限输入 |
| curl | 43,915 | [curl license](https://github.com/curl/curl/blob/curl-8_24_0/COPYING) | Linux 常规版使用 Ubuntu libcurl，musl 版固定 8.24.0 源码与 SHA-256，仅编入 HTTP(S) |
| OpenSSL | 31,812 | [Apache 2.0](https://github.com/openssl/openssl/blob/master/LICENSE.txt) | musl 版使用 Alpine 提供的静态库，证书信任来自系统 |
| zlib | 7,468 | [zlib license](https://github.com/madler/zlib/blob/develop/LICENSE) | Linux 静态网络库的压缩支持 |
| Chromium Embedded Framework | 4,967 | [BSD](https://github.com/chromiumembedded/cef/blob/master/LICENSE.txt) | Win32 完整版与 Compact 使用，150.0.26 Windows x64 minimal SDK，来源和版本锁定规则见[内核构建](docs/ENGINE_BUILD.md) |
| Chromium | 25,693 | [BSD 及上游声明](https://chromium.googlesource.com/chromium/src/+/main/LICENSE) | 通过 CEF 提供 Blink、V8、合成器、网络服务和沙箱 |
| Ninja 1.13.2 | 13,451 | [Apache 2.0](https://github.com/ninja-build/ninja/blob/v1.13.2/COPYING) | 仅用于 Windows 源码构建和依赖图解析，固定 [ninja-win.zip](https://github.com/ninja-build/ninja/releases/tag/v1.13.2) 的 SHA-256，不打包进浏览器 |
| UPX | 18,102 | [GPL 及输出例外](https://github.com/upx/upx/blob/devel/LICENSE) | 仅打包工具，固定 5.3.1 Linux x64 和 SHA-256，不参与应用运行 |

## 平台边界

- C++ 代码使用标准库。静态 Linux 版本包含 musl、GCC 运行库及 libstdc++，参阅 [musl 许可](https://git.musl-libc.org/cgit/musl/tree/COPYRIGHT) 和 [GCC 运行库例外](https://www.gnu.org/licenses/gcc-exception-3.1.html)。
- Win32 版本依赖 Windows 自身 API，包括窗口、系统 GDI 矢量绘图、WinHTTP、系统证书和密码编码接口。编译器为 MSVC，使用 /MT。阅读版按系统 DLL 白名单审计导入表。完整版本带 CEF bootstrap、运行时及资源，不附带 d3dcompiler_47.dll、dxil.dll、dxcompiler.dll。
- Android UI 使用平台 Java API、NDK libc++ 和系统 WebView。APK 不打包第三方 Java 依赖，不要求专有浏览器 SDK。手机实际安装的系统 WebView 由设备提供商维护。
- 构建工具链、操作系统、系统 WebView 发行物及驱动不在应用第三方开源库清单内。Windows 和 Android 平台服务不能宣称全部开源。v0.2.0 的 CEF 使用上游预编译发行包，未逐行审计 Chromium 全部间接依赖，也未从源码复现二进制文件。
- 发行时同时保存随附的许可证文件。更新依赖需复核来源、许可、哈希及 CI 回归，尤其需及时升级 CEF 和静态链接的 TLS 组件。

- Windows Compact 从完整版相同的运行文件中筛选三种内核界面语言包，保留相同许可文件。两版均沿用 Chromium 与 CEF 各自许可。构建中使用上游工具、Windows SDK 和 Visual Studio。已验证自编译 SDK 可以启动并执行脚本，未证明与第三方发行物逐位相同。详情见[构建记录](docs/analysis/engine.md)。

## 发布核验范围

- 自研源码公开可读，尚未指定开源许可证。第三方许可只涵盖各自的组件。Windows 的 MSVC 静态运行库、Windows 系统 DLL 与设备上的 WebView 发行物均不能据此认定为全开源。
- CI 的直接 Actions 引用使用完整提交号。ci/deps.py 固定 JSON 头文件和许可文件的 SHA-256。ci/cef.py 仅使用[本项目源码构建的 SDK](https://github.com/forever-zephyr/my_new_browser/releases/tag/cef-52562253571-2)，校验 ci/source-sdk.json 的摘要和版本。上游预编译包的历史摘要取自[基线构建](https://github.com/forever-zephyr/my_new_browser/actions/runs/52464344918)，用于识别后续内容变化，并未独立验证预编译包的源码对应关系。
- Android 校验 APK 签名、三个 ABI 的 libbrowser.so、仅声明 INTERNET 权限以及不可调试标志。preview 仍使用一次性调试证书，不能作为跨版本身份凭据。允许用户主动浏览普通 HTTP 地址，HTTP 内容可能被篡改，敏感访问应使用 HTTPS。配置同步只接受 HTTPS。
- BUILDINFO.json 列出归档内除清单自身外的文件摘要，SHA256SUMS 覆盖发布附件（校验表自身除外）。清单没有独立签名，不能抵御发布渠道本身遭到篡改，也不是完整的传递依赖清单。
- 尚未实现逐位可复现构建，未固定 CI 主机镜像的每一个包、Gradle 的所有传递依赖或设备系统版本。当前验证包含功能测试和发布校验，未进行全面的独立安全审计。

## Android Full 与 Docker 镜像

Android Full 以 ci/engine.json 锁定的 Chromium 公开源码和 depot_tools 为输入，依赖上游 DEPS 指定的 Android SDK、NDK、JDK 和第三方库。使用 [Ninja 1.13.2](https://github.com/ninja-build/ninja/releases/tag/v1.13.2) Linux 预编译工具，归档 SHA-256 见 ci/android-engine.json。工具链和传递依赖不承诺全部从源码构建。Android 发行时须保留 Chromium 许可及内置第三方说明。Docker scratch 数据镜像沿用同一份 SDK 或 Android 归档及其许可，不增加基础发行版。来源与验证范围见 [Android 构建记录](docs/analysis/android-full.md)。

[ReDroid](https://github.com/remote-android/redroid-doc) 仅用于独立的 GitHub 托管 ARM64 设备测试，不随应用或内核镜像分发。tests/android_arm64.sh 固定公开 redroid/redroid 13.0.0-latest 的 ARM64 清单摘要，使用软件图形和 memfd，ADB 仅绑定回环。容器按上游要求具有测试虚拟机特权，禁止在个人机器和带有签名凭据的任务上执行，不映射主机目录。测试服务关闭后删除实例。

Android 的 GitHub Actions 构建另使用 Google 托管的 Maven Central 公共镜像 https://maven-central.storage-download.googleapis.com/maven2/，用于降低共享出口依赖请求被限流的概率。Google Maven、Maven Central 与 Gradle 插件仓库仍保留，依赖声明不变。
