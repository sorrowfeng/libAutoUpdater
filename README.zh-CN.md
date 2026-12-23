# libAutoUpdater

[![CI](https://github.com/sorrowfeng/libAutoUpdater/actions/workflows/ci.yml/badge.svg)](https://github.com/sorrowfeng/libAutoUpdater/actions/workflows/ci.yml)
[![CodeQL](https://github.com/sorrowfeng/libAutoUpdater/actions/workflows/codeql.yml/badge.svg)](https://github.com/sorrowfeng/libAutoUpdater/actions/workflows/codeql.yml)
[![Release](https://img.shields.io/github/v/release/sorrowfeng/libAutoUpdater?include_prereleases)](https://github.com/sorrowfeng/libAutoUpdater/releases)
[![C++17](https://img.shields.io/badge/C%2B%2B-17-blue)](CMakeLists.txt)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

[English](README.md) | 中文

`libAutoUpdater` 是一个面向 Windows、macOS 和 Linux 桌面应用的 C++17 在线更新库。它读取静态 manifest，只下载变化文件，校验每个文件，通过外部 updater 进程完成安全替换，并在 apply 失败时支持回滚。

它不需要自建更新后端。manifest 和更新文件可以发布到任意 HTTP/HTTPS 静态服务器、对象存储、CDN，甚至 GitHub Raw。

## 亮点

- 静态文件发布更新，不需要运行后端服务。
- 基于 SHA-256 的文件级增量更新。
- 通过 `autoupdater_apply` 安全替换运行中的应用文件。
- 替换或校验失败后可回滚。
- 可配置 detached manifest 签名；生产网络策略要求启用。
- 支持防降级、有界过期校验和强制网络 URL scope 限制。
- Windows 和 macOS 有原生 HTTPS 后端，也可使用 libcurl。
- 核心库不依赖 GUI，提供 CLI 和 Qt 示例。
- 网络、哈希、文件系统、签名、进程、事件分发和状态存储都可注入，便于测试。

## 项目状态

`libAutoUpdater` 当前处于 `0.x` 阶段。核心架构、updater 子程序、manifest 工具、示例、CI 和真实更新流程测试已经具备，但公共 API 和 manifest schema 在 `1.0.0` 前仍可能随 minor 版本调整。

| 模块 | 状态 |
| --- | --- |
| 检查 / 计划 / 下载 / apply 核心流程 | 已实现 |
| 外部 updater 进程 | 已实现 |
| 回滚和更新锁 | 已实现 |
| Manifest 签名 | 可配置，基于 OpenSSL；生产 HTTP(S) 必须启用 |
| Windows/macOS 原生 HTTPS | WinHTTP / CFNetwork |
| Linux HTTPS | libcurl |
| Qt 集成 | 可选示例适配器 |
| 二进制 patch | 未实现 |

## 工作流程

![libAutoUpdater architecture](docs/assets/libautoupdater-architecture.png)

主程序不会直接覆盖正在运行的自身文件。所有替换动作都交给 `autoupdater_apply` 完成。

## 快速开始

```sh
cmake --preset dev
cmake --build --preset dev --parallel
ctest --preset dev
```

运行真实静态更新 demo：

```sh
python examples/github_update_demo.py
```

这个 demo 会创建一个本地 `1.0.0` 安装目录，通过 GitHub Raw 从本仓库获取 `2.0.0` manifest，使用 `autoupdater_apply` 应用更新，并打印更新前后的文件树。

## 最小接入示例

```cpp
#include <libAutoUpdater/Updater.h>

autoupdater::Config config;
config.appId = "com.example.myapp";
config.manifestUrl = "https://example.com/updates/releases/1.4.0/windows-x64/manifest.json";
config.security.allowedBaseUrls = {"https://example.com/updates/releases/"};
config.currentVersion = autoupdater::Version::parse("1.3.0").value();
config.installDir = "C:/Program Files/MyApp";
config.updaterExecutable = "C:/Program Files/MyApp/autoupdater_apply.exe";
config.restartCommand = {"C:/Program Files/MyApp/MyApp.exe"};

autoupdater::Updater updater(config);
updater.setCallbacks(callbacks);
updater.checkAndDownloadAsync();
```

所有 HTTP(S) 配置都必须提供非空、无查询参数的 `allowedBaseUrls`；初始
manifest、重定向、index 选中的目标、artifact base、文件和分离签名都必须留在
这些范围内。生产网络渠道还必须保持 TLS 校验、要求分离签名，并嵌入受信发布
公钥：

```cpp
config.network.verifyTls = true;
config.security.requireManifestSignature = true;
config.security.publicKeyPem = embeddedReleasePublicKeyPem;
```

未签名网络 feed 只适用于明确的开发或测试场景。

当更新准备好后，由你的 UI 或命令流程调用 `applyAndRestartAsync()`。新版本成功启动后调用：

```cpp
updater.markCurrentVersionHealthy();
```

`healthConfirmationTimeout` 从外部 updater 持久化完成回执时开始计算，设为
零表示禁用截止时间。健康确认会原子清除匹配的 pending 记录，但回滚备份会保留
在按 manifest 隔离的目录中；库不会自动删除这些备份。

如果用户确认了之前展示的“有可用更新”结果后需要重新检查 manifest，可调用
`checkAndDownloadAsync(false)`，在开始下载前跳过重复的 `onCheckResult`；已是最新
或需要重装等终态结果仍会通知。启动 `autoupdater_apply` 时，库会从 `tempDir` 下
的暂存副本运行，因此已安装的 updater 可执行文件本身也可以被本次更新替换。

## 安装和集成

安装后使用：

```cmake
find_package(libAutoUpdater CONFIG REQUIRED)
target_link_libraries(MyApp PRIVATE libAutoUpdater::libAutoUpdater)
```

如果安装包以 `LIBAUTOUPDATER_BUILD_UPDATER=ON` 构建，还会导出 imported
executable target `libAutoUpdater::autoupdater_apply`。打包逻辑可通过
`$<TARGET_FILE:libAutoUpdater::autoupdater_apply>` 获取已安装 helper 的路径；
它是可执行目标，不能传给 `target_link_libraries()`。

默认 `BUILD_SHARED_LIBS=OFF` 构建静态库；Windows、macOS、Linux 都支持设为
`ON` 的共享库构建。Windows 共享安装包含 DLL 和 import library；Unix 已安装
helper 使用相对运行时搜索路径查找包内 `lib` 目录。部署布局详见
[集成指南](docs/integration.md)。

作为子目录引入：

```cmake
add_subdirectory(external/libAutoUpdater)
target_link_libraries(MyApp PRIVATE libAutoUpdater::libAutoUpdater)
```

使用 FetchContent：

```cmake
include(FetchContent)
FetchContent_Declare(
    libAutoUpdater
    GIT_REPOSITORY https://github.com/sorrowfeng/libAutoUpdater.git
    GIT_TAG v0.1.5)
FetchContent_MakeAvailable(libAutoUpdater)

target_link_libraries(MyApp PRIVATE libAutoUpdater::libAutoUpdater)
```

包管理生态状态：

| 生态 | 状态 |
| --- | --- |
| CMake package | 正式支持 |
| vcpkg manifest mode | 支持当前源码树 |
| vcpkg port | 模板位于 `packaging/vcpkg/` |
| Conan 2 | 初始 recipe |
| Homebrew | formula 模板 |

详情见 [docs/ecosystem.md](docs/ecosystem.md)。

## 支持平台和后端

| 平台 | 编译器覆盖 | HTTPS 后端 | 说明 |
| --- | --- | --- | --- |
| Windows | MSVC | WinHTTP, libcurl | WinHTTP 可避免分发 libcurl |
| macOS | AppleClang | CFNetwork, libcurl | CFNetwork 使用系统 framework |
| Linux | GCC, Clang | libcurl | package-manager-owned 安装通常应交给包管理器 |

当 `LIBAUTOUPDATER_WITH_CURL=ON` 且 CMake 找到 libcurl 时，默认核心客户端会
优先选择它；只有未选择 libcurl 时，Windows 和 macOS 才分别回退到 WinHTTP 或
CFNetwork。没有注入其他 `INetworkClient` 时，Linux 默认核心客户端在缺少
libcurl 的情况下只支持显式启用的 `file://` 传输。Qt 网络适配器可从
`examples/qt` 示例源码显式注入，但不会安装或导出为包目标。

签名校验在本地或测试流程中仍可配置关闭，但生产 HTTP(S) 策略要求启用。默认 verifier 使用 OpenSSL 1.1.1 或更高版本，仅接受 Ed25519，或 RSA PKCS#1 v1.5/SHA-256 且 RSA 密钥不少于 2048 位。应用也可以注入自己的 `ISignatureVerifier`；算法和密钥轮换策略见 [docs/security-model.md](docs/security-model.md)。

## CMake 选项

常用选项：

```text
BUILD_SHARED_LIBS=OFF
LIBAUTOUPDATER_BUILD_UPDATER=ON
LIBAUTOUPDATER_BUILD_EXAMPLES=ON
LIBAUTOUPDATER_BUILD_TESTS=ON
LIBAUTOUPDATER_WITH_CURL=ON
LIBAUTOUPDATER_REQUIRE_CURL=OFF
LIBAUTOUPDATER_WITH_WINHTTP=ON
LIBAUTOUPDATER_WITH_CFNETWORK=ON
LIBAUTOUPDATER_WITH_OPENSSL=ON
LIBAUTOUPDATER_REQUIRE_OPENSSL=OFF
LIBAUTOUPDATER_WITH_QT=OFF
LIBAUTOUPDATER_ENABLE_WARNINGS=ON
LIBAUTOUPDATER_WARNINGS_AS_ERRORS=OFF
LIBAUTOUPDATER_ENABLE_SANITIZERS=OFF
LIBAUTOUPDATER_ENABLE_COVERAGE=OFF
```

常用 preset：

- `dev`：开发构建，包含示例、测试、updater，并自动探测可选依赖。
- `no-optional-deps`：验证核心库在没有可选 HTTP/加密后端时也能构建。
- `windows-winhttp`：Windows 下使用系统 WinHTTP 提供 HTTPS 支持。
- `macos-cfnetwork`：macOS 下使用 CFNetwork/CoreFoundation 提供 HTTPS 支持。
- `vcpkg-debug`：使用 vcpkg manifest mode 提供 libcurl 和 OpenSSL。
- `release`：本地发布构建。

## 生成更新 feed

从发布目录生成 manifest：

```sh
python tools/make_manifest.py dist/MyApp \
  --app-id com.example.myapp \
  --platform windows \
  --arch x64 \
  --version 1.4.0 \
  --release-date 2026-06-01T10:00:00Z \
  --base-url https://example.com/updates/releases/1.4.0/windows-x64/
```

`make_manifest.py` 默认写入 `dist/MyApp/manifest.json`，但不会自动签名。字节
最终确定后，为生产 feed 生成分离签名：

```sh
python tools/sign_manifest.py dist/MyApp/manifest.json \
  --private-key release-private-key.pem \
  --algorithm ed25519
```

默认输出名是 `manifest.json.sig`。必须同时上传 manifest、签名和所有引用的
artifact；签名后不要重新格式化或重写 JSON。

如果项目较大，可以用内容寻址存储避免多个版本重复上传相同文件：

```sh
python tools/make_manifest.py dist/MyApp \
  --content-addressed \
  --object-root publish/updates/objects/sha256 \
  --object-prefix objects/sha256 \
  --app-id com.example.myapp \
  --platform windows \
  --arch x64 \
  --version 1.4.0 \
  --release-date 2026-06-01T10:00:00Z \
  --base-url https://example.com/updates/ \
  --output publish/updates/releases/1.4.0/windows-x64/manifest.json
```

这里的 `baseUrl` 是 artifact 命名空间，不决定公开 manifest URL。应将
`Config::manifestUrl` 配置为 `--output` 文件的实际发布 URL，并签名该文件的精确
字节。使用 index feed 时，`make_index.py` 默认生成 `index.json`；将其签名为
`index.json.sig`，并把每个被选中的 release manifest 分别签名为
`manifest.json.sig`。

详情见 [docs/server-layout.md](docs/server-layout.md) 和 [docs/content-addressed-storage.md](docs/content-addressed-storage.md)。

## Manifest 示例

```json
{
  "schemaVersion": 1,
  "appId": "com.example.myapp",
  "channel": "stable",
  "platform": "windows",
  "arch": "x64",
  "version": "1.4.0",
  "releaseId": "1.4.0+20260601.1",
  "releaseDate": "2026-06-01T10:00:00Z",
  "publishedAt": "2026-06-01T10:00:00Z",
  "expiresAt": "2026-07-01T00:00:00Z",
  "minVersion": "1.2.0",
  "minClientVersion": "1.0.0",
  "mandatory": false,
  "allowDowngrade": false,
  "notes": "Fix startup crash and improve sync performance.",
  "baseUrl": "https://example.com/updates/releases/1.4.0/windows-x64/",
  "files": [
    {
      "path": "bin/MyApp.exe",
      "sha256": "9b920c148faf74af60cc7e010b832542a011426c1b2ac3e185c1f0a2d46b1fd4",
      "size": 18432000
    }
  ],
  "remove": [
    "plugins/old_plugin.dll"
  ]
}
```

Manifest 与 index 的时间戳使用严格 RFC 3339 格式
`YYYY-MM-DDTHH:MM:SS[.1-9DIGIT](Z|+/-HH:MM)`。`expiresAt` 是排他上界：到达该
时刻即视为过期。

## 一分钟 demo 效果

GitHub-hosted demo 会把本地安装目录从 `1.0.0` 更新到 `2.0.0`，本仓库本身就是 HTTPS 更新服务器：

```text
Before update
  bin/demo_app.txt          version=1.0.0
  config/settings.json      unchanged
  legacy/remove-me.txt      present

After update
  bin/demo_app.txt          version=2.0.0
  config/settings.json      unchanged
  resources/feature.txt     added
  legacy/remove-me.txt      removed
```

CI 也会在 Ubuntu/libcurl、Windows/WinHTTP 和 macOS/CFNetwork 上运行这条真实流程。

## 安全能力概览

| 能力 | 默认 / 支持情况 | 生产建议 |
| --- | --- | --- |
| TLS 校验 | 默认开启 | 保持开启 |
| 文件 SHA-256 | 每个受管文件必需 | 必需 |
| Manifest 签名 | 默认关闭 | 生产 HTTP(S) 渠道必须开启 |
| 可信 base URL | HTTP(S) 强制要求 | 使用最小范围、无查询参数的 HTTPS scope |
| 外部 apply 进程 | 必需 | 始终使用 |
| 回滚 | 已实现 | 健康确认后仍保留备份 |
| 路径穿越保护 | 强制校验 | 不要绕过 manifest 校验 |
| package-manager-owned 安装 | 按布局策略拒绝 | 使用系统包管理器 |

更多信息见 [SECURITY.md](SECURITY.md) 和 [docs/security-model.md](docs/security-model.md)。

## FAQ

### 一定需要 libcurl 吗？

不需要。内置 `file://` 传输不依赖 libcurl，但 `Updater` 要求使用绝对
`file://` manifest URL，并显式设置 `security.allowLocalFileUrls=true`；原始本地
路径不是合法的 `manifestUrl`。Windows 可使用 WinHTTP，macOS 可使用
CFNetwork，Linux 通常使用 libcurl 处理 HTTP/HTTPS。

### 一定需要 Qt 吗？

不需要。核心库没有 GUI 依赖。Qt 示例只是展示如何把回调投递回 Qt UI 线程，以及如何使用 `QNetworkAccessManager`。

### 不同版本的文件数量和类型可以不一样吗？

可以。每个 manifest 描述目标版本的完整受管文件集合。客户端只下载缺失或 hash 不一致的文件，`remove[]` 用于删除目标版本不再需要的文件。

### 如何避免服务器上重复存很多相同文件？

使用内容寻址存储。服务端按 SHA-256 存 object，每个 release manifest 用服务器 `path` 映射到安装目录 `localPath`。

### 应用运行中能更新自己吗？

库可以在应用运行时检查、下载并准备更新。真正的文件替换会在主程序退出后，由 `autoupdater_apply` 完成。

### Linux 发行版包或 Homebrew 应用应该自更新吗？

通常不建议。如果安装目录由包管理器管理，应交给对应包管理器更新。

## 文档

- [Getting started](docs/getting-started.md)
- [Integration guide](docs/integration.md)
- [API overview](docs/api.md)
- [Architecture plan](docs/architecture-plan.md)
- [Server layout](docs/server-layout.md)
- [Content-addressed storage](docs/content-addressed-storage.md)
- [Security model](docs/security-model.md)
- [Release process](docs/release-process.md)
- [Troubleshooting](docs/troubleshooting.md)
- [Quality gates](docs/quality.md)
- [Ecosystem packaging](docs/ecosystem.md)

## 项目结构

```text
include/libAutoUpdater/       公共 C++ 头文件
src/                          核心实现和默认适配器
updater/                      外部 apply 可执行程序
examples/cli/                 CLI 示例
examples/qt/                  可选 Qt 示例
tests/                        单元测试和流程测试
tools/                        发布和打包工具
docs/                         设计与集成文档
```

## CI/CD

GitHub Actions 覆盖 source hygiene、clang-format、clang-tidy、GCC/Clang/AppleClang/MSVC 构建、无可选依赖构建、ASan/UBSan、coverage、安装树打包、`find_package` 消费者验证、CodeQL，以及真实 GitHub 更新演示。发布产物还包含记录安装文件哈希以及所选 HTTP/加密依赖关系的 SPDX SBOM。

Release workflow 会发布 Windows、macOS、Linux 三个平台的安装树 ZIP、SPDX
SBOM 文件，并从 `CHANGELOG.md` 提取 release notes。这些官方 ZIP 使用默认静态
`libAutoUpdater` 配置；共享库可从源码/CMake 构建，但当前不会作为独立 GitHub
Release 变体发布。

## 社区

- [贡献指南](CONTRIBUTING.md)
- [安全策略](SECURITY.md)
- [行为准则](CODE_OF_CONDUCT.md)
- [更新日志](CHANGELOG.md)

## License

本项目使用 MIT 协议。详见 [LICENSE](LICENSE)。
