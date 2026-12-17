# AlgoIDE 第三方许可与内容边界

AlgoIDE 本体采用 GPL-3.0，见根目录 `LICENSE`。本文件记录第三方组件、对应源码获取方式以及平台内容边界；第三方组件仍分别适用其原始许可。

## 1. Qt 6.8 LTS

- 组件：Qt Core、Gui、Widgets、Network、Sql、Concurrent、Test、QML、Quick、Quick Controls、Quick Widgets、WebEngine Widgets 等。
- 项目：https://qt.io/ ，源码：https://code.qt.io/cgit/qt/ 与 https://github.com/qt 。
- 本项目的开源分发以 Qt 官方动态库和 LGPL-3.0 路径为基础，不使用 Qt Commercial 专属授权。Qt 各模块及例外条款以对应源码树中的许可声明为准。
- 应用通过 Windows DLL 动态链接 Qt，安装包保留未修改的 Qt 运行库，用户可使用兼容的 Qt 6.8 构建替换。AlgoIDE 源码与构建文件完整公开，可用于重新构建和链接修改后的 Qt。
- LGPL-3.0、GPL-3.0、GPL-2.0 与 Qt GPL exception 原文位于 `licenses/qt/`。
- Qt 源码获取入口：https://download.qt.io/official_releases/qt/6.8/6.8.2/ 。若发布时升级 Qt，应同步更新版本、许可文本和对应源码入口。

## 2. Qt WebEngine / Chromium 及其依赖

- Qt WebEngine 包含 Chromium、V8、WebRTC、FFmpeg、ICU、SQLite 等大量第三方组件，不能仅用 Qt 的 LGPL 条款概括。
- Chromium 主许可原文：`licenses/qtwebengine/CHROMIUM-LICENSE.txt`。
- Qt WebEngine 许可原文：`licenses/qtwebengine/licenses/`。
- 与 Qt 6.8.2 对应的 WebEngine 许可说明及各第三方组件 attribution：`licenses/qtwebengine/qtwebengine-licensing.html`、`licenses/qtwebengine/third-party/`。
- 上游源码：https://code.qt.io/cgit/qt/qtwebengine.git/ 与 https://chromium.googlesource.com/chromium/src/ 。
- 分发包不得删除这些 notices；升级 Qt WebEngine 时必须重新生成或复制同版本 attribution，不应沿用旧版本清单。

## 3. MinGW-w64 / GCC / GDB（可选内置工具链）

- 项目：https://www.mingw-w64.org/ 、https://gcc.gnu.org/ 、https://sourceware.org/gdb/ 。
- GCC、GDB 及多数构建工具通常采用 GPL-3.0-or-later，并可能带 GCC Runtime Library Exception；MinGW-w64 运行库、winpthreads、其他运行组件及各自依赖可能使用不同许可。必须以实际随包工具链中的 `COPYING`、`LICENSE`、`licenses` 和包清单为准。
- 对应源码入口：https://sourceware.org/mingw-w64/ 、https://gcc.gnu.org/releases.html 、https://sourceware.org/gdb/download/ 。若使用第三方预编译发行版，还应保留该发行版提供的对应源码获取信息和全部许可文件。
- 本次本机验证基线为 WinLibs `gcc-16.2.0-mingw-w64ucrt-14.0.0-r3`（GDB 18.1、UCRT、POSIX threads），以随包 `toolchains/mingw/version_info.txt` 为准。安装包只剔除额外语言前端、独立开发工具、文档和 Python 自测数据，保留 C++ 编译、链接、GDB 与 Python pretty printer 所需文件，不修改保留的第三方二进制。
- 主要对应版本许可原文位于 `licenses/toolchain/`，上游 URL 与 SHA-256 见该目录 `provenance.json`，源码定位见 `SOURCE_ACCESS.md`。打包同时保留工具链目录内已有的许可文件。发布者必须核对实际二进制版本、WinLibs 构建配置与所有保留依赖，并提供对应完整源码或符合 GPL 的等价源码获取方式；本说明不是对任意工具链发行版的合规担保。

## 4. spdlog

- 用途：日志。
- 固定版本：v1.15.3。
- 许可：MIT。
- 上游源码与许可：https://github.com/gabime/spdlog/tree/v1.15.3 。
- 许可原文：`licenses/spdlog/LICENSE.txt`；其 fmt 依赖的 MIT 许可见 `licenses/spdlog/FMT-LICENSE.txt`，上游为 https://github.com/fmtlib/fmt 。

## 5. GoogleTest

- 用途：仅用于开发和 CI 测试，不是 AlgoIDE 运行功能的一部分。
- 固定版本：v1.16.0。
- 许可：BSD-3-Clause。
- 上游源码与许可：https://github.com/google/googletest/tree/v1.16.0 。
- 许可原文：`licenses/googletest/LICENSE.txt`。

## 6. Figma 风格 squircle 几何参考

- 用途：QML `Squircle` 与原生 QWidget 共用的连续曲率风格圆角路径。
- 几何参考：https://github.com/phamfoo/figma-squircle ，并参考 Figma 文章《Desperately Seeking Squircles》公开的曲率渐入构造。
- 项目内为 C++ / `QPainterPath` 独立移植，不引入 JavaScript 运行时。
- 许可：MIT，Copyright (c) 2021 Tien Pham；许可原文位于 `licenses/figma-squircle/LICENSE.txt`。
- 该实现描述的是 Figma 风格近似，不宣称路径的所有节点均达到严格 G2 连续。

## 7. LeetCode 平台内容与商标

- AlgoIDE 是非官方、独立的社区项目，与 LeetCode / 力扣及其运营方不存在隶属、赞助或背书关系。“LeetCode”“力扣”及相关标识归其权利人所有，GPL-3.0 不授予这些商标或平台内容的额外权利。
- 应用只通过用户主动登录后的正常会话访问公开接口，不绕过验证码、登录、访问控制或会员限制，不提供共享账号、凭据提取或会员解锁能力。
- 已知 `paidOnly=true` 的题目仅保留题号、标题、难度、标签和会员标记等摘要。社区版不获取或展示其详情、不提交其答案、不读取或写入其详情缓存，统一引导用户到官方题目页。即使用户拥有会员资格，本社区版也不承担会员题详情分发。
- 题目正文、图片、测试数据、在线判题结果与网站内容的权利不因本项目采用 GPL-3.0 而改变。普通免费题详情只在用户本机按现有缓存策略使用；仓库测试夹具采用自编内容，不分发真实会员题面。
- 不提供 LeetCode API 稳定性或可用性的保证。发布者和使用者应遵守适用法律法规、平台服务条款、robots/访问规则与内容授权；若平台要求停止某种访问，应优先停止或调整该功能。
- 开源许可无法自动消除所有版权、商标、合同或反不正当竞争风险。公开发行前仍应进行实际发布物审计；如面向商业分发或存在争议，应咨询具备相应资质的法律专业人士。

## 8. 发布检查

1. 对最终 ZIP / 安装包运行许可审计，而不是只检查源码仓库。
2. 确认 `LICENSE`、`THIRD_PARTY_NOTICES.md` 和 `licenses/` 均存在。
3. 确认 Qt、WebEngine 和内置工具链的版本与 notices 一致。
4. 确认工具链对应源码获取方式和运行库例外条款完整。
5. 确认安装包和测试夹具不含会员题面、用户 Cookie、账号信息或真实用户数据。
