<div align="center">

<img src="src/assets/app/maccy.png" alt="Maccy for Windows" width="120" height="120" />

# Maccy for Windows

轻量的 Windows 原生剪贴板管理器。按 <kbd>Win</kbd> + <kbd>V</kbd>，搜索、预览和复用复制过的文本、图片与文件。

[![Windows x64](https://img.shields.io/badge/Windows-x64-0078D4)](#安装与更新)
[![最新版本](https://img.shields.io/github/v/release/halifox/maccy_for_windows)](https://github.com/halifox/maccy_for_windows/releases/latest)
[![发行版总下载量](https://img.shields.io/github/downloads/halifox/maccy_for_windows/total)](https://github.com/halifox/maccy_for_windows/releases)
[![MIT License](https://img.shields.io/badge/license-MIT-lightgrey)](LICENSE)

**[下载最新版](https://github.com/halifox/maccy_for_windows/releases/latest)** · [更新日志](CHANGELOG.md) · [提交问题](https://github.com/halifox/maccy_for_windows/issues)

[功能特性](#功能特性) · [安装与更新](#安装与更新) · [快捷键](#快捷键) · [性能实测](#性能实测) · [数据与隐私](#数据与隐私) · [常见问题](#常见问题) · [从源码构建](#从源码构建)

</div>

| 图文历史 | 托盘私有内存 | 打开后私有内存 | 搜索至零行 |
| :---: | :---: | :---: | :---: |
| **1,000 条** | **3.65 MiB** | **4.24 MiB** | **3.20 ms** |

Windows x64 Release 实测，测试库含 750 条短文本和 250 张图片。每次启动做 5 轮无匹配查询，取两次启动的中位数均值。[查看测试条件](docs/performance-memory.md)

> 本项目受 macOS 版 [Maccy](https://github.com/p0deje/Maccy) 启发，由社区独立开发，与原项目无官方关联。

## 界面预览

<div align="center">
  <img src="screenshot/screenshot_3.png" width="60%" />
  <img src="screenshot/screenshot_5.png" width="60%" />
</div>

## 功能特性

- **查找历史**　输入关键词搜索标题、文本正文和文件路径，支持精确、模糊、正则和混合搜索。
- **预览内容**　在列表中查看图片缩略图，打开预览确认内容后再复制或粘贴。
- **固定常用内容**　将常用回复、命令或文件固定在列表中，随时编辑固定的文本。
- **控制记录范围**　按应用、剪贴板格式或正则表达式排除内容，也可以遵循 Windows 剪贴板历史排除标记。
- **本地保存**　历史记录和设置保存在当前 Windows 用户的电脑上。应用无遥测，不上传剪贴板内容。

## 安装与更新

1. 在 [最新发行版](https://github.com/halifox/maccy_for_windows/releases/latest) 的 **Assets** 中下载 `MaccyForWindows-<版本号>-x64.exe`，核对发布页上的 SHA-256 校验值。
2. 运行安装程序。默认安装到 `%LOCALAPPDATA%\Programs\maccy`，仅供当前用户使用，无需管理员权限。
3. 启动 Maccy，复制一段文字，按 <kbd>Win</kbd> + <kbd>V</kbd> 打开历史。输入关键词，用方向键选中记录，按 <kbd>Enter</kbd> 将它复制回剪贴板。

升级时直接运行新版安装程序。安装程序会关闭正在运行的 Maccy，并保留历史、设置和固定项。使用旧版全机安装的用户请先卸载旧版，再安装当前用户版本。

## 快捷键

下表按默认设置列出。打开历史后可以直接输入关键词。

| 快捷键 | 操作 |
| --- | --- |
| <kbd>Win</kbd> + <kbd>V</kbd> | 打开或隐藏剪贴板历史 |
| <kbd>↑</kbd> / <kbd>↓</kbd> | 选择上一条或下一条 |
| <kbd>Enter</kbd> | 将选中项复制回剪贴板 |
| <kbd>Alt</kbd> + <kbd>Enter</kbd> | 将选中项直接粘贴到原窗口 |
| <kbd>Ctrl</kbd> + <kbd>1</kbd> 至 <kbd>9</kbd> | 按列表右侧编号快速选用未固定的记录 |
| <kbd>Ctrl</kbd> + <kbd>Space</kbd> | 打开或关闭预览 |
| <kbd>Ctrl</kbd> + <kbd>P</kbd> | 固定或取消固定 |
| <kbd>Ctrl</kbd> + <kbd>D</kbd> | 删除选中项 |
| <kbd>Ctrl</kbd> + <kbd>,</kbd> | 打开设置 |
| <kbd>Esc</kbd> | 隐藏历史窗口 |

启用默认粘贴后，<kbd>Enter</kbd> 和 <kbd>Alt</kbd> + <kbd>Enter</kbd> 的操作互换。打开历史、预览、固定和删除的快捷键可以在设置中修改。

## 性能实测

在相同窗口尺寸下，图文历史从 200 条增加到 1,000 条，打开窗口后的私有内存增加了 **0.58 MiB**。长文本在搜索时仍需读取更多字符，搜索耗时也更长。

| 测试数据 | 托盘私有内存 | 打开后私有内存 | 搜索至零行 | 清空搜索后恢复全部行 |
| --- | ---: | ---: | ---: | ---: |
| 200 条图文 | 3.11 MiB | 3.66 MiB | 1.90 ms | 4.85 ms |
| 1,000 条图文 | 3.65 MiB | 4.24 MiB | 3.20 ms | 15.30 ms |
| 1,000 条长文本 | 3.56 MiB | 3.58 MiB | 24.60 ms | 19.20 ms |

Maccy 使用 C++20、WTL 和 GDI 构建原生窗口。列表按需读取预览文本，只为可见区域及附近的图片加载缩略图。图片预览先选出合适的格式，再读取图片数据。

| 本轮内存优化 | 优化前 | 优化后 | 降幅 |
| --- | ---: | ---: | ---: |
| 1,000 条图文打开后私有内存 | 4.89 MiB | **4.24 MiB** | 13.3% |
| 1,000 条图文打开后工作集 | 22.67 MiB | **20.79 MiB** | 8.3% |
| 1,000 条长文本打开后私有内存 | 18.01 MiB | **3.58 MiB** | 80.1% |
| 4K 位图预览峰值提交量 | 169.73 MiB | **67.56 MiB** | 60.2% |
| x64 Release 主程序体积 | 7.57 MiB | **2.14 MiB** | 71.8% |

测试基线为 `6d032cb`，优化版为 `59c102b`。托盘内存在首次打开窗口前采样，工作集包含共享页。搜索计时到列表行数更新为止。1,000 条为预置测试规模，默认保留 200 条未固定记录，设置上限为 999 条。

[内存优化与测试方法](docs/performance-memory.md) · [上轮性能对照](docs/performance-overview.md) · [列表与缩略图优化](docs/performance-wtl-9ad0f70.md) · [数据库与搜索优化](docs/performance-wtl-7458384.md) · [WTL 与 Slint](docs/performance-wtl-slint.md) · [GPUI 与 Slint](docs/performance-gpui-slint.md)

## 数据与隐私

| 项目 | 默认行为 |
| --- | --- |
| 历史和设置 | 保存在本机 SQLite 数据库 `%LOCALAPPDATA%\maccy\maccy.db` |
| 数据库加密 | 无应用层加密，能读取该文件的进程也可能读取历史内容 |
| 遥测和剪贴板上传 | 无 |
| 更新检查 | 可手动检查，或开启启动时检查。应用请求 GitHub Releases 版本信息，由用户下载和安装更新 |

剪贴板可能包含密码、令牌和私人文本。可以在设置中忽略密码管理器等应用，或配置内容过滤规则。数据库备份、WAL 文件和彻底清理步骤见[隐私和数据说明](PRIVACY.md)。

## 常见问题

<details>
<summary>按 Win + V 没有打开 Maccy，怎么办？</summary>

先从系统托盘打开 Maccy，检查设置中的全局快捷键。如果希望继续用 Win + V 打开 Windows 剪贴板历史，可以给 Maccy 指定其他组合键。

</details>

<details>
<summary>为什么搜索不到图片里的文字？</summary>

Maccy 可以按图片记录的标题搜索。当前版本不对图片进行文字识别（OCR）。

</details>

<details>
<summary>为什么安全软件可能报告风险？</summary>

为实现全局快捷键和跨应用粘贴，Maccy 使用 `WH_KEYBOARD_LL` 监听低级键盘事件，可能屏蔽按键并用 `SendInput` 重放。这些行为可能触发安全软件的启发式检测。请从 [GitHub Releases](https://github.com/halifox/maccy_for_windows/releases) 下载安装程序，并核对对应版本的 SHA-256 校验值。

</details>

<details>
<summary>卸载会删除我的历史记录吗？</summary>

默认保留历史记录和设置。要同时清除本地数据，请在卸载时勾选删除数据选项。删除不可撤销，请提前备份需要保留的记录。[数据清理说明](PRIVACY.md#删除和卸载)

</details>

## 从源码构建

在 Windows x64 上安装支持 C++20 的 Visual Studio C++ 工具链、CMake 3.25 或更高版本、Ninja、vcpkg 和 NSIS。确保 `makensis.exe` 在 `PATH` 中。

在 Visual Studio x64 Developer PowerShell 中进入仓库根目录，将下面的 vcpkg 路径替换为本机路径后运行：

```powershell
cmake -DVCPKG_ROOT=C:/dev/vcpkg -P cmake/package-x64.cmake
```

脚本通过 `vcpkg.json` 安装依赖，构建 Release 版本，并将 NSIS 安装程序和 `SHA256SUMS.txt` 写入 `build/packages/`。默认版本来自 `version.txt`，可在 `-P` 前添加 `-DMACCY_VERSION="X.Y.Z"` 覆盖。

## 参与贡献

欢迎[提交问题](https://github.com/halifox/maccy_for_windows/issues)、改进建议和 Pull Request。请先阅读[贡献指南](CONTRIBUTING.md)。公开日志和截图前，请移除密码、令牌及私人剪贴板内容。安全漏洞请按[安全政策](SECURITY.md)私下报告。

## 许可证与致谢

项目源码采用 [MIT 许可证](LICENSE)，单独标注的第三方内容按各自许可证分发。Maccy 图标和视觉资源采用 [MIT 许可证](THIRD_PARTY_NOTICES/Maccy-LICENSE.txt)。依赖及分发说明见[第三方声明](THIRD_PARTY_NOTICES/README.md)。Maccy 名称和 Logo 归相应权利人所有，许可证声明不构成商标或品牌授权。

感谢 [Alex Rodionov](https://github.com/p0deje) 和 Maccy 项目为 macOS 提供了优秀的剪贴板工具，也感谢其 MIT 许可证允许社区学习、修改和再利用相关软件与资源。
