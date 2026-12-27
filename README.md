<div align="center">

<img src="src/assets/app/maccy.png" alt="Maccy for Windows" width="120" height="120" />

# Maccy for Windows

轻量的 Windows 原生剪贴板管理器。按 <kbd>Win</kbd> + <kbd>V</kbd>，搜索、预览和复用复制过的文本、图片与文件。

[![Windows x64](https://img.shields.io/badge/Windows-x64-0078D4)](#安装)
[![最新版本](https://img.shields.io/github/v/release/halifox/maccy_for_windows)](https://github.com/halifox/maccy_for_windows/releases/latest)
[![发行版总下载量](https://img.shields.io/github/downloads/halifox/maccy_for_windows/total)](https://github.com/halifox/maccy_for_windows/releases)
[![MIT License](https://img.shields.io/badge/license-MIT-lightgrey)](LICENSE)

**[下载最新版](https://github.com/halifox/maccy_for_windows/releases/latest)** · [更新日志](CHANGELOG.md) · [提交问题](https://github.com/halifox/maccy_for_windows/issues)

[界面预览](#界面预览) · [性能测试](#最新版本的性能测试报告) · [安装](#安装) · [从源码构建](#从源码构建) · [优化历程](#技术选型与优化历程) · [32 KiB Trigram 位图](#trigram)

</div>

> [!WARNING]
>
> **本项目不是 Maccy 官方 Windows 版本，也不隶属于、代表或获得 Maccy 官方项目授权。**

> [!CAUTION]
>
> **关于杀毒软件误报：** 为实现全局快捷键和跨应用粘贴，本项目使用 `WH_KEYBOARD_LL` 监听低级键盘事件，并可能屏蔽按键后通过 `SendInput` 重放。`WH_KEYBOARD_LL + 屏蔽按键 + SendInput 重放` 正是杀软常见的键盘记录器、自动化工具或木马启发式特征，因此部分杀软可能将 Maccy 报告为木马或高风险程序。该行为本身不代表恶意，但行为模式确实很像。请从 [GitHub Releases](https://github.com/halifox/maccy_for_windows/releases) 下载程序，并核对 GitHub Release 页面中对应安装包的 SHA256。

## 界面预览

<div align="center">
  <img src="screenshot/screenshot_3.png" alt="Maccy 剪贴板历史、颜色色块和快捷键速查预览" width="60%" />
  <img src="screenshot/screenshot_5.png" alt="Maccy 偏好设置中的外观、预览、系统托盘和搜索选项" width="60%" />
</div>

## 最新版本的性能测试报告

上一版 **[正式版 v1.4.4](https://github.com/halifox/maccy_for_windows/releases/tag/v1.4.4)** 在 1,000 条图文历史下，首次打开前的私有内存为 **3.65 MiB**，打开后为 **4.24 MiB**。主程序大小为 **2.14 MiB**。[v1.4.4 内存与响应测试](docs/performance-memory.md)

**v1.4.5（测试提交 `4324e3f`）** 已将托盘、剪贴板监听和热键与历史窗口分开，并加入 [32 KiB Trigram 位图过滤器](#trigram)。以下是该提交的 Windows x64 Release 实测。

| 历史记录 | 首次打开前私有内存 | 首次搜索 | 后续搜索 | 清空后恢复列表 |
| --- | ---: | ---: | ---: | ---: |
| 200 条图文 | 2.39 MiB | 2.90 ms | 1.65 ms | 4.15 ms |
| 1,000 条图文 | **2.62 MiB** | 4.15 ms | **1.70 ms** | 14.00 ms |
| 1,000 条长文本 | **2.63 MiB** | 25.75 ms | **2.75 ms** | 17.43 ms |

图文库每四条有一张 360 × 240 PNG，其余为短文本。搜索计时从输入无匹配词到列表变为零行，首次包含位图构建，后续取每次启动后十轮的中位数再对两次启动求平均。私有内存指进程的私有提交量，工作集还包含共享页。默认保留 200 条未固定记录，1,000 条是预置测试规模。[最新窗口与数据库测试](docs/performance-search-pipeline.md)

## 安装

1. 在 [GitHub Releases](https://github.com/halifox/maccy_for_windows/releases/latest) 的 **Assets** 中下载 `MaccyForWindows-windows-x64-unsigned-<版本号>.exe` 和 `MaccyForWindows-windows-x64-sha256-<版本号>.txt`。
2. 在下载目录打开 PowerShell，运行下方命令，将输出与校验文件中同名安装包的 SHA256 对照。下载其他版本时请替换文件名中的版本号。
3. 确认一致后运行安装程序。默认安装到 `%LOCALAPPDATA%\Programs\maccy`，仅当前用户可用，无需管理员权限。

~~~powershell
Get-FileHash .\MaccyForWindows-windows-x64-unsigned-2026.12.0.exe -Algorithm SHA256
~~~

**第一次使用**　复制一段文字，按 <kbd>Win</kbd> + <kbd>V</kbd> 打开历史，直接输入关键词，按 <kbd>Enter</kbd> 复制选中项，或按 <kbd>Alt</kbd> + <kbd>Enter</kbd> 粘贴到原窗口。若快捷键冲突，可从托盘打开设置更改组合键。

<details>
<summary>默认快捷键与搜索方式</summary>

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

支持精确、模糊、正则和混合搜索，可查标题、文本正文和文件路径。图片可按标题查找，图片内文字暂不支持 OCR。常用记录可以固定，固定文本可以编辑。

</details>

**升级与卸载**　直接运行新版安装程序即可升级，历史、固定项和设置会保留。旧版全机安装需先由管理员卸载。卸载时默认保留数据，勾选删除本地数据后无法撤销。

**数据与隐私**　历史和设置保存在 `%LOCALAPPDATA%\maccy\maccy.db`，数据库无应用层加密。应用不上传剪贴板内容，无遥测。可按应用、格式或正则表达式排除敏感内容。更新检查向 GitHub 请求版本信息，用户自行下载和安装。[隐私、备份与清理说明](PRIVACY.md)

## 从源码构建

在 Windows x64 上安装 Visual Studio 的 C++ 桌面开发工具和 ATL、Windows SDK、CMake 3.25 及以上版本、Ninja 和 vcpkg。在 Visual Studio x64 Developer PowerShell 中进入仓库根目录，调整 vcpkg 路径后运行以下命令。

~~~powershell
$env:VCPKG_ROOT = 'C:\dev\vcpkg'
cmake --preset windows-x64-release
cmake --build --preset windows-x64-release --parallel
ctest --preset windows-x64-release
~~~

程序位于 `build/windows-x64-release-vcpkg/maccy.exe`。要复测搜索性能，单独构建基准目标。

~~~powershell
cmake --build --preset windows-x64-release --target maccy_search_benchmark
.\build\windows-x64-release-vcpkg\maccy_search_benchmark.exe
~~~

制作安装包还需安装 NSIS，将 `makensis.exe` 加入 `PATH`，并准备与编译工具集兼容的 MSVC 可分发运行库。打包脚本读取 `version.txt`，在 `build/packages/` 生成安装程序和 `MaccyForWindows-windows-x64-sha256-<版本号>.txt`。

~~~powershell
cmake -P cmake/package-x64.cmake
~~~

## 许可证和第三方内容

项目源码采用 [MIT 许可证](LICENSE)。Maccy 图标和视觉资源遵循原项目的 MIT 许可证。WTL 和 SQLite 的版权及许可文本随安装包分发。Maccy 名称和 Logo 归相应权利人所有，许可范围不包含商标或品牌授权。[第三方内容说明](THIRD_PARTY_NOTICES.md)

## 参与贡献

欢迎[报告问题](https://github.com/halifox/maccy_for_windows/issues)、提出建议或提交 Pull Request。反馈性能问题时，请附上 Windows 版本、显示缩放、历史条数、内容类型和复现步骤。请移除密码、令牌及私人剪贴板内容。安全漏洞请私下报告。[贡献指南](CONTRIBUTING.md) · [安全政策](SECURITY.md)

## 致谢

感谢 [Alex Rodionov](https://github.com/p0deje) 和 [Maccy](https://github.com/p0deje/Maccy) 的贡献者。每天在 Windows 和 macOS 之间切换时，我最想保留的体验，就是按一下快捷键，输入几个字，找到刚才复制过的内容。

---

## 技术选型与优化历程

### 为什么最终选择 Win32 + WTL

我最初用 Flutter 做了跨平台版本。当时，Windows 上的多窗口插件很难同时满足历史弹窗、预览和设置页的生命周期要求，后台内存也是个问题。我也尝试过 Rust + GPUI。后来用 Win32 + WTL 做出 Windows 版本时，早期记录的后台占用约为 4 MB。[Flutter 分支的开发记录](https://github.com/halifox/maccy_for_windows/blob/23950d8e60a176ebe76b9533b7dc1392b00f1297/README.md)

剪贴板工具大部分时间都待在托盘里。我优先考虑后台内存、按快捷键到看到列表的等待时间，以及把焦点还给原窗口的可靠性。最终采用 **C++20 + Win32 + WTL** 管理窗口和消息，GDI 绘制列表，WIC 解码图片，SQLite FTS5 搜索正文和路径。

<details>
<summary>Flutter、Qt、Electron、WinUI 3 的选型估算</summary>

下面是为比较开发成本和资源预算给出的粗略估计。假设 Windows x64 Release、小型搜索窗口、200 条本地记录、图片按需加载，内存取窗口打开后空闲时的进程私有提交量，启动时间从创建进程到第一次显示窗口。Electron 按应用进程树合计。四项均缺少本项目同机跑分，区间只用于估算，渲染后端、运行库、硬件和冷启动缓存都会影响结果。

| 候选方案 | 估算空闲私有内存 | 估算首次显示 |
| --- | ---: | ---: |
| Flutter Desktop | 30–100 MiB | 100–500 ms |
| Qt Widgets（C++） | 10–40 MiB | 30–200 ms |
| Electron | 80–250 MiB | 300–1,500 ms |
| WinUI 3（C++/WinRT） | 20–80 MiB | 100–600 ms |

</details>

**实际跑过的 Windows 对照**　我用同一台 Windows 11 机器比较了当时的 WTL 版本和两个 Rust 原型。WTL 从 SQLite 读取图片并解码，Slint 和 GPUI 从内存按需生成测试图案。每档启动三次，取中位数。

| 实现 | 200 条打开后私有内存 | 1,000 条打开后私有内存 | 1,000 条时的响应指标 |
| --- | ---: | ---: | --- |
| Win32 + WTL，v1.4.2 | 5.4 MiB | 12.6 MiB | 托盘唤起至列表就绪 14.8 ms |
| Slint，软件渲染 | 8.5 MiB | 8.7 MiB | 程序入口至首绘回调 37 ms |
| GPUI，DirectX 11 | 76.2 MiB | 76.2 MiB | 程序入口至首绘回调 162 ms |

三个时间值的起点和终点见表，托盘唤起和进程首绘不能直接排名。最有启发的是 Slint 的内存曲线。历史从 100 条增至 1,000 条时，WTL 窗口的 GDI 对象从 53 增至 278，增加的 225 个恰好等于新增图片数。于是我先改了缩略图的加载范围。[WTL 与 Slint](docs/performance-wtl-slint.md) · [GPUI 与 Slint](docs/performance-gpui-slint.md)

### 早期实现与测试基线

早期提交把正文和路径纳入全文索引，按用途读取剪贴板数据，把预览处理移到工作线程，随后让 UI 线程负责预览窗口。其他改动包括跳过冗余位图格式、启用增量回收、按序列号过滤自身写入、异步处理高频写入和限制正则扫描长度。Git 记录了这些改动，缺少逐项对照计时。

[全文索引](https://github.com/halifox/maccy_for_windows/commit/7f08344) · [按需读取](https://github.com/halifox/maccy_for_windows/commit/fc3cb3a) · [预览线程](https://github.com/halifox/maccy_for_windows/commit/13b57dd) · [位图与数据库](https://github.com/halifox/maccy_for_windows/commit/b901a43) · [写入回声](https://github.com/halifox/maccy_for_windows/commit/e12c74f) · [预览窗口](https://github.com/halifox/maccy_for_windows/commit/f540a8e) · [异步写入](https://github.com/halifox/maccy_for_windows/commit/5203881)

[v1.4.0 的内存记录](https://github.com/halifox/maccy_for_windows/blob/v1.4.0/README.md#内存测试)中，空库为 3.07 MB，1,000 条短文本为 8.38 MB，1,000 条长文本为 36.05 MB。早期记录缺少具体计数器和静置时间，后面的降幅均按各轮同条件对照计算。

### 先减少重复读取，再按可见范围加载图片

**第一轮 · 数据库和图片读取**　复用预编译的 SQLite 语句，减少剪贴板数据复制、搜索中的重复转换和无用的图片解码工作。1,000 条图文下，读取单张图片数据从 **48.5 μs 降至 18.1 μs**，窗口搜索至零行从 5.31 ms 降至 4.02 ms。但打开后仍有 278 个 GDI 对象，恢复全表仍需 19.42 ms。[数据库与图片测试](docs/performance-wtl-7458384.md)

**第二轮 · 列表和缩略图**　普通列表和置顶列表各自保留相同的前后缀，批量插入前预留空间。只为可见行及其附近加载缩略图，向上预取一屏、向下两屏。用记录版本、尺寸和请求令牌拦截过期图片。[列表与缩略图测试](docs/performance-wtl-9ad0f70.md)

| 1,000 条图文 | 优化前 | 优化后 |
| --- | ---: | ---: |
| 打开后 GDI 对象 | 278 | **42** |
| 打开后私有内存 | 12.38 MiB | **4.77 MiB** |
| 打开后工作集 | 30.12 MiB | **22.65 MiB** |
| 每轮搜索和清空的平均进程 CPU 时间 | 90.62 ms | **23.44 ms** |
| 清空后恢复全部行 | 19.66 ms | **16.10 ms** |

### 减少长文本常驻内存和大图峰值

**第三轮 · 数据与依赖**　当标题足够显示时，空查询直接跳过预览文本。搜索匹配结束后，列表释放用不到的长预览。预览、图标和缩略图线程按需创建，预览使用只读连接。主连接和预览连接的 SQLite 缓存分别调到 256 KiB、128 KiB，大查询结束并空闲 3 秒后请求释放缓存。剪贴板格式探测直接读取原缓冲区，保存队列采用 32 MiB 软预算。

4K 图片测试中，先把在途缩略图任务从两个减到一个，峰值仍有 168.81 MiB。继续追踪发现，选择图片格式时，SQLite 排序还带着整张图片的数据。改成先排序选出一条记录的 `rowid`，再读取对应图片，峰值降到 **67.56 MiB**。

| 同轮对照 | 优化前 | 优化后 |
| --- | ---: | ---: |
| 1,000 条长文本打开后私有内存 | 18.01 MiB | **3.58 MiB** |
| 1,000 条长文本清空恢复 | 27.30 ms | 19.20 ms |
| 4K 位图预览峰值提交量 | 169.73 MiB | **67.56 MiB** |
| 空库后台线程 | 8 | 5 |
| 直接 vcpkg 依赖 | 6 | 2 |
| Release 主程序大小 | 7.57 MiB | **2.14 MiB** |

更新检查改用 WinHTTP 和 Windows.Data.Json，语言处理改用 Win32，移除 Boost 和 OpenSSL。编译器也做了对照，体积优先的构建只再省约 135 KiB，图文恢复却多用 2 ms，因此保留 `/O2`。[内存、依赖与编译选项测试](docs/performance-memory.md)

### 把后台监听和历史窗口分开

**第四轮 · 窗口生命周期**　启动时由隐藏窗口接收剪贴板通知、托盘命令和热键。首次打开历史时才创建列表、字体和渲染资源，隐藏后复用窗口。这样把一部分启动工作移到了第一次打开历史的时刻。

| 1,000 条图文 | v1.4.4 | 分离后 |
| --- | ---: | ---: |
| 首次打开前私有内存 | 3.62 MiB | **2.60 MiB** |
| 首次打开前工作集 | 19.59 MiB | **13.99 MiB** |
| 首次打开前 GDI 对象 | 28 | 7 |
| 首次唤起 | 15.15 ms | 39.00 ms |
| 再次唤起 | 12.60 ms | 11.45 ms |
| 使用后隐藏的私有内存 | 4.39 MiB | 4.23 MiB |

最大的内存收益发生在第一次打开之前。打开过一次后，窗口资源会保留，以便下次快速唤起。[后台服务对照测试](docs/performance-background.md)

<a id="trigram"></a>

### 用 32 KiB Trigram 位图过滤器跳过无效扫描

**第五轮 · 精确搜索**　SQLite FTS5 已经能查正文和文件路径，但标题和预览也可能单独命中。1,000 条记录每条带 4,096 个预览字符时，一次无结果搜索仍可能扫描约 **410 万个字符**。

我给每个数据库连接加了一张 **32 KiB（262,144 位）** 的位图，只用它回答一个问题：**这个词有没有可能出现在任意一条标题或预览里？**

以搜索 `imagez` 为例，连续三个字符组成一个 Trigram。

~~~text
imagez  →  ima   mag   age   gez
位图        1     1     1     0
~~~

1. **建立位图。** 首次非空精确搜索遍历标题和预览，统一大小写后，把每个连续三元组映射到一个位并置为 1。
2. **发现缺位。** 如果某个字段包含 `imagez`，它就一定包含 `gez`。示例里 `gez` 对应的位是 0，因此可以跳过所有标题和预览，继续从 FTS5 查正文与路径，按 ID 取回命中记录。
3. **所有位都为 1。** 仍需逐字段确认。例如标题 `abc` 和预览 `bcd` 能覆盖 `abcd` 的两个三元组，但两处都没有完整的 `abcd`。哈希碰撞也只会增加复查机会。
4. **保持结果有效。** 只有完整扫描且版本一致时才启用位图。同连接写入、其他连接提交或字符转换环境变化都会触发重新检查。显式事务内绕过位图。少于三个 Unicode 码点的查询直接扫描，修复了 `😀X` 这类两个码点却占三个 UTF-16 单元的漏匹配。

**加入位图前后**，在 1,000 条合成长文本上，用不同关键词测得以下结果。每条预览有大量重复字符，适合位图排除。内容越多样，位图越容易填满，实际收益越小。

| 测量范围 | 优化前 | 加入位图后 | 加速比 |
| --- | ---: | ---: | ---: |
| 数据库首次查询，含位图构建 | 21.275 ms | 27.740 ms | 0.77× |
| 数据库预热后无命中，100 个词的单次中位耗时 | 20.6395 ms | **0.0451 ms** | **457.6×** |
| 数据库预热后仅正文命中一条，100 个词的单次中位耗时 | 20.8139 ms | **0.1924 ms** | **108.2×** |
| 数据库全部 211 次查询合计，含首次、全命中和清空 | 4,286.82 ms | 168.37 ms | 25.5× |
| 实际窗口预热后无命中，从输入到列表更新 | 23.825 ms | **2.725 ms** | **8.74×** |

上述百倍加速出现在预热后的两类数据库查询。首查多花约 6.5 ms，窗口还要处理线程调度和列表更新。回归测试枚举了 56 个短查询，在两种置顶位置下进行 112 次缓存与完整扫描对照，逐项核对 ID 顺序、预览和路径。[实现](src/Database.cpp) · [基准程序](tests/SearchBenchmark.cpp) · [证明、反例与测试条件](docs/performance-search-invariants.md)

### 缩短首次搜索和列表恢复时间

**第六轮 · 从输入到显示**　我继续处理上轮增加的首查开销。C 语言环境下直接转换 ASCII 大写字母，对连续重复的三元组只写一次。精确搜索原地压缩结果，减少整批搬移。存储线程合并相邻的待执行搜索，保留写入顺序，多个回调共用一次唤醒。列表复用本地化文本，按批次计算 DPI 和行高，减少逐行访问原生控件的次数。

| 1,000 条记录 | 优化前 | 优化后 |
| --- | ---: | ---: |
| 数据库首次正文搜索 | 28.087 ms | **18.721 ms** |
| 数据库全量命中 | 22.121 ms | **15.190 ms** |
| 长文本窗口首次无命中 | 31.55 ms | **25.75 ms** |
| 长文本连续输入至最终结果 | 27.80 ms | **21.70 ms** |
| 长文本清空恢复 | 19.43 ms | **17.43 ms** |
| 图文清空恢复 | 15.35 ms | **14.00 ms** |

长文本预热搜索维持在 2.75 ms。四组自动化测试各连续通过 20 次，60 轮连续输入均显示正确的最后一项。本机 DPI 下，置顶区位于顶部和底部的 18 组列表状态、行高和稳定画面均与基线一致。[完整测试报告](docs/performance-search-pipeline.md)
