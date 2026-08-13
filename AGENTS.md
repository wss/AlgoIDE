# AGENTS.md

## 仓库现状
- M0/M1/M2 主体已落地：Qt 6.8.2（MSVC 2022 kit）+ CMake/Ninja、GoogleTest、spdlog、GitHub Actions CI、GPL-3.0；题目列表/详情/缓存、Run/Test 双模式、工具链/编译/运行引擎均已实现，详见 TDD 修订记录。
- M3 已落地：提交与判题闭环（SubmitPanel → SubmissionService 状态机「2s 快轮询 + 60s×5 兜底」→ 判题结果展示 + submission 表落库，超时保留可重提）、自定义用例管理（添加/编辑/启用停用/删除）、示例用例期望输出自动解析（questionData exampleTestcaseList + content `<pre>` 输出行）、NetworkClient 补齐 Origin/Referer/x-csrftoken；submit/check 已用真实登录态联调并回填 TDD 6.2.1（submission_id 为 JSON 数字、memory 为字节数且文案在 status_memory）。
- 登录为 WebEngine 唯一主通道（TDD 6.1）：`algoide_leetcode` 静态库（LeetCodeClient / LeetCodeSessionManager）+ `LoginWidget` 五态 UI；会话经 DPAPI 加密持久化（session 表），启动 restore + 异步 userStatus 校验；旧"本地桥页面 + 粘贴 Cookie"通道（SessionDialog / SessionImport / CallbackServer / 旧 SessionManager）已删除。应用构建必须用 MSVC（Windows 的 Qt WebEngine 只发行 MSVC 预编译库）。
- 文档为中文、UTF-8，文件名含全角字符与空格（`AlgoIDE 产品需求文档（PRD）.md` 等）：用 Read/Edit/Write 工具操作，不要用 PowerShell 的 Get-Content/Set-Content 读写（会乱码/破坏编码）。

## 文档即真相（动手前先读对应章节）
- `docs/AlgoIDE 产品需求文档（PRD）.md`（V1.2，已评审定稿）：范围与优先级、验收标准（第 30 章 AC-01~09）、关键决策（第 40 章 ADR）。
- `docs/AlgoIDE 技术设计文档（TDD）.md`（V1.3，草案）：实现设计。文件级设计在 6.12（类清单、信号/槽表、DI 约定）。
- 涉及设计的改动先查证再讨论，勿推翻已定决策，特别是：
  - Run/Test 双模式：驱动默认批量扫 `tests/*.in`，`--case` 从 stdin 读单用例（6.4.2 / 6.7）；
  - 登录唯一主通道为应用内 WebEngine 内嵌登录（6.1 / 6.1.2）：登录成功落库（DPAPI），启动 restore + 异步校验（AC-02 重启自动恢复）；401/403 → handleSessionExpired 全清；Cookie 注入按请求 URL 从 WebEngine 会话筛选；
  - LeetCode 接口 6.2.1 为"基线契约"，submit/check 已于 2026-08-13 真实联调回填（见 TDD 6.2.1 回填记录）；`tools/leetcode_probe` 支持 `--use-app-session`（DPAPI 会话直读）/`--code-file`/`--check`；
  - 提交链路（TDD 6.9）：Submit 面板 → SubmissionService（提交成功即落库 status=Pending，判题完成 UPDATE；首轮 2s 快轮询 + 60s×5 兜底，Timeout 本地保留可重提）；提交前默认自动本地测试（可跳过，失败用例会二次确认）；
  - 用例权威存储为 `tests/case_NNN.{in,out,meta.json}`（meta.json 存 source/enabled），`test_case` 表仅作 UI 索引；停用用例 = 改名 `.in.disabled`（驱动批量扫描只认 `*.in`）；示例期望输出从题面 HTML `<pre>` 块 "Output:" 行解析（AC-05）；
  - 用户代码 C++17、应用 C++20、Qt 6.8 LTS；V0.1 无 Debugger；Session 用 DPAPI。

## 本机构建（Windows）
- 必须用与 Qt 预编译库 ABI 匹配的 MSVC 2022（Qt kit 为 `E:/CPPLibs/Qt/6.8.2/msvc2022_64`）。Qt WebEngine 在 Windows 只发行 MSVC 预编译库，MinGW kit 无 WebEngine，因此不要再切回 MinGW 构建。
- 配置命令（先进入 VS2022 x64 开发环境）：
  ```powershell
  cmd /c "call `"E:\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat`" && cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_PREFIX_PATH=`"E:/CPPLibs/Qt/6.8.2/msvc2022_64;E:/CPPLibs/spdlog/release`" -DALGOIDE_BUILD_TESTS=ON"
  cmd /c "call `"E:\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat`" && cmake --build build"
  ```
- 运行产物（algoide.exe / algoide_tests.exe）前需把 Qt 的 bin 加入 PATH，否则报 0xc0000135（DLL 缺失）：
  ```powershell
  cmd /c "call `"E:\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat`" && set `"PATH=E:/CPPLibs/Qt/6.8.2/msvc2022_64/bin;%PATH%`" && ctest --test-dir build --output-on-failure"
  ```
- 依赖说明（cmake/Spdlog.cmake 已处理，勿"修复"掉）：本机预编译 spdlog 是 MSVC 构建的，MSVC 下可直接使用；其中 `WIN32 AND MINGW` 专属的选项清理与 `-USPDLOG_FWRITE_UNLOCKED` 仅对 MinGW 生效，MSVC 构建会自动跳过。
- 构建目录统一为 `build/`（MSVC 基线，原 build-msvc 重命名）；历史 MinGW 构建目录已删除。

## 文档更新约定
- 改 PRD/TDD 后同步版本号并追加"修订记录"表行（两文档头部均有该表）；新增技术决策按 TDD 15.4 记入 ADR 或 TDD。
- 提交遵循 Conventional Commits（TDD 15.3）；M0 验收通过后按里程碑节点提交。
