# AlgoIDE

> 安装即用 · 登录题库 · 本地写 C++ 刷题

AlgoIDE 是面向算法练习的 **原生 Windows 桌面 IDE**（Windows 10/11 x64）。
目标不是再造通用编辑器，而是把「登录 LeetCode → 选题 → 写代码 → 本地编译运行 / 测例 → 提交判题 → 可选调试」收成一条主路径：少配置、会话可恢复、刷题不被环境折腾打断。

An install-and-go native Windows IDE for algorithm practice: sign in to LeetCode, pick a problem, write C++17, build / run / test locally, submit, and debug with GDB — without wrestling PATH and toolchains.

---

## 能做什么

| 能力 | 说明 |
|---|---|
| 题库与登录 | 应用内 WebEngine 登录 leetcode.cn；会话 DPAPI 加密落库，重启可恢复 |
| 题目浏览 | 全量列表（中文标题优先）、搜索、难度/标签筛选、已做标记、详情与示例 |
| 本地编码 | C++17 编辑器：高亮、补全（片段 + 库函数）、行号、查找替换、自动保存 |
| Run / Test | 内置 MinGW 编译；自定义输入运行；示例 + 自定义用例批量测试 |
| 提交判题 | 一键提交；快轮询 + 兜底轮询；结果与历史提交展示 |
| 调试 | GDB/MI：断点、单步、调用栈、局部变量 / 监视；vector / map 等刷题向可读展示 |
| 设置与发布 | 主题、超时、字体等设置；ZIP 便携包 +（可选）安装向导 |

---

## 技术栈

| 项 | 选型 |
|---|---|
| 应用语言 / GUI | C++20 / Qt 6.8 LTS（Widgets + WebEngine + QQuickWidget/QML） |
| 用户代码 | C++17（与 LeetCode 判题环境对齐） |
| 构建 | CMake ≥ 3.20 + Ninja |
| 应用编译器 | **MSVC 2022**（Windows 上 Qt WebEngine 仅提供 MSVC 预编译库） |
| 用户代码工具链 | 内置 / 本机 MinGW-w64（g++、gdb） |
| UI / 主题 | QSS + palette（深/浅主题；QML 控件复用同一色板） |
| 存储 | SQLite（题目缓存、会话、设置、提交记录；会话 Cookie DPAPI 加密落库） |
| 测试 / 日志 | GoogleTest / spdlog（见 [`third_party/`](third_party/README.md)，可跳转上游仓库） |
| 协议 | GPL-3.0 |

---

## 仓库结构

```text
AlgoIDE/
├── src/
│   ├── app/          入口与组合根（Application 装配）
│   ├── ui/           Qt Widgets + QML 试点（题目列表 QQuickWidget）
│   ├── core/         业务服务：编译、运行、测试、提交、工作区、GDB 调试、设置
│   ├── infra/        进程、网络、SQLite、日志、DPAPI 安全存储
│   ├── providers/    LeetCode：Client / Session / Provider / DTO
│   ├── plugins/      编辑器插件 SDK + 内置高亮 / 补全
│   ├── common/       数据结构、错误码、版本头
│   └── resources/    主题 QSS、lc_support.h、algoide_stl.h
├── qml/              QML 源（URI AlgoIDE，如 ProblemList.qml）
├── tests/unit/       GoogleTest 单元测试与 fixtures
├── tools/            联调小工具（如 leetcode_probe）
├── cmake/            Spdlog、GoogleTest、CPack 打包
├── third_party/      第三方依赖说明与本地克隆入口（上游 GitHub 链接）
├── docs/             PRD / TDD / 设计规格与实现计划
├── AGENTS.md         给 AI / 协作者的仓库约定与构建口径
├── PRODUCT.md        产品定位与视觉原则（简版）
└── README.md         本文件
```

更细的目录与决策说明见 [docs/README.md](docs/README.md)。

---

## 本机构建（Windows）

