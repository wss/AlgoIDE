# AGENTS.md

## 仓库现状
- M0/M1/M2 主体已落地：Qt 6.8.2（MSVC 2022 kit）+ CMake/Ninja、GoogleTest、spdlog、GitHub Actions CI、GPL-3.0；题目列表/详情/缓存、Run/Test 双模式、工具链/编译/运行引擎均已实现，详见 TDD 修订记录。
- M3 已落地：提交与判题闭环（SubmitPanel → SubmissionService 状态机「2s 快轮询 + 60s×5 兜底」→ 判题结果展示 + submission 表落库，超时保留可重提）、自定义用例管理（添加/编辑/启用停用/删除）、示例用例期望输出自动解析（questionData exampleTestcaseList + content `<pre>` 输出行）、NetworkClient 补齐 Origin/Referer/x-csrftoken；submit/check 已用真实登录态联调并回填 TDD 6.2.1（submission_id 为 JSON 数字、memory 为字节数且文案在 status_memory）。
- M4 已落地（TDD 6.13 / PRD ADR-07 编辑器能力插件化）：① 编辑器插件系统——`src/plugins/`（editor_plugin_api.h 接口 SDK：IEditorPlugin/ISyntaxHighlightProvider/ICompletionProvider；PluginManager：QPluginLoader 扫描加载）；内置插件 cpp_highlight/cpp_completion 为 qt_add_plugin 动态库，随包分发/构建收集到 `build/plugins/editor/`（POST_BUILD 拷到 exe 旁 plugins/editor/），与第三方插件同通道；② CodeEditorView 升级：行号区、当前行/错误行/括号匹配、自动缩进、neovim 风格补全弹窗（≥2 字符自动触发、Ctrl+Space 手动、Up/Down/Enter/Tab/Esc）、FindBar 查找替换；③ UI 修复：快捷键对齐 PRD 20.2（F6 编译运行/F7 本地测试/Ctrl+S/Ctrl+F/Ctrl+H/Ctrl+Tab）、Submit 面板按钮接线修复、60s 自动保存、状态栏光标行列+C++17、Log 面板 tail 视图、主题 QSS 资源修复（qrc 前缀 /resources + Q_INIT_RESOURCE）。
- M4.5 已落地（PRD 8.1/8.2 V1.4，TDD V1.7）：① 题目列表全量分页拉取——`IProblemProvider::fetchAllProblems()`（默认实现退化为单页），LeetCodeProvider 每波 4 页并发（QtFuture::whenAll 迭代器重载 + 手动 QPromise 收尾；注意 Qt 6.8 的 then 不解包嵌套 future 且 whenAll 需非常量迭代器），首波失败收尾由缓存兜底，结果按题号升序（数字优先、LCP 等殿后）；实测 leetcode.cn total=4407、约 11 秒拉满；缓存 freshness 键升级为 `problem_list_fetched_at_v2`（升级后强制重拉一次全量）；② 中文标题——列表接口 titleCn / topicTags nameTranslated（questionData 用 translatedName，DTO 双名兼容）→ `problem_cache.title_cn` 列（ALTER 迁移）→ 列表展示/搜索/详情标题优先中文（Problem::displayTitle / TranslatedTitleRole）；③ 补全增强——代码片段（fori/forr/ifs/while/main/classs/lnode/tnode/sortv/dbg/twoptr/lambda，`$0` 占位 → CompletionCandidate.cursorOffset → 编辑器光标定位）、库函数表（cmath/cstring/cstdio/cstdlib/algorithm/numeric，detail 标头）、std/容器成员扩充、注释/字符串内抑制、≥3 字符前缀子序列模糊匹配兜底、弹窗前缀加粗、snippet 与关键字同 display 时片段优先；补全插件版本 1.1.0。
- M4.6 已落地（PRD V1.5 / TDD V1.8，V0.1 审计修复与体验打磨）：① 题目系统——列表右侧 ✅ 已做标记（status 字段 + `problem_cache.status` 列），分页中途失败重试一次、不完整结果不覆盖缓存（`ProblemListFetchResult.complete`），手动刷新强制重拉（`refreshList(force)`），`problem_cache.question_id` 列持久化真实 questionId（提交用），离线排序与在线一致，标签筛选 UI，详情示例输入/输出渲染；② 网络与提交——NetworkClient 指数退避重试（2s/4s/8s×3，仅传输类失败；`postJson(url, body, maxRetries)`）+ 超时 abort + 0xE00C ServerError 区分 HTTP 错误，401/403 统一 SessionExpired，判题轮询断网不误报超时（`JudgeResult.networkError`），提交失败分级 + SubmitPanel 内联展示，历史提交详情（`SubmissionService::loadRecord`），选题取消在途轮询（`cancel()` 代数），`session` 表 expires_at/username 落库（离线恢复回显用户名），WebEngine 导航域名白名单，错误码统一目录 `err::errorText()`（0xE001~0xE00C）；③ 核心引擎——Job Object 入 job 失败 taskkill 兜底，TaskExecutor 析构护栏，时间戳统一 UTC，日志目录迁 `%APPDATA%/AlgoIDE/logs`，`workspace.last_open_at` 更新，停用示例用例重开复用，编译错误列号解析，TypeCodec 注册表补强，TestResult 携带耗时/退出码/超时/崩溃；④ 编辑器与 UI——主题切换全组件刷新（高亮器 `reloadColors` 改 slot），选题前保存草稿，编辑器只读态（未选题不可编辑），FindBar 全词 + 全匹配高亮 + 关闭焦点回编辑器，补全弹窗滚动/失焦行为，Ctrl+Enter 显式处理，自动保存判脏，编辑器未保存圆点，插件重复 ID/IID 校验，ToolchainOverlay 打开诊断日志，状态栏 Ready/UTF-8/工具链名，Manual Mode 横幅，仅编译动作 Ctrl+B；⑤ 设置与发布——`SettingsService`（settings 表 KV）+ 设置页（自动保存间隔/运行与编译超时/判题轮询/缓存新鲜度/主题持久化），CPack 打包（`cmake/Packaging.cmake`：NSIS 可选，无 NSIS 回退 ZIP 便携包；内置 MinGW-w64 工具链从 PATH 探测收集，`-DALGOIDE_MINGW_ROOT=` 可指定），启动耗时/内存测量日志（AC-08 基线）。
- V1.9 已落地（TDD V1.9）：题库快路径——有缓存时启动/登录/刷新立刻展示 SQLite 列表，后台 `GET /api/problems/all/` 刷 ✅，按 `titleSlug` 差分只补新题（再按 slug 拉 `questionTitle` 补中文标题/标签）；全量 GraphQL 分页仅空库或新题过多时执行。登录展示名：`userStatus.realName` 优先（cn 昵称），回退 `username` / `userSlug`。
- 调试已落地：GDB/MI 长驻会话（`GdbMiSession` / `DebuggerService`）、调试面板、断点与单步；`-g -O0` 编 `main_debug.exe`；加载 libstdc++ pretty printer，vector / `unordered_map` 等刷题向可读展示。
- 登录为 WebEngine 唯一主通道（TDD 6.1）：`algoide_leetcode` 静态库（LeetCodeClient / LeetCodeSessionManager）+ `LoginWidget` 五态 UI；会话经 DPAPI 加密持久化（session 表），启动 restore + 异步 userStatus 校验；旧"本地桥页面 + 粘贴 Cookie"通道（SessionDialog / SessionImport / CallbackServer / 旧 SessionManager）已删除。应用构建必须用 MSVC（Windows 的 Qt WebEngine 只发行 MSVC 预编译库）。
- 文档为中文、UTF-8，文件名含全角字符与空格（`AlgoIDE 产品需求文档（PRD）.md` 等）：用 Read/Edit/Write 工具操作，不要用 PowerShell 的 Get-Content/Set-Content 读写（会乱码/破坏编码）。

