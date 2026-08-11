# AGENTS.md

## 仓库现状
- M0 脚手架已落地：CMake/Ninja 工程、Qt 6.8 空窗口、GoogleTest、spdlog 日志、GitHub Actions CI、GPL-3.0。
- M1（题目与登录）尚未开工；`src/core/`、`src/providers/`、`src/common/` 目录暂不存在，规划见 TDD 第 5 章与 6.12。
- 文档为中文、UTF-8，文件名含全角字符与空格（`AlgoIDE 产品需求文档（PRD）.md` 等）：用 Read/Edit/Write 工具操作，不要用 PowerShell 的 Get-Content/Set-Content 读写（会乱码/破坏编码）。

## 文档即真相（动手前先读对应章节）
- `docs/AlgoIDE 产品需求文档（PRD）.md`（V1.0，已评审定稿）：范围与优先级、验收标准（第 30 章 AC-01~09）、关键决策（第 40 章 ADR）。
- `docs/AlgoIDE 技术设计文档（TDD）.md`（V0.3，草案）：实现设计。文件级设计在 6.12（M1/M2 类清单、信号/槽表、DI 约定）。
- 涉及设计的改动先查证再讨论，勿推翻已定决策，特别是：
  - Run/Test 双模式：驱动默认批量扫 `tests/*.in`，`--case` 从 stdin 读单用例（6.4.2 / 6.7）；
  - 登录主通道为"本地桥页面 + 粘贴 Cookie"，回调安全基线 6.1.1；自动回跳（自定义协议）为 P1；
  - LeetCode 接口 6.2.1 为"基线契约"，尚未联调回填；M1 第一张任务卡是 `tools/leetcode_probe` 联调工作包（6.2.2）；
  - 用户代码 C++17、应用 C++20、Qt 6.8 LTS；V0.1 无 Debugger；Session 用 DPAPI。

## 本机构建（Windows）
- 必须用与 Qt 预编译库 ABI 匹配的 MinGW（`E:/CPPLibs/Qt/Tools/mingw1310_64`），勿用系统 PATH 里的其他 g++（如 winlibs 15.1）。
- 配置命令：
  ```powershell
  cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug `
    -DCMAKE_PREFIX_PATH="E:/CPPLibs/Qt/6.8.2/mingw_64;E:/CPPLibs/spdlog/release" `
    -DCMAKE_C_COMPILER="E:/CPPLibs/Qt/Tools/mingw1310_64/bin/gcc.exe" `
    -DCMAKE_CXX_COMPILER="E:/CPPLibs/Qt/Tools/mingw1310_64/bin/g++.exe"
  cmake --build build
  ```
- 运行产物（algoide.exe / algoide_tests.exe）前需把 Qt 与 MinGW 的 bin 加入 PATH，否则报 0xc0000135（DLL 缺失）：
  ```powershell
  $env:PATH = "E:/CPPLibs/Qt/6.8.2/mingw_64/bin;E:/CPPLibs/Qt/Tools/mingw1310_64/bin;$env:PATH"
  ctest --test-dir build --output-on-failure
  ```
- 依赖坑（cmake/Spdlog.cmake 已处理，勿"修复"掉）：本机预编译 spdlog 是 MSVC 构建的，其 config 携带 `/Zc:__cplusplus` 且默认定义 `SPDLOG_FWRITE_UNLOCKED`，两者都会破坏 MinGW 构建——CMake 中已清空其接口选项并 `-U` 该宏。

## 文档更新约定
- 改 PRD/TDD 后同步版本号并追加"修订记录"表行（两文档头部均有该表）；新增技术决策按 TDD 15.4 记入 ADR 或 TDD。
- 提交遵循 Conventional Commits（TDD 15.3）；M0 验收通过后按里程碑节点提交。
