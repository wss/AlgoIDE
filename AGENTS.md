# AGENTS.md

## 仓库现状
- M0/M1/M2 主体已落地：Qt 6.8.2（MSVC 2022 kit）+ CMake/Ninja、GoogleTest、spdlog、GitHub Actions CI、GPL-3.0；题目列表/详情/缓存、Run/Test 双模式、工具链/编译/运行引擎均已实现，详见 TDD 修订记录。
- 登录为 WebEngine 唯一主通道（TDD 6.1）：`algoide_leetcode` 静态库（LeetCodeCookie / LeetCodeClient / LeetCodeSessionManager / LeetCodeSessionStore）+ `LoginWidget` 五态 UI；会话经 DPAPI 加密持久化（session 表），启动 restore + 异步 userStatus 校验；旧"本地桥页面 + 粘贴 Cookie"通道（SessionDialog / SessionImport / CallbackServer / 旧 SessionManager）已删除。应用构建必须用 MSVC（Windows 的 Qt WebEngine 只发行 MSVC 预编译库）。
- 文档为中文、UTF-8，文件名含全角字符与空格（`AlgoIDE 产品需求文档（PRD）.md` 等）：用 Read/Edit/Write 工具操作，不要用 PowerShell 的 Get-Content/Set-Content 读写（会乱码/破坏编码）。

## 文档即真相（动手前先读对应章节）
- `docs/AlgoIDE 产品需求文档（PRD）.md`（V1.1，已评审定稿）：范围与优先级、验收标准（第 30 章 AC-01~09）、关键决策（第 40 章 ADR）。
- `docs/AlgoIDE 技术设计文档（TDD）.md`（V1.2，草案）：实现设计。文件级设计在 6.12（M1/M2 类清单、信号/槽表、DI 约定）。
- 涉及设计的改动先查证再讨论，勿推翻已定决策，特别是：
  - Run/Test 双模式：驱动默认批量扫 `tests/*.in`，`--case` 从 stdin 读单用例（6.4.2 / 6.7）；
  - 登录唯一主通道为应用内 WebEngine 内嵌登录（6.1 / 6.1.2）：登录成功落库（DPAPI），启动 restore + 异步校验（AC-02 重启自动恢复）；401/403 → handleSessionExpired 全清；Cookie 注入按请求 URL 从 WebEngine 会话筛选；
  - LeetCode 接口 6.2.1 为"基线契约"，尚未联调回填；M1 第一张任务卡是 `tools/leetcode_probe` 联调工作包（6.2.2）；
  - 用户代码 C++17、应用 C++20、Qt 6.8 LTS；V0.1 无 Debugger；Session 用 DPAPI。

## 本机构建（Windows）
- 必须用与 Qt 预编译库 ABI 匹配的 MSVC 2022（Qt kit 为 `E:/CPPLibs/Qt/6.8.2/msvc2022_64`）。Qt WebEngine 在 Windows 只发行 MSVC 预编译库，MinGW kit 无 WebEngine，因此不要再切回 MinGW 构建。
- 配置命令（先进入 VS2022 x64 开发环境）：
  ```powershell
  cmd /c "call `"E:\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat`" && cmake -S . -B build-msvc -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_PREFIX_PATH=`"E:/CPPLibs/Qt/6.8.2/msvc2022_64;E:/CPPLibs/spdlog/release`" -DALGOIDE_BUILD_TESTS=ON"
  cmd /c "call `"E:\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat`" && cmake --build build-msvc"
  ```
- 运行产物（algoide.exe / algoide_tests.exe）前需把 Qt 的 bin 加入 PATH，否则报 0xc0000135（DLL 缺失）：
  ```powershell
  cmd /c "call `"E:\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat`" && set `"PATH=E:/CPPLibs/Qt/6.8.2/msvc2022_64/bin;%PATH%`" && ctest --test-dir build-msvc --output-on-failure"
  ```
- 依赖说明（cmake/Spdlog.cmake 已处理，勿"修复"掉）：本机预编译 spdlog 是 MSVC 构建的，MSVC 下可直接使用；其中 `WIN32 AND MINGW` 专属的选项清理与 `-USPDLOG_FWRITE_UNLOCKED` 仅对 MinGW 生效，MSVC 构建会自动跳过。
- 历史 MinGW 构建目录 `build/` 保留可删，不代表当前构建基线；当前基线目录为 `build-msvc/`。

## 文档更新约定
- 改 PRD/TDD 后同步版本号并追加"修订记录"表行（两文档头部均有该表）；新增技术决策按 TDD 15.4 记入 ADR 或 TDD。
- 提交遵循 Conventional Commits（TDD 15.3）；M0 验收通过后按里程碑节点提交。