## 文档即真相（动手前先读对应章节）
- `docs/AlgoIDE 产品需求文档（PRD）.md`（V1.5，已评审定稿）：范围与优先级、验收标准（第 30 章 AC-01~09）、关键决策（第 40 章 ADR）。
- `docs/AlgoIDE 技术设计文档（TDD）.md`（V1.8，草案）：实现设计。文件级设计在 6.12（类清单、信号/槽表、DI 约定）；编辑器插件系统在 6.13。
- 涉及设计的改动先查证再讨论，勿推翻已定决策，特别是：
  - Run/Test 双模式：驱动默认批量扫 `tests/*.in`，`--case` 从 stdin 读单用例（6.4.2 / 6.7）；
  - 登录唯一主通道为应用内 WebEngine 内嵌登录（6.1 / 6.1.2）：登录成功落库（DPAPI），启动 restore + 异步校验（AC-02 重启自动恢复）；401/403 → handleSessionExpired 全清；Cookie 注入按请求 URL 从 WebEngine 会话筛选；
  - LeetCode 接口 6.2.1 为"基线契约"，submit/check 已于 2026-08-13 真实联调回填（见 TDD 6.2.1 回填记录）；`tools/leetcode_probe` 支持 `--use-app-session`（DPAPI 会话直读）/`--code-file`/`--check`；
  - 提交链路（TDD 6.9）：Submit 面板 → SubmissionService（提交成功即落库 status=Pending，判题完成 UPDATE；首轮 2s 快轮询 + 60s×5 兜底，Timeout 本地保留可重提）；提交前默认自动本地测试（可跳过，失败用例会二次确认）；
  - 用例权威存储为 `tests/case_NNN.{in,out,meta.json}`（meta.json 存 source/enabled），`test_case` 表仅作 UI 索引；停用用例 = 改名 `.in.disabled`（驱动批量扫描只认 `*.in`）；示例期望输出从题面 HTML `<pre>` 块 "Output:" 行解析（AC-05）；
  - 用户代码 C++17、应用 C++20、Qt 6.8 LTS；GDB/MI 调试已落地（见 specs/plans）；Session 用 DPAPI。

