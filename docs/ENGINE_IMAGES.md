# 固定内核的构建和分发

普通用户继续下载浏览器压缩包。Docker Hub 用来保存构建输入，用户设备无需 Docker。仓库中原有的 Windows 源码构建仍由 engine.yml 完成。当前固定版本见 [engine.json](../ci/engine.json)。

| 选择 | 镜像中的文件 | 可免去的步骤 |
|---|---|---|
| windows-x64 | cef-windows-x64.zip、source-sdk.json | 链接项目自己的 Win32 宿主时不必编译 Chromium 和 CEF |
| android-arm64-full | android-full.zip、android-full.json | 相同 Chromium、界面和配置的 APK 可重复签名和分发 |
| android-arm64-compact | android-compact.zip、android-compact.json | 复用已单独编译的裁剪版 |

Android 条目需要经过链接和归档核对，再把清单固定到 ci/。Android 独立浏览器依赖与本版本匹配的 Java 类、JNI、V8 快照和资源，不能把一个 libchrome.so 放进现有 WebView 应用就当作独立内核。更改 ABI、源码、界面或编译裁剪项需要重建相应 Android 配置。不能混用两档清单。

## 发布

1. 在 Docker Hub 建立公开仓库 foreverzephyr/my-new-browser-engine。用 [Docker 个人令牌](https://app.docker.com/settings/personal-access-tokens) 的 Read & Write 权限，在 [GitHub Actions Secrets](https://github.com/forever-zephyr/my_new_browser/settings/secrets/actions) 设置 DOCKERHUB_TOKEN。默认使用 foreverzephyr，其他账号可通过 DOCKERHUB_USERNAME 覆盖。不要把令牌放进输入框、源码、日志或 Docker 构建参数。
2. 在 main 上手动运行 [Docker Hub engine](../.github/workflows/engine-image.yml)，选择平台。默认 publish 关闭，读取锁定的归档，核实 SHA-256，构建并解出镜像，测试破损清单和归档。Windows 再编译、启动浏览器。开启 publish 需填写 namespace/repository。只给登录步骤提供凭据。发布后由新的虚拟机匿名按摘要拉取，再核对文件。镜像只包含两个文件，容器永不启动。
3. 使用验证输出中的 namespace/repository@sha256:… 引用。Windows 通过 Actions 仓库变量 WINDOWS_ENGINE_IMAGE 启用。留空沿用固定 Release，启用后拉取失败直接停止。这个变量即使被改动也不能改变 Git 锁定的 SDK 摘要。切换前可先执行一次针对 CEF 的预览标签验证。镜像仓库和 GitHub Release 均需保留旧版，直至不再需要回滚。
4. 标签由平台、Chromium 版本、构建编号组成，供检索。Docker Hub 对清单的摘要与 ZIP 文件摘要是两种不同的值，均需校验。浏览器安全更新仍需定期升级源码、重建、验证并切换摘要。

在 Linux Docker 主机取件的示例，IMAGE 替换为实际发布的完整摘要引用。镜像用 Linux 作为数据载体，内含目录名为 /engine。取出后还要对照仓库清单核对 SHA-256。

~~~bash
docker pull "$IMAGE"
id=$(docker create "$IMAGE" /unused)
docker cp "$id:/engine" ./engine
docker rm "$id"
sha256sum ./engine/*.zip
~~~

镜像不能运行浏览器。CI 构建上下文只包含核验过的归档和版本清单，不包含用户目录、源码树、签名密钥或认证配置。无需在 Android 或 Windows 上启用容器。免费 Docker Hub 存在拉取限额，发布与拉取的实测状态见[记录](analysis/android-full.md)。

## Android Full 从源码到签名

[Android Chromium Full](../.github/workflows/android-full.yml) 中的 graph 在免费标准 Ubuntu 机器生成两种 GN 图，emulator 只验证一次性测试环境，build 按 profile 选择一档执行 20 个编译分组、链接和独立验收。固定参数位于 [android-engine.json](../ci/android-engine.json)，full 保留上游模块，compact 沿用 full 的原生配置，包括打印和 WebXR。locales.compact 限定界面资源为 en-US、zh-CN 和 zh-TW，对浏览网站的语言不作限制。改变配置时先验证 GN 识别参数，再重建和测量体积。精简不关闭多进程、证书检查或沙箱。

[Package Android Full](../.github/workflows/android-deliver.yml) 在独立机器核对源码运行编号或 Docker 镜像摘要、归档清单和 native 库，再进行 16 KiB 对齐、签名、安装和脚本验证。Docker 模式默认读取已提交的摘要，可手动指定相同内容的镜像摘要。签名凭据只用于签名步骤，未配置正式凭据时使用一次性预览证书。构建产物区分供 CI 复用的 android-*.zip 和供用户安装的 mybrowser-*.apk、mybrowser-*.zip。只有在通过独立 ARM64 设备环境的安装与运行验证后，才由具备发布权限的独立任务创建预发布。

## 已验证的公开镜像

[Docker Hub](https://hub.docker.com/r/foreverzephyr/my-new-browser-engine) 上的 Windows 固定引用如下。SDK 源码版本为 Chromium 150.0.7871.323 和 CEF 150.0.26。该引用与仓库变量 WINDOWS_ENGINE_IMAGE 一致。

~~~bash
IMAGE=foreverzephyr/my-new-browser-engine@sha256:0538c40f35e439dd3c19675e5c0197eccb37a44df8e14ae1c2cf96987d7eb884
docker pull "$IMAGE"
~~~


## 如何再次裁剪

如需调整语言包，在 ci/android-engine.json 的 locales.compact 内选择上游支持的语言。资源裁剪同时改变界面语言菜单、Android 资源和随包 PAK。调整后用 build 重建，或在同版本临时对象仍可用时以 relink 重链。relink 只读取 ci/android-objects.json 指定的本仓库任务，核对源码输入、提交、GN 参数、编译器、每条命令与对象摘要。此路径仅适合不改变原生输入的资源调整，禁止用于不同的原生源码补丁。短期对象保留 3 天，到期后改用 build。已完成的 APK 归档可以长期通过 Docker Hub 重签，不依赖临时对象。

Android 内核归档可先于安装包分发。未发布时，Docker 工作流只下载 ci/android-对应配置.json 指定的本仓库链接任务的 android-engine，核验原始清单、ZIP、GN、ABI、实际 so 摘要和语言文件。发布后可从对应的预发布取回同一归档。镜像存在只代表构建输入可用，安装和运行验收以 Release 记录为准。

## 日常取件

三个精确引用保存在 [ci/engine-images.json](../ci/engine-images.json)。手动运行 Package Android Full，选择 full 或 compact，留空 image 即自动按此清单匿名拉取，不需要签名以外的构建凭据。镜像包含未签名输入，APK 必须先经过对齐、签名、设备验证。Windows 继续用相同值的仓库变量。可用下列命令直接选择其他平台。

~~~bash
IMAGE=$(jq -r '.["android-arm64-full"]' ci/engine-images.json)
docker pull "$IMAGE"
IMAGE=$(jq -r '.["android-arm64-compact"]' ci/engine-images.json)
docker pull "$IMAGE"
~~~


## 本次发布

| 构建输入 | 匿名拉取并核验 | 浏览器发布 |
|---|---|---|
| Windows CEF SDK | [约 11 秒](https://github.com/forever-zephyr/my_new_browser/actions/runs/53073762920/job/164347388816) | [重编 SDK](https://github.com/forever-zephyr/my_new_browser/releases/tag/cef-52965325331-1) 用于 [v1.0.2](https://github.com/forever-zephyr/my_new_browser/releases/tag/v1.0.2) |
| Android Full | [约 9 秒](https://github.com/forever-zephyr/my_new_browser/actions/runs/52777821181/job/163359151424) | [完整语言预览版](https://github.com/forever-zephyr/my_new_browser/releases/tag/android-52757492077-1) |
| Android Compact | [约 8 秒](https://github.com/forever-zephyr/my_new_browser/actions/runs/52777792623/job/163359003712) | [中英文预览版](https://github.com/forever-zephyr/my_new_browser/releases/tag/android-52757508097-1) |

单次托管机取件时间不包含宿主编译、签名和设备测试。Android 测试用原生 ARM64 ReDroid 13 与模拟的 vendor API 202604，未测试实体手机。以同一 build 标识重新签名仅用于检查时请保持 publish 关闭，已经发布的标签不覆盖。
