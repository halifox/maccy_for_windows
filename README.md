<div align="center">

<img src="src/assets/app/maccy.png" alt="Maccy for Windows" width="120" height="120" />

# Maccy for Windows

一个 Windows 剪贴板历史工具，受 macOS 版 [Maccy](https://github.com/p0deje/Maccy) 启发。

**1,000 条图文实测** · 托盘待机私有内存 **4.30 MiB** · 打开窗口 **4.77 MiB** · [查看性能对照](#技术选型与性能实测)

[![Platform: Windows x64](https://img.shields.io/badge/platform-Windows%20x64-0078D4)](#从源码构建)
[![Built with C++20](https://img.shields.io/badge/built%20with-C%2B%2B20-00599C)](#从源码构建)
[![Storage: SQLite](https://img.shields.io/badge/storage-SQLite-003B57)](#数据隐私和删除)
[![License: MIT](https://img.shields.io/badge/license-MIT-lightgrey)](LICENSE)
[![No telemetry](https://img.shields.io/badge/telemetry-none-brightgreen)](#数据隐私和删除)

[功能](#功能概览) · [技术选型与性能](#技术选型与性能实测) · [安装](#安装) · [构建](#从源码构建) · [数据与隐私](#数据隐私和删除)

</div>

---

> [!WARNING]
>
> **本项目不是 Maccy 官方 Windows 版本，也不隶属于、代表或获得 Maccy 官方项目授权。**

> [!CAUTION]
>
> **关于杀毒软件误报：** 为实现全局快捷键和跨应用粘贴，本项目使用 `WH_KEYBOARD_LL` 监听低级键盘事件，并可能屏蔽按键后通过 `SendInput` 重放。`WH_KEYBOARD_LL + 屏蔽按键 + SendInput 重放` 正是杀软常见的键盘记录器、自动化工具或木马启发式特征，因此部分杀软可能将 Maccy 报告为木马或高风险程序。该行为本身不代表恶意，但行为模式确实很像。请从 [GitHub Releases](https://github.com/halifox/maccy_for_windows/releases) 下载程序，并核对 GitHub Release 页面中对应安装包的 SHA256。

## 功能概览

- 通过 Windows 系统托盘和全局快捷键访问剪贴板历史；
- 保存文本、图片和文件剪贴板格式；
- 支持精确、模糊、正则和混合搜索；
- 精确搜索使用 SQLite FTS5，图片本身不参与文本搜索；
- 支持固定项目、编辑固定文本、忽略应用程序、剪贴板格式和正则内容；
- 支持 Windows 剪贴板历史记录标记，避免保存明确标记为不应进入历史的内容；
- 可手动或在启动时检查 GitHub Releases，只提示新版本，不自动下载或替换程序；
- 本地 SQLite 存储，不上传剪贴板内容。

## 界面预览

<div align="center">
  <img src="screenshot/screenshot_3.png" width="60%" />
  <img src="screenshot/screenshot_5.png" width="60%" />
</div>

## 与原版 Maccy 的差异

- Maccy 使用 macOS 菜单栏；本项目使用 Windows 系统托盘和全局快捷键。
- Maccy 定时检查剪贴板；本项目使用 Windows `WM_CLIPBOARDUPDATE` 事件监听。
- Maccy 主要搜索生成后的项目标题；本项目还会搜索保存的文本正文和文件路径。
- Maccy 会尝试使用 OCR 生成图片标题；本项目不进行 OCR，图片仅作为图片项目保存和预览。
- Maccy 使用 macOS Pasteboard 和 SwiftData；本项目使用 Windows 原生剪贴板格式和 SQLite BLOB。
- 本项目不包含 Universal Clipboard、iCloud 或 macOS App Intents 等 macOS 集成。

## 技术选型与性能实测

**750 条短文本、250 张图片**的测试库中，窗口打开后的私有内存从 12.38 MiB 降到 4.77 MiB。连续搜索并清空 12 轮后，新版私有内存为 5.18 MiB。

| 1,000 条图文 | 优化前 | 优化后 | 降幅 |
| --- | ---: | ---: | ---: |
| 托盘待机私有内存（首次打开前） | 11.73 MiB | **4.30 MiB** | 63.3% |
| 打开后私有内存 | 12.38 MiB | **4.77 MiB** | 61.5% |
| 打开后工作集 | 30.12 MiB | **22.65 MiB** | 24.8% |
| 每轮搜索和清空的平均 CPU 时间 | 90.62 ms | **23.44 ms** | 74.1% |
| 清空搜索后恢复全部行 | 19.66 ms | **16.10 ms** | 18.1% |
| 打开后 GDI 对象数 | 278 | **42** | 84.9% |

**日常使用与大库对照**。用同一窗口查看 200 条和 1,000 条图文，打开后的私有内存相差 0.57 MiB。长文本需要更多内存，搜索也耗时更长。

| 新版测试数据 | 打开后私有内存 | 打开后工作集 | 搜索至零行 | 清空后恢复全部行 |
| --- | ---: | ---: | ---: | ---: |
| 200 条图文（默认容量） | 4.20 MiB | 22.08 MiB | 1.61 ms | 4.61 ms |
| 1,000 条图文 | 4.77 MiB | 22.65 MiB | 4.19 ms | 16.10 ms |
| 1,000 条长文本 | 17.86 MiB | 35.09 MiB | 25.46 ms | 28.22 ms |

Windows x64 Release 隔离实测，版本 `b083c3d` → `9ad0f70`。私有内存是进程独占的提交量，工作集包含驻留在物理内存中的共享页。内存取单次快照，搜索耗时取 10 轮列表行数更新的中位数。CPU 时间累计所有线程的工作量。 [性能对照与读数说明](docs/performance-overview.md) · [测试方法与截图](docs/performance-wtl-9ad0f70.md)

### 为什么使用 C++ + WTL + GDI

Maccy for Windows 大部分时间驻留在系统托盘，通过全局热键唤起。项目优先考虑后台内存、弹窗响应，以及与 Windows 剪贴板、输入法和窗口焦点的集成。C++ 和 WTL 用于管理原生窗口、消息和控件，GDI 用于绘制历史列表的文字、图片和搜索高亮。滚动时，程序复用仍可见的像素，只重绘新露出的区域。

新版按需加载可见区域和附近的缩略图，窗口隐藏后只保留首屏范围。列表更新时复用相同的行，减少重复插入和测量。项目也曾用 Rust + Slint 和 Rust + GPUI 原型评估其他 GUI 技术栈。

<details>
<summary>历史数据：优化前的 WTL 与两个 Rust 原型，以及早期后台内存测试</summary>

### 三种实现的窗口内存（历史对照）

下表记录窗口打开并空闲时的 **Private Bytes / Working Set**。前者是进程私有提交量，后者是包含共享页的驻留内存。

| 图文记录 | WTL 1.4.2（优化前） | Rust + Slint（软件渲染） | Rust + GPUI（DirectX 11） |
| ---: | ---: | ---: | ---: |
| 100 条 | **4.6 / 22.5 MiB** | 8.5 / 28.9 MiB | 76.1 / 56.2 MiB |
| 200 条 | **5.4 / 23.3 MiB** | 8.5 / 28.9 MiB | 76.2 / 56.3 MiB |
| 1,000 条 | 12.6 / 30.3 MiB | **8.7 / 29.1 MiB** | 76.2 / 56.3 MiB |

数据来自同一台 Windows 11 机器上的两组 x64 Release 对照实验，每档运行三次，表中取中位数。测试数据为 75% 短文本和 25% 图片。WTL 版本从 SQLite 读取历史并通过 WIC 解码图片，两个 Rust 原型使用内存模型和按需生成的图片。两组实验的滚轮输入和采样方式有所不同，滚动数据可在各自报告中查看。 [C++/WTL 与 Slint 实测](docs/performance-wtl-slint.md) · [GPUI 与 Slint 实测](docs/performance-gpui-slint.md)

### 历史后台内存测试

下表保留早期 Windows 版本的后台内存记录。原测试未注明内存计数器，采样状态与上面的窗口空闲测试不同。

|    历史记录 | 内容                 |   后台内存占用 |
|--------:|--------------------|---------:|
|     0 条 | 全新启动，无历史记录         |  3.07 MB |
|   200 条 | 每条 55 字节的短文本       |  3.99 MB |
|   200 条 | 每条 50 KB 的长文本      | 10.84 MB |
|   200 条 | 每张 800 × 600 像素的图片 | 11.54 MB |
|   200 条 | 短文本、长文本和图片混合       | 12.04 MB |
|  1000 条 | 每条 55 字节的短文本       |  8.38 MB |
|  1000 条 | 每条 50 KB 的长文本      | 36.05 MB |
|  1000 条 | 每张 800 × 600 像素的图片 | 14.43 MB |
|  1000 条 | 短文本、长文本和图片混合       | 18.46 MB |

</details>

## 安装

请从 [GitHub Releases](https://github.com/halifox/maccy_for_windows/releases) 下载带有版本号的 NSIS 安装程序，并核对 GitHub Release 页面中对应安装包的 SHA256。

NSIS 安装程序仅为当前 Windows 用户安装到 `%LOCALAPPDATA%\Programs\maccy`，无需管理员权限；开始菜单快捷方式和登录启动项也仅属于当前用户。安装完成页可选择启动 Maccy，桌面快捷方式可在安装过程中选择。

升级请使用同一个 NSIS 安装程序：从应用的更新提示打开 GitHub Releases，下载新版安装程序并运行。安装程序会关闭正在运行的 Maccy，在原用户安装目录内替换程序文件，并保留剪贴板历史、设置和登录启动项。旧版全机安装需先由管理员卸载一次，再安装每用户版本。

卸载时默认保留 `%LOCALAPPDATA%\maccy` 中的剪贴板历史和设置。若要同时删除历史、固定项目、设置及其他 Maccy 本地数据，请在卸载页勾选删除选项；此操作不可撤销。

用户可见变化记录见 [`CHANGELOG.md`](CHANGELOG.md)。

## 从源码构建

开发环境要求：

- Windows x64；
- Visual Studio C++ 工具链；
- CMake 3.25 或更高版本；
- Ninja；
- vcpkg；
- C++20 编译器；
- NSIS，并确保 `makensis.exe` 在 `PATH` 中。

在 Visual Studio x64 Developer PowerShell 的仓库根目录运行下面这一条命令，即可完成 Release 配置、编译，并生成 NSIS 安装程序和 SHA-256 校验文件：

```powershell
cmake -DVCPKG_ROOT=C:/dev/vcpkg -P cmake/package-x64.cmake
```

`VCPKG_ROOT` 指向 vcpkg 根目录，默认版本从根目录的 `version.txt` 读取。需要临时覆盖时可传入 `-DMACCY_VERSION="X.Y.Z"`。首次运行会通过 `vcpkg.json` 安装依赖；产物和校验文件写入 `build/packages/`。脚本使用 x64 Visual Studio Release 配置，版本号会写入程序和安装包。

## 数据、隐私和删除

剪贴板历史包含用户可能不希望长期保存的密码、令牌、私人文本、图片和文件路径。应用默认将数据保存在：

```text
%LOCALAPPDATA%\maccy\maccy.db
```

SQLite 的 `-wal` 和 `-shm` 文件也是数据库的一部分。当前存储未提供应用层加密；拥有当前 Windows 用户数据访问权限的进程可能读取这些内容。请在使用密码管理器、银行信息或其他敏感数据时配置忽略规则，并阅读 [隐私和数据说明](PRIVACY.md)。

应用不包含遥测、剪贴板上传或后台自动下载安装服务。更新检查只请求 GitHub Releases 的公开版本信息；发现新版本后，应用会在用户确认后打开浏览器，不会自动下载或替换程序。

删除历史并不等同于取证意义上的安全擦除。需要彻底清理时，应退出应用后按照 [隐私和数据说明](PRIVACY.md) 删除数据库及其 WAL 文件。

## 许可证和第三方内容

除明确标注的第三方文件外，本项目源代码采用 MIT License，见 [`LICENSE`](LICENSE)。

第三方组件和视觉资源遵循各自的许可证，来源和分发说明见 [`THIRD_PARTY_NOTICES/README.md`](THIRD_PARTY_NOTICES/README.md)：

- Maccy 图标和视觉资源：MIT License，见 [`THIRD_PARTY_NOTICES/Maccy-LICENSE.txt`](THIRD_PARTY_NOTICES/Maccy-LICENSE.txt)；
- WTL、SQLite、Boost.Beast、Boost.JSON、Boost.Locale、OpenSSL 及其传递依赖：许可证和版权声明见发行包 `licenses/<port>/copyright` 目录，具体文件位置见第三方内容说明。

Maccy 的名称和 Logo 仍属于其相应权利人；本项目的许可证声明不构成商标或品牌授权。

## 参与贡献

欢迎提交问题、改进建议和 Pull Request。提交前请阅读：

- [贡献指南](CONTRIBUTING.md)；
- [安全政策](SECURITY.md)。

请不要在公开 Issue 中提交安全漏洞、密码、令牌或未脱敏的剪贴板内容。

## 致谢

感谢 [Alex Rodionov](https://github.com/p0deje) 和 Maccy 项目为 macOS 提供了优秀的剪贴板工具，也感谢其 MIT 许可证允许社区学习、修改和再利用相关软件与资源。