前置：

1. Visual Studio 2022（含 MSVC x64 工具集）
2. Qt 6.8.`*` **msvc2022_64**，并安装 **WebEngine** 模块
3. spdlog / GoogleTest：可选执行 `pwsh -File third_party/fetch-deps.ps1` 拉到 `third_party/`；也可本机预编译或由 CMake FetchContent 兜底（详见 [third_party/README.md](third_party/README.md)）

```powershell
# 在 VS2022 x64 开发者环境中执行；将 <Qt> / <spdlog>（可选）换成你的安装路径
# 若 PATH 上有其它 ninja，可加：-DCMAKE_MAKE_PROGRAM="<VS>/Common7/IDE/CommonExtensions/Microsoft/CMake/Ninja/ninja.exe"
cmake -S . -B build -G Ninja `
  -DCMAKE_BUILD_TYPE=Debug `
  -DCMAKE_PREFIX_PATH="<Qt>/6.8.2/msvc2022_64;<spdlog>/release" `
  -DALGOIDE_BUILD_TESTS=ON

cmake --build build

# 跑测试前把 Qt bin 加入 PATH，否则缺 DLL（0xc0000135）
$env:PATH = "<Qt>/6.8.2/msvc2022_64/bin;$env:PATH"
ctest --test-dir build --output-on-failure
```

产物：`build/algoide.exe`。日常开发版本串为 `x.y.z-dev`；发版加 `-DALGOIDE_RELEASE=ON`。

打包（ZIP +（可选）Qt IFW 安装向导；同时部署 QML 依赖，`windeployqt` 使用 `--qmldir qml`）：

```powershell
cmake --build build --target package
```

CI：push / PR 走 `.github/workflows/ci.yml`；打 `v*` tag 走 release 工作流上传 ZIP。

---

## 文档

| 文档 | 用途 |
|---|---|
| [PRODUCT.md](PRODUCT.md) | 用户、定位、品牌与设计原则 |
| [docs/AlgoIDE 产品需求文档（PRD）.md](docs/AlgoIDE%20产品需求文档（PRD）.md) | 范围、优先级、验收（AC）、ADR |
| [docs/AlgoIDE 技术设计文档（TDD）.md](docs/AlgoIDE%20技术设计文档（TDD）.md) | 架构与模块设计 |
| [docs/README.md](docs/README.md) | 文档目录索引 |
| [AGENTS.md](AGENTS.md) | 协作约定、构建口径、勿踩坑清单 |

---

## 里程碑（摘要）

| 阶段 | 状态 | 内容 |
|---|---|---|
| M0 | 已落地 | CMake / CI / 测试 / 日志 / 空窗脚手架 |
| M1 | 已落地 | WebEngine 登录、题目列表 / 详情 / 缓存 |
| M2 | 已落地 | 工作区、工具链、编译与 Run |
| M3 | 已落地 | 本地 Test、提交与判题轮询 |
| M4+ | 已落地 | 编辑器插件、补全增强、全量题库与中文标题、设置与打包 |
| 调试 | 已落地 | GDB/MI、调试面板、STL 刷题向展示 |

详细修订以 PRD / TDD 头部「修订记录」为准。

---

## 非官方声明与内容边界

AlgoIDE 是独立的非官方社区项目，与 LeetCode / 力扣及其运营方无隶属、赞助或背书关系。项目不绕过登录、验证码、访问控制或会员限制；已知会员题只显示摘要与 VIP 标识，详情统一跳转官方页面，不在应用内读取、展示、缓存或提交。

GPL-3.0 仅覆盖 AlgoIDE 自身代码，不代表平台题面、测试数据、商标或在线内容随之开源。使用者和发布者应遵守平台服务条款及内容授权；完整说明见 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)。

## License

[GPL-3.0](LICENSE)。第三方组件适用各自许可，发布包同时携带 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) 与 [`licenses/`](licenses/) 中的许可原文。