## 本机构建（Windows）
- 必须用与 Qt 预编译库 ABI 匹配的 MSVC 2022（Qt kit 为 `E:/CPPLibs/Qt/6.8.2/msvc2022_64`）。Qt WebEngine 在 Windows 只发行 MSVC 预编译库，MinGW kit 无 WebEngine，因此不要再切回 MinGW 构建。
- 配置命令（先进入 VS2022 x64 开发环境；本机 build/ 缓存已把 CMAKE_MAKE_PROGRAM 显式指向 VS 自带 Ninja——PATH 里 D:\xlings 的 MinGW ninja 会挂起，重配缓存时务必带上该参数）：
  ```powershell
  cmd /c "call `"E:\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat`" && cmake -S . -B build -G Ninja -DCMAKE_MAKE_PROGRAM=`"E:/Microsoft Visual Studio/2022/Enterprise/Common7/IDE/CommonExtensions/Microsoft/CMake/Ninja/ninja.exe`" -DCMAKE_BUILD_TYPE=Debug -DCMAKE_PREFIX_PATH=`"E:/CPPLibs/Qt/6.8.2/msvc2022_64;E:/CPPLibs/spdlog/release`" -DALGOIDE_BUILD_TESTS=ON"
  cmd /c "call `"E:\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat`" && cmake --build build"
  ```
- 登录可行性探测（QNAM 密码登录通道评估，TDD 6.1 实测结论：不可行）：`build\algoide-probe.exe --probe-login [--login-user u --login-pass p]`，输出 `probe-out/login_probe.json`（登录页客户端渲染无静态 csrfmiddlewaretoken + 内嵌阿里云验证码）。
- 运行产物（algoide.exe / algoide_tests.exe）前需把 Qt 的 bin 加入 PATH，否则报 0xc0000135（DLL 缺失）：
  ```powershell
  cmd /c "call `"E:\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat`" && set `"PATH=E:/CPPLibs/Qt/6.8.2/msvc2022_64/bin;%PATH%`" && ctest --test-dir build --output-on-failure"
  ```
- 第三方依赖集中在 `third_party/README.md`（含上游 GitHub 链接与固定版本）。CMake 优先 `third_party/spdlog`、`third_party/googletest`，其次本机 `find_package`，再次 FetchContent。可用 `pwsh -File third_party/fetch-deps.ps1` 浅克隆。本机预编译 spdlog 是 MSVC 构建的，MSVC 下可直接使用；`WIN32 AND MINGW` 专属的选项清理与 `-USPDLOG_FWRITE_UNLOCKED` 仅对 MinGW 生效。
- 构建目录统一为 `build/`（MSVC 基线，原 build-msvc 重命名）；历史 MinGW 构建目录与 2026-08-15 发现的 `build-msvc` 残留均已删除。
- 打包（AC-01，`cmake/Packaging.cmake`）：`cmake --build build` 后 `cmake --build build --target package` 生成 ZIP 便携包；本机安装 Qt Installer Framework（`binarycreator`）时同时生成 IFW `.exe` 安装向导（组件 `com.algoide.app` + 可选 `com.algoide.toolchain`）。发版请 `-DALGOIDE_RELEASE=ON` 并固定 `-DALGOIDE_MINGW_ROOT=`。GitHub tag `v*` 走 `.github/workflows/release.yml` 上传 ZIP（CI 不出 IFW；安装包可本机打完后挂到同一 Release）。产品版本只在发版时改 `CMakeLists.txt` 的 `project(... VERSION ...)`。开发构建为 `x.y.z-dev`。

## 文档更新约定
- 改 PRD/TDD 后同步版本号并追加"修订记录"表行（两文档头部均有该表）；新增技术决策按 TDD 15.4 记入 ADR 或 TDD。
- 提交遵循 Conventional Commits（TDD 15.3）；M0 验收通过后按里程碑节点提交。
