# AlgoIDE 技术设计文档（TDD）

**文档版本：** V1.26（草案）
**关联文档：** 《AlgoIDE 产品需求文档（PRD）》V1.18（正式版）
**设计范围：** V0.1 MVP（Windows 原生算法练习 IDE）  
**文档状态：** 待评审（已回填评审讨论结论）

**修订记录：**

| 版本 | 日期 | 修订说明 |
|---|---|---|
| V1.26 | 2026-12-18 | RC-6 首帧原生渲染与 AC-08 收口：`ProblemsPanel`、`ProblemDetailPanel`、`OutputPanel`、`StatusBar` 改为原生 Widgets，首帧不再实例化 `QQuickWidget`；Test／Submit／Log／Debug／About／Settings 仍在首次显示时加载 QML，既有 Model／Service 契约不变。补齐原生题库筛选、键盘选题、详情示例链接、输出页与错误定位、空状态、长用户名省略及截图回归。Debug／Release 各 347 项／59 套件，均 341 通过、6 个既有工具链条件测试跳过（45.46／37.12 秒），安装版本、插件、PDF 排除和依赖断言通过。AC-08 原口径五轮为 753～945 ms、136.1～141.3 MB，均正常退出且未加载 WebEngine；记录一次未复现的关闭超时。 |
| V1.25 | 2026-12-18 | RC-5 登录浏览器与性能收口：`LoginBrowserFactory` Qt 插件首次登录时经 `QPluginLoader` 加载，主程序不再直接依赖 WebEngine；`ProblemCache::updateStatuses()` 仅写实际变化行，无新题且无状态变化时不重发整表，列表仅发 `StatusRole` 增量通知，状态 watcher 取结果后释放。Test／Submit／Log／Debug 隐藏面板首次 `showEvent()` 才创建 `QQuickWidget`，主程序与安装期部署均排除 PDF。GitHub CI 补齐固定依赖、安装断言和变更文件格式门禁，Release tag 工作流同步构建基线；本机等效命令及 YAML 已验证，未声称云端运行。Debug／Release 各 346 项／58 套件全部通过（62.01／52.25 秒），最终安装目录版本、插件、运行库、PDF 排除及 `dumpbin` 依赖断言通过。AC-08 五轮为 241.4～242.5MB、943～1026ms，启动达标、内存未达标，后续保留首帧 QML／图形渲染架构优化。 |
| V1.24 | 2026-12-18 | 交互与便携运行收口：QML 统一 90/160ms 低干扰动画、0.985 按压反馈及减少动画降级；修复原生菜单标题注册顺序。`ProcessEngine` 与 GDB 子进程按当前工具链前置 `bin`，不改变父进程或系统 PATH，解决无外部 MinGW 时用户程序／被调试程序 `0xc0000135`。Debug 与 Release 各 343 项／58 套件通过；WebEngine 视图与 Profile 虽惰性创建，静态链接 DLL 仍在启动加载，AC-08 内存目标未达成。最终 ZIP（294.29MiB）与 IFW（231.38MiB）均完成审计、隔离安装／解压和包内编译、运行、GDB、插件及 GUI 冒烟。 |
| V1.23 | 2026-12-17 | 题面示例与自定义输入闭环：输出区支持多示例切换、清空和实际运行模式提示；题面示例支持复制、按索引填入及添加为自定义用例；新增 `custom_input.txt` 按题原样保存草稿，切题／自动保存／关闭落盘。修复缓存同步详情被后执行加载态覆盖的问题，网络失败与会员阻断可退出加载态。新增工作区、输入区和题面动作测试，7 项聚焦测试通过，完整 CTest 1/1 通过（62.42 秒）；真实应用选题／滚动检查显示正常并以 0 退出。 |
| V1.22 | 2026-12-17 | 自定义输入示例快捷填入：`detailReady` 同步到 `OutputPanel::setProblemExample`，优先取第一组结构化示例并以 `sampleTestCase` 兜底；选题开始先撤下旧示例但保留用户输入。输入完全为空时可通过无修饰键 Tab 或「使用示例」按钮填入，非空（含空白字符）不覆盖；无示例时隐藏提示并禁用按钮。新增 Tab/按钮、多个示例、切题与无示例交互测试，聚焦测试及完整 CTest 通过。 |
| V1.21 | 2026-12-16 | 日志四级配色调整：INFO 由冰蓝改为绿色，复用 `theme::easy()`；WARNING 黄、ERROR/CRITICAL 红、DEBUG/TRACE 灰保持不变，无等级文本继续使用普通正文色。同步更新深浅主题颜色断言与 QML 注释。 |
| V1.20 | 2026-12-16 | 补全与日志体验完善：普通输入、Backspace/Delete 在按键结束后统一刷新一次，弹窗关闭后删除也能重估候选；编辑器析构屏蔽文档信号引发的保存/补全副作用。日志按等级整行着色，INFO 冰蓝、WARNING 黄、ERROR/CRITICAL 红、DEBUG/TRACE 灰，适配深浅主题。新增删除恢复补全与等级颜色回归测试，完整 CTest 通过。 |
| V1.19 | 2026-12-16 | 关闭崩溃修复：完整堆栈确认高亮器销毁解绑文档时触发 `textEdited`，自动保存回调访问已先析构的栈上 `QTimer`；自动保存与布局保存信号改以对应定时器作为接收者，定时器析构时由 Qt 自动断开。新增真实插件高亮器销毁回归测试，完整 CTest 通过；真实应用连续两轮启动/关闭均以 0 退出。V1.18 圆角加固保留，但不是本次关闭崩溃的根因。 |
| V1.18 | 2026-12-15 | 稳定性修复：Windows 故障偏移经 Qt PDB 定位到 `QBindingStorage::registerDependency`；QML 边框子对象显式采用 C++ 所有权，圆角路径、填充色和边框快照的 GUI/渲染线程访问增加互斥保护。独立排查出强制 `AA_ShareOpenGLContexts` 导致的启动期崩溃，移除后最小 WebEngine 程序可渲染本地 HTML 并正常退出。新增动态详情与完整主窗口选题/缩放回归测试，完整 CTest 通过；原始 QML 故障路径未完整复现，真实窗口关闭及长期稳定性仍需观察。 |
| V1.17 | 2026-12-15 | 修复 LeetCode `QuestionNode` 字段兼容：详情与 `questionTitle` 摘要改用 `isPaidOnly`，列表仍用 `paidOnly`；GraphQL 错误按 operation 记录脱敏摘要；增量摘要局部失败保留 REST 元数据，缺标题以 slug 兜底，已知会员新题跳过摘要/详情请求。QML 与原生控件共享 Figma 风格曲率渐入 squircle 路径，保留按钮、输入、菜单和补全交互；新增 `--contract` 免费题只读契约检查与界面回归测试。 |
| V1.16 | 2026-12-15 | RC-1～RC-3 落地：保留 Qt Widgets 主骨架与现有 QML 面板；会员标记贯通详情 DTO 与 `paid_only` 缓存迁移，服务、缓存及应用层保守阻断并统一官方跳转；题库搜索/标签筛选与详情标签完善；主窗口布局持久化、三面板显隐和共享控件交互完善；补全增加变量类型感知与 scoped access 空前缀触发，高亮增加 PascalCase 类型与 Raw String；真实账号、全新 Windows、Release 性能及人工视觉检查保留至 RC-4。 |
| V1.15 | 2026-08-19 | 打包与本地持久化收口：QML 打包继续沿 `windeployqt --qmldir qml` 路径；SQLite 默认库路径改为 `algoide.exe` 同目录 `algoide.db`，便于安装版/便携版统一迁移与排障。 |
| V1.14 | 2026-08-18 | QML P2a：底栏 Output/Log 只读换壳（`OutputPane.qml` / `LogView.qml` + `OutputTextModel` / `LogLineModel`）；自定义输入与 Test/Submit/Debug 仍为 QWidget。 |
| V1.13 | 2026-08-17 | QML P0：题目列表经 QQuickWidget 绑 ProblemFilterModel；`QmlTheme` / `ProblemListBridge`；ADR-11 与规格确认「换壳允许、核心不热卸载」。 |
| V1.12 | 2026-08-16 | 日志：文件 UTF-8；控制台 sink 与 AllocConsole 仅 Debug，并设 CP_UTF8 避免中文乱码。Debugger/QML：规格草案（GDB/MI V0.2、QML 绑现有 MVD），ADR-11 修订为允许 QML 壳、禁止核心热卸载。 |
| V1.11 | 2026-08-16 | 发布与外观：CPack 改为 Qt IFW（若有 binarycreator）+ ZIP；菜单补文件/工具/帮助与关于框；SettingsService 增加 IDE/编辑器字号与编辑器正文色。ADR-11：V0.x 不把核心业务拆成可卸载插件。 |
| V1.10 | 2026-08-16 | 本地编译 STL prelude：新增 `algoide_stl.h`（常用 STL + `using namespace std`），选题时随 `lc_support.h` 刷新到工作区；`CompilerService` 经 `g++ -include` 注入，不改写题面 `solution.cpp`（提交仍只交用户代码）。 |
| V0.1 | 2026-08-11 | 初稿：模块级设计 |
| V0.2 | 2026-08-11 | 回填评审结论：Run/Test 双模式协议（6.4.2 / 6.7 / 9.3）、类级设计（6.12）、LeetCode 接口基线契约与联调工作包（6.2.1 / 6.2.2）、登录回调安全基线（6.1 / 6.1.1） |
| V0.3 | 2026-08-11 | M0 落地：技术基线 Qt 改为 6.8 LTS（本机 6.8.2 mingw_64）；开发编译器改为与 Qt ABI 匹配的自带 MinGW 13.1 |
| V0.4 | 2026-08-12 | M1 设计补充：UI 列表类统一采用 Qt Model/View/Delegate（6.12.5）、新增 ProblemListModel/ProblemFilterModel/ProblemItemDelegate 与 M2 的 ErrorListModel/TestResultListModel、联调工具 leetcode_probe（6.2.2 落地） |
| V0.5 | 2026-08-12 | M1 基础设施落地：SqliteStore/ProblemCache（8.2）、SecureStorage/SessionManager/CallbackServer/SessionImport（6.1）、SessionDialog/ErrorBanner 与组合根接线；problem_cache 增补 translated_content / code_snippets_json 列以支持离线完整展示详情；common/json_util 未引入（JSON 容错解析收敛在 DTO 与缓存层，6.12.1 同步删除） |
| V0.6 | 2026-08-12 | M2 基础落地：ProcessEngine（Windows Job Object 整树终止，6.7）、TaskExecutor（仅头文件，6.12.1 文件清单保留 .h）、ToolchainManager（g++ 检测与 Ready/Missing/Broken，6.5）、WorkspaceManager（6.4.1 布局 + metadata.json + workspace 表，8.3）；metadata.json 增加 mode 字段（auto/manual，6.4.5 标记）；新增测试辅助子进程 algoide_proc_child |
| V0.7 | 2026-08-12 | TestDriver 链路落地：SignatureParser / TypeCodecSpec / TestDriverGenerator / lc_support.h（6.4.2 ~ 6.4.5）；生成驱动经 std::optional 解引用取参（`c->value(name)`），CaseReader 增加参数名列表构造参数以支持位置模式；lc_support parse/print 采用 if constexpr 单模板分发；新增端到端测试（真实 g++ 编译运行 Two Sum，含命名/位置两种用例） |
| V0.8 | 2026-08-12 | 登录功能完善：NetworkClient 新增 sessionExpiredDetected 信号（401/403 端到端触发 SessionManager::markSessionExpired，6.12.3 增行）；启动时异步校验恢复的会话（有效回填用户名 / 401 清除提示 / 网络不可达保留）；Session 增加 errorCode 字段以区分离线与失效；SessionDialog 校验中忙碌态；本地桥页面分步引导与安全说明 |
| V0.9 | 2026-08-12 | M2 UI 接线：MainWindow 按 7.1 布局（题目/编辑器/详情 + 底部输出/测试）、CodeEditorView（V0.1 以 QPlainTextEdit 兜底，QScintilla 列为 P1）、OutputPanel / TestPanel / StatusBar / ToolchainOverlay、ErrorListModel / TestResultListModel；Application 装配“编译 → 运行 → 比对”主链路与工具链遮罩；登录桥页面与登录对话框增加直达 LeetCode 官网入口 |
| V1.0 | 2026-08-12 | M1 接口联调回填：probe 用真实登录态验证 userStatus / questionData / problemsetQuestionList；列表 schema 差异（total / frontendQuestionId，难度大写）回填 6.2.1 并同步 DTO/夹具；difficulty 统一转小写；probe 失败时保存原始响应便于诊断；submit/check 未做真实提交，仍为基线待验证 |
| V0.8 | 2026-08-12 | 编译运行主链路落地：CompilerService（6.6，TaskExecutor 后台解析错误）、RunnerEngine（6.7，Run/Test/Manual 参数分发，增加 extraArgs 透传）、TestEngine（6.8，---CASE--- 切分与按行比对）；ProcessResult 增加 durationMs；6.12.1 文件清单补 core/test_engine.h/.cpp |
| V1.1 | 2026-08-12 | WebEngine 登录 PoC 落地（6.1.2，通道 C）：应用构建切 MSVC 2022（Qt 6.8.2 msvc2022_64，Windows 的 WebEngine 仅发行 MSVC 预编译库）；新增 LeetCodeCookie/LeetCodeClient/LeetCodeSessionManager/LoginWidget 与 algoide_leetcode 静态库；错误码扩展 0xE007~0xE00B；CI 同步 msvc arch + qtwebengine 模块 |
| V1.2 | 2026-08-12 | WebEngine 登录成为唯一主通道（6.1/6.1.1/6.1.2 重写）：移除本地桥页面 + 粘贴旧通道（CallbackServer/SessionImport/SessionDialog/旧 SessionManager 及单测）；Phase 8 持久化落地（LeetCodeSessionStore：DPAPI + session 表，启动 restore + 异步校验）；NetworkClient Cookie 注入改接 WebEngine 会话（按请求 URL 筛选）；401/403 → handleSessionExpired 全清；6.12 类/文件/信号表同步；界面美化（theme.qss/palette 补全、统一调色板、委托省略号、状态栏网络态、splitter 复位等） |
| V1.3 | 2026-08-13 | M3 落地：① submit/check 真实联调回填（submission_id 为 JSON 数字、memory 为字节数字且文案在 status_memory、exampleTestcaseList + content <pre> 解析期望输出、请求头需 x-csrftoken/Origin/Referer，6.2.1）；② SubmissionService 状态机（2s 快轮询 + 60s×5 兜底，6.9）+ submission 表读写；③ SubmitPanel/SubmitListModel（当前状态 + 历史 MVD）；④ 自定义用例管理（WorkspaceManager CRUD + tests 文件权威 + test_case 表索引/file_name 列迁移 + CaseListModel/CaseEditDialog/TestPanel 扩展）；⑤ NetworkClient 增补 Origin/Referer/x-csrftoken；⑥ leetcode_cookie/leetcode_session_store 移入 algoide_core（probe 复用应用 DPAPI 会话，--use-app-session/--code-file/--check）；⑦ Workspace metadata 增 questionId（提交用）；6.12.1 文件清单补 M3 |
| V1.4 | 2026-08-13 | M3 缺陷修复：① 选题链路正式生成 main.cpp（6.4.2 此前仅单测覆盖，workspace 缺驱动致编译失败）并分发 lc_support.h，旧 metadata 回填 questionId；② TestPanel「运行全部用例」按钮接线（此前仅工具栏有接线）；③ 用例一致性：meta.json enabled 为权威，.in/.in.disabled 矛盾自修复，停用示例用例重开不重建，source=custom 不被示例回填干预；④ v1 examples_json（无期望输出）视为过期触发一次重拉（AC-05）；⑤ OutputPanel 改造：内部「输出」（运行结果）+「编译」（g++ 原始 stdout/stderr + 可点击错误列表）双页，编译中/运行中进行中反馈（7.1）；⑥ Debug 构建挂接开发控制台（可见运行时日志）+ DEBUG 级日志与链路埋点 |
| V1.5 | 2026-08-13 | 实现 6.4.2 单用例模式：生成驱动 main.cpp 增加 `--case` 分支（lc_support.h 新增 `CaseReader::readFromStream`，stdin 管道读取一组输入，解析失败明确报错并退出码 2）；Run 输入框有内容 → 单用例、留空 → 批量（tests/*.in），输出页头部展示运行模式说明；驱动模板版本 v2 + metadata 记录 driverHash（模板升级按快照确定性重生成，用户手写不覆盖）；lc_support.h 改为按内容比对随包刷新（应用升级后避免工作区残留旧副本）；集成测试补 --case 真实编译运行与错误输入场景 |
| V1.6 | 2026-08-14 | M4 编辑器与插件系统落地：① 新增 6.13 编辑器插件系统（Qt Plugin：editor_plugin_api 接口 SDK + PluginManager + 内置插件 cpp_highlight/cpp_completion，动态库随包分发到 plugins/editor/，与第三方插件同通道加载）；② CodeEditorView 升级：行号区、当前行/错误行/括号匹配高亮、自动缩进（回车续缩进/右花括号回退/Tab 缩进块）、neovim 风格补全弹窗（自动触发≥2 字符 + Ctrl+Space 手动 + Up/Down/Enter/Tab/Esc 交互）、FindBar 查找替换（Ctrl+F/H）；③ UI 修复与对齐 PRD 20.2：快捷键改 F6 编译运行 / F7 本地测试（原 F5/F6）、新增 Ctrl+S 保存 / Ctrl+F 查找 / Ctrl+H 替换 / Ctrl+Tab 循环底部面板、编辑/运行菜单；Submit 面板提交按钮接线修复（此前点击无响应）；自动保存接线（60s 去抖，PRD 8.2）；状态栏新增光标行列与 C++17 标准；Log 标签页实现为滚动日志 tail 视图；TestPanel 选中联动按钮/双击编辑；ProblemsPanel 刷新按钮 + Esc 清空搜索；theme_palette 增加编辑器语义色并同步两套 QSS；6.12 类/文件/信号表同步 |
| V1.7 | 2026-08-14 | 题目列表全量与中文标题（PRD 8.1 V1.4）+ 补全增强：① 列表改为分页拉取全量免费题（fetchAllProblems：每波 4 页并发 + QtFuture::whenAll 续波直至 skip≥total，实测 cn 共 4406 题；首波失败收尾由缓存兜底；结果按题号升序）；② 列表契约回填 titleCn/nameTranslated/hasMore/paidOnly（6.2.1），problem_cache 增 title_cn 列（ALTER 迁移），列表展示/搜索/详情标题优先中文；③ 补全增强：代码片段（$0 光标占位）、常用库函数表、std/容器成员扩充、注释/字符串内抑制、子序列模糊匹配兜底、弹窗前缀加粗；CompletionCandidate 增 cursorOffset；6.13.4 同步 |
| V1.7 | 2026-08-14 | 登录内存优化（6.1 / 6.1.2）：WebEngine 改按需惰性创建——启动 restore 校验走 QNAM，恢复成功整个运行期零 WebEngine 占用；登录成功 / 登出 / 会话失效即整体销毁 WebEngine 渲染进程（releaseLoginPage 的 about:blank 方案升级为 teardownWebEngine 全量释放，会话 Cookie 已同步内存列表与 QNAM Jar，销毁不影响已登录会话）；Application 接线改为 connectRequested/retryRequested 时挂载视图容器，attachWebView 幂等；leetcode_probe 新增 `--probe-login` 登录可行性探测（GET 登录页 → 提取 csrfmiddlewaretoken → 验证码/风控特征检测，可选 POST 密码登录 + 独立 Cookie Jar 校验 userStatus），实测结论：登录页客户端渲染无静态 csrfmiddlewaretoken + 内嵌阿里云验证码（aliyun-captcha-el），纯 QNAM 密码登录不可行，维持 WebEngine 唯一主通道（ADR-02 不变） |
| V1.8 | 2026-08-15 | V0.1 审计修复与体验打磨（对应 PRD V1.5）：① 题目系统——列表右侧 ✅ 已做标记（6.2.1 status 字段 + problem_cache.status 列）、分页中途失败重试与不完整结果不覆盖缓存（6.2.1/6.3）、手动刷新强制重拉、question_id 列持久化、离线排序与在线一致、拉取进度提示、标签筛选 UI、详情示例输入/输出渲染、ProblemQuery 死字段清理、hasMore/paidOnly 解析；② 网络与提交——NetworkClient 指数退避重试（2s/4s/8s×3，仅传输类失败）与超时 abort、0xE00C ServerError 区分 HTTP 错误、401/403 统一 SessionExpired、判题轮询断网不误报超时（JudgeResult.networkError）、提交失败分级 + SubmitPanel 内联展示、历史提交详情（loadRecord）、切换题目取消在途轮询（cancel 代数）、Session 死字段清理、expires_at/username 落库、离线恢复回显用户名、登录恢复不弹横幅、WebEngine 导航域名白名单、错误码统一目录 errorText()；③ 核心引擎——Job Object 入 job 失败 taskkill 兜底、TaskExecutor 析构护栏、时间戳统一 UTC、日志目录迁 %APPDATA%/AlgoIDE/logs + 打开日志目录入口、workspace.last_open_at 更新、停用示例用例重开复用、删除示例用例 tombstone 不复活、编译错误列号解析、TypeCodec 注册表核对（LC 元数据类型已全覆盖）、测试结果携带耗时/退出码/超时/崩溃标志；④ 编辑器与 UI——主题切换全组件刷新（高亮器 reloadColors 改 slot）、选题前保存草稿、编辑器只读态、FindBar 全词 + 全匹配高亮 + 关闭焦点回编辑器、补全弹窗滚动/失焦行为、Ctrl+Enter 显式处理、自动保存判脏、编辑器未保存圆点、插件重复 ID/IID 校验、ToolchainOverlay 打开诊断日志、状态栏 Ready/UTF-8/工具链名、Manual Mode 横幅、仅编译动作（Ctrl+B）；⑤ 设置与发布——SettingsService 落地（6.11 状态标注）+ 设置页、CPack 打包（ZIP/NSIS 可选 + 内置 MinGW-w64 工具链，AC-01）、启动耗时/内存测量日志（AC-08 数据基线）、build-msvc 残留清理 | wss |
| V1.9 | 2026-08-16 | 题库快路径 + 登录展示名：有缓存时启动/登录/刷新立刻展示 SQLite 列表，后台 `GET /api/problems/all/` 刷 ✅，按 `titleSlug` 差分只 upsert 新题并按 slug 补中文标题/标签；全量 GraphQL 分页仅空库或新题过多（>300）时执行。`userStatus` 增 `realName`/`userSlug`，UI 展示 `realName` 优先（cn 站昵称，而非登录 ID）。 |

---

# 1. 目的与范围

本文档将 PRD 转化为可指导编码的技术方案，覆盖 V0.1 的模块划分、核心接口、数据结构、数据库、关键流程、线程模型与测试策略。

V0.1 范围：

- C++ / Qt 6 Widgets 的 Windows 原生桌面应用；
- LeetCode 中国版（leetcode.cn）优先，Cookie/Session 导入登录；
- 用户代码语言跟随 LeetCode（当前 C++17），本地编译、运行、测试、提交；
- 自动生成 `main.cpp` 测试驱动，跑题目示例算例与自定义用例；
- 测试驱动基于 LeetCode 题目元数据（metaData）自动生成，通过 TypeCodec 类型编解码抽象适配不同题型；
- 不包含完整 Debugger、多语言、AI、学习统计（仅预留扩展点）。

---

# 2. 术语

| 术语 | 说明 |
|---|---|
| Problem Workspace | 每道题在本地的工作目录，包含 solution.cpp、main.cpp、tests/、metadata.json、build/ |
| 测试驱动（main.cpp） | 自动生成的可执行入口，调用用户 `Solution` 类并跑用例 |
| ProblemSignature | 从 LeetCode 题目元数据解析出的方法签名：方法名、参数名、参数类型、返回类型 |
| TypeCodec | 负责 LeetCode 文本格式与 C++ 类型互转的编解码器（parse / print） |
| Manual Mode | 题目元数据缺失或类型不支持时的回退模式，允许用户手写 main.cpp |
| TaskExecutor | 负责在后台线程执行编译/运行等阻塞任务的调度器 |
| Health Check | 启动时对 Toolchain 的检测（g++/gdb 存在性与版本） |
| DPAPI | Windows Data Protection API，用于加密存储 Session |
| 批量模式 | 测试驱动默认运行模式：扫描 tests/*.in 逐组执行 |
| 单用例模式（--case） | 测试驱动参数模式：从 stdin 读取一组输入，按单个用例执行 |
| CallbackServer | 已移除（V1.2）：WebEngine 登录成为唯一主通道，旧"本地桥 + 粘贴"通道下线 |

---

# 3. 总体架构

## 3.1 分层架构

```text
┌──────────────────────────────────────────────────┐
│ UI Layer（Qt Widgets）                            │
│ MainWindow │ ProblemsPanel │ CodeEditorView       │
│ ProblemDetailPanel │ OutputPanel │ SettingsDialog  │
│ ErrorBanner │ LoginWidget │ ToolchainOverlay     │
├──────────────────────────────────────────────────┤
│ Core Layer（业务服务，不依赖 Qt Widgets）          │
│ ProblemService │ WorkspaceManager │ 编译/运行引擎  │
│ ToolchainManager │ CompilerService │ RunnerEngine   │
│ TestEngine │ SubmissionService │ ErrorRecovery     │
├──────────────────────────────────────────────────┤
│ Infrastructure Layer                              │
│ ProcessEngine │ SqliteStore │ SecureStorage        │
│ NetworkClient │ LogService │ JsonUtil              │
├──────────────────────────────────────────────────┤
│ External Systems                                  │
│ LeetCode（leetcode.cn） │ MinGW/GCC │ GDB（P1）    │
└──────────────────────────────────────────────────┘
```

## 3.2 依赖规则

- UI → Core → Infrastructure → External，禁止反向依赖；
- Core 只依赖 QtCore / QtNetwork，不依赖 Qt Widgets；
- Provider 接口定义在 Core，实现放在 `providers/`；
- 所有外部 IO（网络、编译、运行）异步执行，UI 线程不阻塞；
- 题目、编译器、调试器等外部能力一律通过接口抽象。

---

# 4. 技术基线

| 项目 | 选型 | 说明 |
|---|---|---|
| 开发语言 | C++20 | 应用自身使用；用户代码标准跟随 LeetCode（当前 C++17） |
| GUI | Qt 6.8 LTS（Widgets / Network / Sql / WebEngineWidgets） | 本机 6.8.2 msvc2022_64；CI 经 install-qt-action 锁定同版本并安装 qtwebengine 模块 |
| 构建 | CMake ≥ 3.20 + Ninja | |
| 编译器（开发） | MSVC 2022（v14.44，与 Qt msvc2022_64 ABI 匹配） | 用于构建 AlgoIDE 本身；Qt WebEngine 在 Windows 只发行 MSVC 预编译库，因此 WebEngine 目标必须使用 MSVC |
| 编译器（用户代码） | 内置 MinGW-w64 / GCC | 随安装包分发，优先复用本机已有 |
| 编辑器 | QPlainTextEdit + QSyntaxHighlighter + Qt Plugin（ADR-06 回退分支，6.13） | 编辑器能力插件化：高亮/补全由内置插件（动态库）提供；QScintilla 主选路径未引入，后续可在插件层替换实现 |
| 数据库 | SQLite 3（Qt SQL） | |
| 日志 | spdlog | 滚动文件日志 |
| 单元测试 | GoogleTest + Qt Test | |
| 打包 | Qt IFW（安装包，需 binarycreator）/ 便携版 Zip | 无 IFW 时仅 ZIP；不维护 NSIS 作为主通道 |
| CI | GitHub Actions（windows-latest） | MSVC 2022 + Qt 6.8.2；固定源码依赖、Release 构建／测试、安装冒烟、变更 C++ 文件格式检查；`v*` tag 打包并创建 Release |

CI 安装冒烟检查 `algoide.exe --version`、登录／编辑器插件、WebEngine 运行文件、PDF 排除及 `dumpbin /DEPENDENTS`：主程序不得直接依赖 WebEngine，登录插件必须依赖 `Qt6WebEngineWidgets.dll`／`Qt6WebEngineCore.dll`。格式门禁只比较本次 push／PR 的 `.h`／`.cpp`，不因仓库历史格式债务进行全量重排。CI 使用 `ALGOIDE_BUNDLE_TOOLCHAIN=OFF`；正式发布仍须按既定发版要求固定 `ALGOIDE_MINGW_ROOT`，不得把自动探测结果当成可复现工具链基线。

---

# 5. 工程结构

```text
AlgoIDE/
├── CMakeLists.txt
├── .clang-format
├── .clang-tidy
├── .editorconfig
├── cmake/                  # 工具链与依赖查找脚本
├── src/
│   ├── app/                # main.cpp、Application 装配
│   ├── ui/                 # Qt Widgets 界面
│   ├── core/               # 业务服务与接口
│   ├── infra/              # Process/SQLite/日志/安全存储
│   ├── providers/          # LeetCodeProvider 等外部实现
│   └── common/             # 数据结构、错误码、常量
├── tests/
│   ├── unit/               # 单元测试
│   └── integration/        # 集成测试（Fake Provider / 本地 HTTP Server）
├── resources/              # 图标、样式、模板
├── third_party/            # 第三方源码（如需要）
├── docs/
└── .github/workflows/      # CI
```

CMake 目标：

```text
algoide_core     # 静态库：Core + Infrastructure（可独立测试）
algoide_leetcode # 静态库：WebEngine 登录（Cookie / Client / SessionManager / SessionStore）
algoide_ui       # 静态库：UI
algoide          # 可执行程序
algoide_tests    # 单元/集成测试
```

---

# 6. 核心模块设计

## 6.1 登录（WebEngine 唯一主通道）

职责：

- 内嵌浏览器登录、Cookie 结构化维护、DPAPI 加密持久化、失效检测与清除；
- WebEngine 视图按需创建 / 用后销毁（登录内存优化）：启动 restore 校验走 QNAM，
  恢复成功则不创建 WebEngine 视图、Profile 或渲染进程；仅在实际打开登录页时惰性创建，
  登录成功 / 登出 / 会话失效即整体销毁视图与 Profile（详见 6.1.2）。
  登录浏览器已拆分为独立 Qt 插件，主程序不直接依赖 WebEngine；仅首次打开登录页时经
  `QPluginLoader` 加载相关 DLL 并创建视图、Profile 和渲染进程，首帧可通过进程模块列表验证未加载 WebEngine；
- 不保存明文密码，不做账号密码登录。

V0.1 登录方式（V1.2 决策，取代旧"本地桥页面 + 粘贴"双通道，见 PRD ADR-02 修订）：

- 唯一主通道：内嵌 `QWebEngineView` 打开 leetcode.cn 登录页，用户在应用内完成网页登录；
- 登录态判定：`Cookie 适用于站点 URL（域名/路径/安全/过期筛选） + userStatus.isSignedIn == true`
  二者同时成立才算登录成功；未携带 Cookie 的页面加载不触发误报；
- 会话持久化（Phase 8 已落地）：登录成功后将 WebEngine 会话 Cookie 序列化为 JSON，
  经 `SecureStorage`（DPAPI）加密写入 SQLite `session` 表；明文 Cookie 只存在于内存，
  禁止明文落盘（config.json / ini / 明文数据库一律不允许）；
- 启动时 `restore()` 恢复加密会话并异步 userStatus 校验（PRD AC-02 重启自动恢复）：
  有效 → 回填用户名；401/403/未认证 → 全清（内存 + WebEngine + QNAM Jar + 加密存储）并置会话失效；
  网络不可达 → 保留本地状态（不清存储、不提示）；
- 旧版（桥页面 + 粘贴）落库的明文 Cookie 串无法解析为当前格式，恢复时自动清除，
  用户重新登录一次即可（不做数据迁移）。

实测结论（2026-08-14，`leetcode_probe --probe-login` 真实抓取 leetcode.cn 登录页）：
登录页为客户端渲染，初始 HTML 无 `csrfmiddlewaretoken`（GET + 正则提取不可行），
且内嵌阿里云验证码（`aliyun-captcha-el`，滑块验证）。因此"GET 登录页 → 提取 token →
POST 用户名/密码"的纯 QNetworkAccessManager 密码登录通道不可行，维持 WebEngine
唯一主通道（ADR-02）不变。

关键接口：

```cpp
class LeetCodeSessionManager : public QObject
{
    Q_OBJECT
public:
    LeetCodeSessionManager(LeetCodeClient* client, SecureStorage* storage,
                           SqliteStore* store, QObject* parent = nullptr);
    void startLogin();          // 打开/复用 WebEngine 并加载 LeetCode 站点，进入 LoggingIn
    void logout();              // 全清 WebEngine Cookie + 内存 + QNAM Jar + 加密存储
    void refreshSession();      // 用当前 Cookie 重新执行认证请求
    void restore();             // 启动恢复：加载加密 Cookie 并异步校验
    void handleSessionExpired();// NetworkClient 401/403 探测入口：全清并广播 sessionExpired
    QList<LeetCodeCookie> cookies() const;

signals:
    void stateChanged(LoginState state);   // NotLoggedIn/LoggingIn/LoggedIn/SessionExpired/NetworkError
    void loginSucceeded();
    void loginFailed(QString reason);
    void sessionExpired();
    void networkError(QString reason);
    void userInfoChanged(const QString& username);
};
```

### 6.1.1 会话持久化与恢复基线

- 持久化链路：`QList<LeetCodeCookie>` → `serializeCookies()`（JSON，含 expires 时间）→
  `SecureStorage::encrypt()`（DPAPI，CurrentUser）→ SqliteStore `session` 表 upsert
  （provider_id = `leetcode-cn`，与旧版共用一行，格式不兼容时自动清除）；
- 落库时机：登录 / 刷新校验成功（凭据可能被服务端更新，成功即重写）；
- 恢复时机：应用启动（`Application::run` 装配完成后调用 `restore()`），去抖 800ms 后自动校验；
- 清除时机：`logout()`、401/403 失效（`handleSessionExpired`）、校验判废
  （SessionExpired / AuthenticationFailed / 恢复期任何非网络错误）；
- 持久化失败（序列化 / 加密 / 写库）不视为登录失败：本次会话仍有效，
  以 `loginFailed(COOKIE_ERROR)` 提示"重启后需重新登录"；
- 日志红线：Cookie 只输出 name/domain/path/属性，value 一律 `<REDACTED>`；
  Session Token / Authorization Header 不落日志；
- 安全红线：不读取 Chrome / Edge / Firefox Cookie 数据库，不保存密码，不建后端服务器；
  禁止按 Cookie 名称猜测登录态（登录判定只依赖筛选 + userStatus）。

### 6.1.2 WebEngine 登录链路（主通道实现细节）

链路：`LoginWidget → LeetCodeSessionManager::webContainer() → QPluginLoader 首次加载 LoginBrowserFactory 插件 →
插件内 QWebEngineView / QWebEngineCookieStore → LoginBrowserSink Cookie 事件 →
LeetCodeSessionManager 维护 QList<LeetCodeCookie> → LeetCodeClient::applyCookies() 注入独立 QNAM →
GraphQL userStatus 认证请求 → 状态机迁移 → persist() 落库 → teardownWebEngine() 销毁浏览器实例及渲染进程`

Windows 图形初始化（V1.18）：应用不再显式设置 `Qt::AA_ShareOpenGLContexts`。本机最小
`QApplication + QWebEngineView` 程序在强制共享 OpenGL 上下文时发生初始化崩溃，移除该设置后可
加载本地 HTML 并正常退出；这是独立于 QML 属性绑定故障的启动问题。登录仍使用 WebEngine，
QML 仍按既有渲染路径工作，不切换软件渲染或 `offscreen` 平台。

职责边界：

- `login_browser.h` 定义不依赖 WebEngine 的 `LoginBrowser`／`LoginBrowserFactory`／`LoginBrowserSink` 边界；主程序链接该接口，`login_browser_plugin.h/.cpp` 单独构建为 `plugins/login/algoide_login_browser.dll`，只有该插件链接 WebEngineWidgets；
- `QWebEngineView` 只展示 LeetCode 网页并让用户完成登录（程序不接触密码 / 验证码 / 第三方凭据）；
- `QWebEngineProfile` 与视图的生命周期归插件内 `WebEngineLoginBrowser`。启动 restore 校验走 QNAM，首次 `webContainer()` 才经 `QPluginLoader` 加载插件并创建浏览器；加载失败返回空容器并保留可诊断错误；
- 登录成功 / 登出 / 会话失效即销毁浏览器实例（视图 → 容器 → Profile），下次登录重建全新 Profile。`QPluginLoader` 在会话管理器存续期间保留，不承诺已加载插件库被操作系统卸载；使用 OffTheRecord Profile（`NoPersistentCookies`），Cookie 只存内存，
  且已由 CookieStore 事件经 `LoginBrowserSink` 同步到内存 `cookies_` 并注入 QNAM Jar——浏览器实例销毁不影响已登录会话；
  Application 在 connectRequested / retryRequested 接线中才挂载视图容器（attachWebView 幂等）；
- `QWebEngineCookieStore` 只负责产出 Cookie 事件，插件不读写会话存储、不参与登录状态机；
- `LeetCodeCookie` 是唯一跨层数据结构：`name/value/domain/path/secure/httpOnly/hostOnly/expires`，
  按 domain/path/secure/expires 筛选（RFC 6265 语义简化版）；`cookieHeader()` 按请求 URL
  筛选并拼接 "k=v; k2=v2" 供 NetworkClient 注入；
- `LeetCodeSessionStore` 负责加密持久化（序列化 / 加解密 / upsert / 清除），
  无 storage/store 时视为持久化未启用（测试或纯内存场景）；
- `LeetCodeClient` 持有独立 QNAM + Cookie Jar，只做 `userStatus` 认证请求；endpoint 与 GraphQL query 收敛在本类；
- `LeetCodeSessionManager` 维护 `QList<LeetCodeCookie>` 与状态机，对外只暴露登录态与信号；
- `LoginWidget` 只显示登录页、状态与错误，不直接操作 Cookie / 网络。

状态机：

```text
NotLoggedIn --startLogin()--> LoggingIn --Cookie+userStatus 成功--> LoggedIn（persist 落库 + 销毁 WebEngine 渲染进程）
LoggedIn --logout()--> NotLoggedIn（全清：WebEngine + 内存 + QNAM Jar + 加密存储）
LoggedIn --401/403/isSignedIn=false--> SessionExpired（全清 + sessionExpired 信号）
NotLoggedIn --restore()--> 校验中 --成功--> LoggedIn
                            --失效--> SessionExpired（全清）
                            --网络不可达--> 保留本地状态（不清存储、不提示）
任何状态 --网络不可达/超时--> NetworkError --Retry--> refreshSession() / startLogin()（凭据已清时）
```

错误分类（错误码见 16 附录）：`LOGIN_NOT_COMPLETED` / `AUTHENTICATION_FAILED` /
`SESSION_EXPIRED` / `NETWORK_ERROR` / `LEETCODE_UNAVAILABLE` / `INVALID_RESPONSE` / `COOKIE_ERROR`
（COOKIE_ERROR 由持久化失败真实发出，全部错误分类均有测试覆盖）。

Cookie 注入与失效联动：

- `NetworkClient::setCookieProvider` 以请求 URL 为参数，每次请求前从
  `LeetCodeSessionManager::cookies()` 筛选并拼接 Cookie 头（题目列表 / 详情 / 提交 / 判题自动携带同一会话）；
- 任一请求收到 401/403 → `NetworkClient::sessionExpiredDetected` →
  `LeetCodeSessionManager::handleSessionExpired()`（全清 + `sessionExpired` 信号）→
  MainWindow 状态栏复位 + ErrorBanner"登录已过期，请重新登录" + 自动打开 LoginWidget（会话失效态）；
- 启动恢复期间的失效只复位状态与横幅，不自动弹窗（不打扰用户）。

---

## 6.2 ProblemProvider 与 LeetCodeProvider

Provider 接口（Core 层定义；V1.8 修订：`fetchAllProblems` 返回 `ProblemListFetchResult{problems, complete}`，`setListProgressCallback` 供拉取进度；`ProblemQuery` 仅剩 offset/limit——关键词/难度/标签筛选在客户端 `ProblemFilterModel` 完成，服务端 filters 恒为空）：

```cpp
struct ProblemQuery
{
    int offset = 0;
    int limit = 100;
};

struct ProblemListFetchResult
{
    QVector<Problem> problems;
    bool complete = false;   // 全部拉满为 true；中途失败提前收尾为 false
};

class IProblemProvider
{
public:
    virtual ~IProblemProvider() = default;
    virtual QFuture<ProblemListPage> fetchProblems(const ProblemQuery& q) = 0;
    // 分页拉取全部题目（默认实现退化为单页）
    virtual QFuture<ProblemListFetchResult> fetchAllProblems();
    virtual void setListProgressCallback(std::function<void(int,int)> cb) {}
    virtual QFuture<ProblemDetail> fetchProblemDetail(const QString& titleSlug) = 0;
    virtual QFuture<SubmitResponse> submit(const Submission& s) = 0;
    virtual QFuture<JudgeResult> pollSubmission(const QString& submissionId) = 0;
};
```

LeetCodeProvider 实现说明：

- 默认 Base URL：`https://leetcode.cn`，可在设置中切换 `leetcode.com`；
- 题目列表使用 GraphQL `problemsetQuestionList`；题目详情使用 `questionData`；提交与轮询使用网页提交接口 `submit` / `check`（TDD 6.2.1 契约）；
- 所有请求携带 Session Cookie；列表/详情请求走 NetworkClient 指数退避重试（2s/4s/8s×3，仅传输类失败）；提交为写操作不自动重试；
- 接口细节收敛在 `LeetCodeProvider` 内部，变化时只改该模块；
- 搜索实现：V0.1 在已缓存列表上做题号/标题模糊过滤 + 远端分页拉取合并；标签/难度筛选同样在客户端（`ProblemFilterModel`）；
- 题目详情必须返回 LeetCode 的 `metaData` 元数据（方法名、参数名与类型、返回类型），它是本地测试驱动生成的关键输入，并写入 `problem_cache` 缓存。

### 6.2.1 LeetCode 接口契约（基线，需实测复核）

以下为社区长期稳定的接口基线，供实现启动；所有条目在联调后逐项回填"已验证 / 实测差异"并更新 DTO（流程见 6.2.2）。

| 功能 | 方法 / URL | 认证与请求头 | 请求体 / 参数 | 响应关键字段 |
|---|---|---|---|---|
| GraphQL 入口 | POST `/graphql/` | Cookie（LEETCODE_SESSION、csrftoken）、浏览器 UA | `{query, variables}` | 见各 operation |
| 题目列表 | 同上，operation `problemsetQuestionList` | 可匿名 | `variables: {categorySlug:"", skip, limit, filters}` | `data.problemsetQuestionList.{total, hasMore, questions[]}`，问题含 `frontendQuestionId / title / titleCn / titleSlug / difficulty / paidOnly / status / topicTags[{slug,name,nameTranslated}]`（V1.8：`status` 用于列表 ✅ 已做标记） |
| 标题摘要 | 同上，operation `questionTitle` | 可匿名 | `variables: {titleSlug}` | `data.question.{questionId, title, translatedTitle, titleSlug, difficulty, isPaidOnly, topicTags[{slug,name,nameTranslated}]}`；用于增量新题补中文标题/标签，已知会员题跳过该请求 |
| 题目详情 | 同上，operation `questionData` | 可匿名 | `variables: {titleSlug}` | `data.question.{content, translatedContent, metaData(JSON 字符串), sampleTestCase, exampleTestcaseList[], codeSnippets[], questionFrontendId, isPaidOnly}`；`isPaidOnly=true` 时不进入详情 UI 或缓存 |
| 提交 | POST `/problems/{slug}/submit/` | Cookie、`x-csrftoken`、Referer `/problems/{slug}/submissions/`、Origin、浏览器 UA | JSON `{lang, question_id, typed_code}` | `{submission_id}`（实测 leetcode.cn 为 JSON 数字，非字符串） |
| 轮询判题 | GET `/submissions/detail/{id}/check/` | Cookie | - | `{state, status_msg, status_code, total_correct, total_testcases, status_runtime, memory, status_memory, code_output, code_answer, runtime_error, compile_error}`（实测 leetcode.cn `memory` 为字节数字，人类可读文案在 `status_memory`） |
| 登录态校验 | 同上 GraphQL，operation `userStatus` | Cookie | - | `data.userStatus.{isSignedIn, username, realName, userSlug}`；UI 展示名 `realName` → `username` → `userSlug`（cn 站网页顶栏是昵称 `realName`） |
| 题目状态快照 | GET `/api/problems/all/` | 可匿名（status 为空）；登录后 status 为 ac/notac/null | - | `{num_total, stat_status_pairs[]}`，条目含 `stat.{frontend_question_id, question__title_slug, question__title, question__hide}`、`status`、`difficulty.level`、`paid_only`。V1.9 快路径：刷 ✅ + 按 slug 差分补新题；无 since-timestamp 增量接口 |

status_code 常见映射（实测复核）：10 = Accepted，11 = Wrong Answer，12 = Memory Limit Exceeded，15 = Runtime Error，20 = Compile Error，30 = Time Limit Exceeded。

注意：

- leetcode.cn 与 leetcode.com 的 Cookie 名称与个别端点历史上存在差异（社区实测报告），必须联调确认；
- Cloudflare 风控：请求需携带浏览器 UA；收到 403 时优先检查 `x-csrftoken` 与 Cookie 中 `csrftoken` 是否一致。

联调回填记录（2026-08-12，leetcode.cn 真实登录态）：

- `userStatus`：已验证，Cookie 有效时返回 `data.userStatus.{isSignedIn, username}`；V1.9 增询 `realName`/`userSlug`，UI 展示名优先 `realName`（cn 站昵称）；
- `questionData`：已验证，字段与基线一致（difficulty 为 `Easy`，DTO 统一转小写）；
- `problemsetQuestionList`：已回填差异——真实 schema 为 `total` / `frontendQuestionId`，难度返回大写（`EASY`），无 `totalNum` / `questionFrontendId`（基线命名来自 leetcode.com）；
- `submit` / `check`：2026-08-13 已真实联调（见下）。

联调回填记录（2026-08-13，leetcode.cn 真实登录态 + 真实提交，tools/leetcode_probe `--use-app-session`）：

- `questionData` 增补 `exampleTestcaseList`：已实测，字符串数组（Two Sum 3 组），与 `sampleTestCase`（首组）一致语义；**期望输出不在任何 GraphQL 字段中**，需从 `content` HTML 的 `<pre>` 块解析 `Output:` 行（probe 诊断确认规则；解析实现收敛在 `leetcode_dto.cpp`，fixture 化后单测覆盖）；
- `submit`：已验证。请求头需 Cookie + `x-csrftoken`（值取 Cookie 中 `csrftoken`，二者一致才过 Cloudflare）+ `Origin` + `Referer` + 浏览器 UA；body `{lang:"cpp", question_id, typed_code}`；响应 `{submission_id}` **实测为 JSON 数字**（如 `742108287`），非基线假设的字符串——DTO 两种形态兼容（`parseSubmitResponse`），fixture 同步为真实响应；
- `check`：已验证。判题秒级完成（实测提交后约 2s 内可查，`elapsed_time` 23ms 量级）；响应字段与基线一致（`state="SUCCESS"` 完成、`status_msg`、`status_code`、`total_correct/total_testcases`、`status_runtime`、`code_output/code_answer/compile_error/runtime_error` 在 AC 时为空串）；**差异**：`memory` 为字节数字（如 `15108000`），人类可读文案在 `status_memory`（"14.8 MB"）——DTO 取 `status_memory` 优先、数字 `memory` 换算 MB、字符串形态兼容；另有 `compare_result`（逐用例位图）、`finished`、`fast_submit`、`lang`、`pretty_lang`、`submission_id` 等字段；
- `status_code` 映射：10 = Accepted 实测一致；其余码值（11 WA / 12 MLE / 15 RE / 20 CE / 30 TLE）沿用基线，待出现对应判题结果时复核；
- 产品侧轮询策略按实测判题耗时回填为「2s 快轮询 + 60s×5 兜底」，见 6.9。

联调回填记录（2026-08-14，leetcode.cn 真实登录态，probe-out/problemset_list.json 原始响应）：

- `problemsetQuestionList` 增补字段：**`titleCn`**（中文标题，如 "两数之和"；leetcode.com 无此字段 → UI 回退英文）、**`nameTranslated`**（topicTags 中文标签名）、`hasMore`（分页标志）、`paidOnly`；`total` 在该次样本中实测为 4406。该次样本曾观察到 `paidOnly=false`，**不能据此推断题库当前没有会员内容**；当前实现遇到 `paidOnly=true` 时一律按 ADR-12 保守阻断，不以该历史观察放行；
- 分页策略落地：单页 `limit=100` 实测可用；`fetchAllProblems()` 每波并发 4 页（`QtFuture::whenAll`）逐波拉取直至 `skip >= total`（4406 题 ≈ 45 页 ≈ 12 波），结果按题号升序（数字题号优先，LCP 等非数字题号字典序殿后）；首波失败（total 未知）立即收尾由缓存兜底；`problem_cache` 增 `title_cn` 列（ALTER 迁移，旧行回退英文标题）；列表展示/搜索/详情标题均优先中文（PRD 8.1 V1.4）。

联调回填记录（2026-08-15，V1.8 审计修复）：

- `status`：列表问题含做题状态（`AC` / `NOT_STARTED` / `TRIED`），DTO 解析为 Problem.status，`problem_cache` 增 `status` 列（ALTER 迁移），列表右侧对 `AC` 显示 ✅、未做留空（PRD 8.1 V1.5）；离线时读缓存 status；
- 分页失败策略修订：中途波某页失败不再静默丢题——失败页重试一次，仍失败则提前收尾并标记结果不完整（`ProblemListFetchResult.complete=false`），ProblemService 只在完整成功时覆盖缓存，否则保留旧缓存并提示（修复审计 H2）；
- `questionId` 持久化：`problem_cache` 增 `question_id` 列，`putDetail` 写入真实 questionId（提交用），`detail()` 读取，旧行 NULL 回退 frontendId（修复审计 M1）。

联调回填记录（2026-12-15，leetcode.cn 免费题只读契约检查，`tools/leetcode_probe --use-app-session --site cn --contract`）：

- 旧版 `questionData` / `questionTitle` 请求 `paidOnly` 时，服务端返回 HTTP 400：`Cannot query field "paidOnly" on type "QuestionNode".`；这是增量补全连续请求失败的直接原因，不是会员内容放行或账号问题。`problemsetQuestionList` 的 `paidOnly` 仍有效，详情与摘要应使用 **`isPaidOnly`**，DTO 保留旧 fixture 的 `paidOnly` 兼容解析；
- 固定免费题 `two-sum` 的 `questionTitle` 与 `questionData` 均已成功返回，摘要 `isPaidOnly=false`，含中文标题及标签。本次检查未提交代码、未访问已知会员题详情。列表请求即使 `limit=1` 服务端仍返回 100 条，该现象仅作为服务端行为记录；
- GraphQL 错误日志包含 operation、slug/offset、HTTP 状态与最多三条脱敏 `errors.message`，不记录 Cookie、请求头或完整正文；HTTP 400 不做无意义重试，传输错误与 5xx 才标记可重试；
- 增量摘要局部失败保留 REST 元数据，避免把单题接口变化扩大成整页“网络请求失败”；全部摘要失败且可重试时合并发一次网络故障通知。旧客户端或局部响应缺标题时以 slug 兜底，避免 `problem_cache.title NOT NULL` 写入失败。已知会员新题继续跳过摘要和详情请求，ADR-12 边界不变。

### 6.2.2 接口 DTO 与联调工作包

- Provider 内部分层：`leetcode_api_spec.h`（端点 / operation 常量）→ `leetcode_dto.h/.cpp`（响应 DTO 与容错解析，字段可选，接口变化时只改此处）→ `leetcode_provider.h/.cpp`（业务流程）；
- 联调工作包（M1 第一张任务卡）：
  1. `tools/leetcode_probe`：独立命令行工具（或文档化 curl 脚本 + HAR 采集步骤），用真实登录态逐接口导出响应（M3 增补：`--use-app-session` 直接解密应用 DPAPI 会话、`--code-file` 指定提交代码、`--check <id>` 仅轮询已有提交；V1.7 增补：`--probe-login [--login-user u --login-pass p]` 登录可行性探测——GET 登录页提取 csrfmiddlewaretoken、检测验证码/风控特征，可选 POST 密码登录并以独立 Cookie Jar 校验 userStatus，输出 login_probe.json，用于评估 QNAM 密码登录备用通道）；
  2. 对照 6.2.1 契约表逐项回填"已验证 / 实测差异"；
  3. 回填的响应保存为测试 fixture，单元测试用 fixture 驱动，避免依赖真实网络；
  4. 真实 LeetCode 冒烟测试只进人工验收，不进 CI（与 12.2 一致）。

---

## 6.3 ProblemCache

- 表：`problem_cache`（见 8.2）；
- 首次在线拉取后写缓存，离线时读取缓存；
- 列表刷新策略（V1.9 快路径）：
  - 本地已有题目：立刻展示缓存；后台 `GET /api/problems/all/` 更新 `status`，按 `titleSlug` 集合差分 upsert 新题（REST 摘要入库后按 slug 拉 `questionTitle` 补中文标题/标签）；
  - 全量 GraphQL `problemsetQuestionList` 分页仅在缓存为空，或新题超过 300 道，或手动刷新且状态快照失败、缓存已过期时执行；
  - 登录成功 / 启动 restore 走同一条快路径，不再为刷 ✅ 全量翻页；
  - 状态差分（V1.25）：`updateStatuses()` 先读缓存中现有 `id/status`，SQL NULL 与空串等价，只写已存在且状态变化的题；无变化不启动事务，重复题号只写最终状态。无新题且更新数为 0 时 `ProblemService` 不重发整表，状态 watcher 取结果后立即置空并 `deleteLater()`；`ProblemListModel` 仅对状态变化行发 `dataChanged(..., {StatusRole})`，不做全量 reset。
- 示例用例随免费题详情写入 `examples_json`，供 `TestDriverGenerator` 使用。
- 会员内容边界（V1.16 / ADR-12）：
  - `problem_cache` 增加 `paid_only INTEGER NOT NULL DEFAULT 0`，旧数据库启动时经 `ALTER TABLE` 补列；列表摘要保留该标记，供 VIP 标识和服务阻断使用；
  - `ProblemCache::putDetail()` 拒绝 `paidOnly=true` 的详情；`detail()` 读取时也先检查 `paid_only`，即使旧版本曾写入题面也返回无效详情，不以旧缓存绕过边界；
  - `ProblemService::openProblem()` 按「内存会员集合 / SQLite 标记检查 → 内存详情 → 持久详情 → Provider 请求」执行，阻断必须先于所有详情命中和网络请求；远端返回会员详情时只更新标记、清除内存详情并发出 `paidContentBlocked(titleSlug)`，不写详情缓存；
  - 应用层统一打开官方题目页，不启用该题旧工作区；提交路径再次检查当前题目会员标记，避免旧工作区误提交。该策略对会员账号同样生效。

---

## 6.4 WorkspaceManager 与 TestDriverGenerator

### 6.4.1 Workspace 布局

```text
workspaces/<provider>/<title-slug>/
├── solution.cpp        # LeetCode 代码模板（用户代码）
├── main.cpp            # 自动生成的测试驱动
├── metadata.json       # 题目元数据、语言、生成时间
├── custom_input.txt    # 自定义输入草稿（UTF-8 原样保存，不属于 tests/ 用例）
├── tests/
│   ├── case_001.in     # 示例/自定义用例输入
│   ├── case_001.out    # 期望输出
│   └── case_001.meta.json  # 来源（sample/custom）、是否启用
└── build/
    └── main.exe
```

自定义输入草稿（V1.23）：`WorkspaceManager::loadCustomInput/saveCustomInput` 在工作区根目录读写 `custom_input.txt`，UTF-8 原样保留文本，不 trim、不补换行；无效工作区拒绝保存。该文件不参与 `tests/*.in` 批量扫描，也无需 SQLite 迁移。`OutputPanel::customInputDraft()` 提供原始文本，`customInput()` 继续保留运行参数的既有 trim 语义。`detailReady` 创建工作区前先保存旧题代码与输入，再载入新题草稿；输入编辑与代码编辑共用去抖自动保存计时器，窗口关闭经 `layoutSaveRequested` 同步保存。

### 6.4.2 TestDriverGenerator

选题后自动生成 `main.cpp`：

1. 从题目详情的 `metaData` 解析出 `ProblemSignature`（方法名、参数、返回类型）；
2. 按签名生成解析与调用代码：参数用 `TypeCodec` 解析，返回值用 `TypeCodec` 序列化；
3. 运行时扫描 `tests/*.in`，逐组解析 → 调用 `Solution` 对应方法 → 输出结果；
4. 每组输出前打印 `---CASE n---` 标记，便于 `TestEngine` 切分；
5. 生成结果写入 `metadata.json`（含签名快照），模板升级后可确定性重新生成。

生成样例（Two Sum）：

```cpp
#include "lc_support.h"
#include "solution.cpp"

int main()
{
    lc::CaseReader cases("tests", {"nums", "target"});
    int idx = 0;
    while (auto c = cases.next()) {
        auto nums   = lc::parse<std::vector<int>>(c->value("nums"));
        auto target = lc::parse<int>(c->value("target"));
        Solution s;
        auto result = s.twoSum(nums, target);
        std::cout << "---CASE " << idx++ << "---\n";
        lc::print(result);
        std::cout << "\n";
    }
    return 0;
}
```

用例文件格式（与 LeetCode 示例一致）：

```text
# tests/case_001.in
nums = [2,7,11,15]
target = 9

# tests/case_001.out
[0,1]
```

规则：按 `参数名 = 值` 解析；没有 `=` 的行按签名声明顺序取值。

运行模式（V0.1 决策，统一 Run 与 Test 行为）：

- 批量模式（默认，无参数）：扫描 `tests/*.in` 逐组执行；
- 单用例模式（`--case`）：从 stdin 读取一组输入，格式与 `tests/case_XXX.in` 一致（`参数名 = 值` 或按签名顺序），按单个用例执行；解析失败时输出明确错误并以非零码退出；
- 两种模式输出均带 `---CASE n---` 标记，TestEngine 切分逻辑复用；
- 参数分发由 RunnerEngine 决定（见 6.7）：Run 且输入框有内容 → 附加 `--case`；Run 输入框为空 → 无参数（批量）；Test → 无参数（批量）；
- Manual Mode 例外：用户手写 main.cpp 时不解释 `--case`，stdin 原样透传（用户 `cin` 可用）；
- stdin 管道始终接入子进程，由生成的驱动决定是否读取。

生成机制（不是整文件字符串模板，而是按签名"拼装代码片段"）：

- `TypeCodecSpec` 类型注册表每条目登记 parse / print 表达式片段（如 `integer[]` → `lc::parse<std::vector<int>>(...)`）；
- 生成器按 ProblemSignature 拼装：参数解析行 + `Solution` 实例化 + 方法调用 + `lc::print` 输出；
- `metadata.json` 记录签名快照 + 模板版本；内容一致时不重写文件；模板升级后按快照确定性重新生成；Manual Mode 标记后不覆盖用户手写内容。

### 6.4.3 题目签名（ProblemSignature）

不同题目的差异通过“题目元数据”驱动，而不是为每道题手写代码。LeetCode `questionData` 接口自带 `metaData`，例如 Two Sum：

```json
{
  "name": "twoSum",
  "params": [
    { "name": "nums", "type": "integer[]" },
    { "name": "target", "type": "integer" }
  ],
  "return": { "type": "integer[]" }
}
```

```cpp
struct LeetCodeTypeSpec
{
    QString name;
    QString type;          // integer / integer[] / string / listnode / treenode ...
};

struct ProblemSignature
{
    QString className;             // 通常为 Solution
    QString methodName;
    QVector<LeetCodeTypeSpec> params;
    QString returnType;
    bool isDesignClass = false;    // 多方法类（LRUCache 等），V0.1 不支持
};
```

### 6.4.4 TypeCodec 类型编解码

`lc_support.h` 是随安装包发布的通用头文件，编译时通过 `-I` 引入，包含：

- `lc::parse<T>(text)`：把 LeetCode 文本（如 `[2,7,11,15]`、`"abc"`、`true`）解析为 C++ 类型；
- `lc::print(value)`：把 C++ 结果序列化为 LeetCode 格式（如 `[0,1]`、`"abc"`、`true`）；
- `lc::CaseReader`：读取 `tests/*.in` 并按签名提供参数值。

类型注册表（V0.1）：

| LeetCode 类型 | C++ 类型 | 说明 |
|---|---|---|
| integer | int | |
| long | long long | |
| double | double | |
| boolean | bool | true / false |
| string | std::string | 自动去引号 |
| integer[] | std::vector<int> | |
| string[] | std::vector<std::string> | |
| integer[][] | std::vector<std::vector<int>> | |
| listnode | ListNode* | 序列化数组 → 构造链表 |
| treenode | TreeNode* | 层序数组（含 null）→ 构造树 |
| void | - | 不输出 |

扩展方式：新增类型 = 在 `lc_support.h` 增加一个 `parse` / `print` 实现 + 在类型注册表登记一行，不需要改动生成器主流程。

`lc_support.h` 内部 API 清单：

```cpp
namespace lc {
    // 解析：LeetCode 文本 → C++ 类型
    // 特化：int / long long / double / bool / std::string /
    //       std::vector<T> / std::vector<std::vector<T>> / ListNode* / TreeNode*
    template <typename T> T parse(std::string_view text);

    // 序列化：C++ 结果 → LeetCode 文本（数组、字符串加引号、bool 输出 true/false、
    // 指针输出链表数组 / 树层序含 null）
    void print(const T& value);

    // 用例读取：按行解析 "参数名 = 值"（无 = 时按签名声明顺序取值）
    struct Case {
        std::string value(const std::string& name) const;  // 不存在时抛异常，由驱动输出错误
        // ...
    };

    class CaseReader {
    public:
        explicit CaseReader(const std::string& dir,
                            std::vector<std::string> paramNames = {});  // 扫描 dir/*.in；paramNames 支持位置模式
        std::optional<Case> next();                        // 单组用例；EOF 返回 nullopt
    };

    // 内部工具（不对外暴露）：数组切分、去引号、null 处理、值缓存
}
```

内存所有权约定：ListNode / TreeNode 在解析时分配，main 结束统一释放（本地一次性运行，无跨用例复用）；`lc::print` 对指针按 LeetCode 格式输出。

### 6.4.5 回退：Manual Mode

当出现以下情况时进入 Manual Mode：

- `metaData` 缺失或解析失败；
- 签名中的类型不在 TypeCodec 注册表内；
- 题目为多方法设计类（LRUCache 等，V0.1 暂不支持）。

行为：

- 生成可编辑的占位 `main.cpp`，包含 `#include "solution.cpp"` 与 TODO 注释；
- `metadata.json` 标记 `mode: "manual"`，后续重新选题不会覆盖用户手写内容；
- UI 顶部横幅提示“该题型暂不支持自动生成测试驱动，可手动编辑 main.cpp”。

### 6.4.6 设计题（多方法类，P1）

如 LRUCache、Trie 等需要实现多个方法的题目，LeetCode `metaData` 提供 `classname` / `constructor` / `methods` 结构。V0.1 不实现，生成器预留 `ProblemSignature::isDesignClass` 分支；P1 再实现操作序列（ops + args）驱动。

---

## 6.5 ToolchainManager

职责：

- 启动 Health Check：检测 `g++`（以及 P1 的 `gdb`），检查 PATH 或内置 `toolchains/mingw/bin`；
- 记录状态：Ready / Missing / Broken；
- 提供“一键修复”：调用安装包修复程序或重建 `toolchains/`；
- 修复失败时支持导出诊断日志、手动选择编译器路径。

检测结果样例：

```text
ToolchainStatus { found: true, version: "12.2.0", path: "<install>/toolchains/mingw/bin" }
```

---

## 6.6 CompilerService

- 通过 `TaskExecutor` 在后台执行：

```text
g++ -std=c++17 -O2 -pipe -Wall -include algoide_stl.h solution.cpp main.cpp -o main.exe
```

- `algoide_stl.h`（`src/resources/`）：常用 STL 头 + `using namespace std`，选题时与 `lc_support.h` 一并按内容比对刷新到工作区；编译时用 `-include` 注入每个 TU 顶部。目的是对齐 OJ「题面可不写 `#include`」的体验，**不改写** `solution.cpp`；提交接口仍只上传用户代码。工作区缺失时回退随包源路径（开发构建 / 单测）。
- 捕获 stdout / stderr / exit code / duration，生成 `BuildResult`；
- 从 stderr 解析错误条目：

```cpp
struct CompileErrorItem
{
    QString file;
    int line = -1;
    int column = -1;
    QString message;
    QString raw;
};
```

- 错误列表点击 → `CodeEditorView::locateError(item)` 跳转并锁定行；
- V0.1 不做增量编译，每次全量编译。

---

## 6.7 ProcessEngine 与 RunnerEngine

ProcessEngine（基础设施）：

- 封装 QProcess：start / stop / kill、stdin/stdout/stderr、退出码、环境变量、工作目录；
- 超时 kill：Windows 下使用 Job Object（推荐）或 `taskkill /T /F` 终止整个进程树，避免子进程逃逸。
- 子进程 DLL 搜索路径（V1.24）：`Application` 在首次检测、重试和手选工具链的统一入口调用 `ProcessEngine::setRuntimePath(info.binDir)`。每次 `run()` 从系统环境创建独立的 `QProcessEnvironment`，仅在当前工具链非空时把其 `bin` 前置到该子进程 `PATH`；父进程与系统 PATH 均不修改。这样动态链接的用户程序在干净机器上也能找到 `libstdc++` 等运行库。
- `GdbMiSession` 独立设置同样的子进程 PATH，并保留已检测完整 Python 运行库时的 `PYTHONHOME`，否则 GDB 自身虽能启动，被调试程序仍可能以 `0xc0000135` 退出。回归测试覆盖父环境不变、真实动态 C++ 程序运行及包内 GDB 的断点、Python 与 STL pretty printer；外部测试脚本直接运行样例时也必须模拟该契约，不能把绕过 IDE 的失败记作应用失败。

RunnerEngine（Core）：

- Run 模式：编译成功后启动 `main.exe`；输入框有内容时附加 `--case` 参数并把输入送入 stdin（单用例模式）；输入框为空时不加参数（批量模式，等价于跑全部用例）；展示 stdout/stderr/退出码/耗时；
- Test 模式：无参数启动 `main.exe`（批量模式），`TestEngine` 解析 `---CASE n---` 标记切分结果并与期望输出比对；
- Manual Mode（用户手写 main.cpp）例外：不附加 `--case`，stdin 原样透传，由用户代码决定是否读取；
- stdin 管道始终接入（QProcess 打开 stdin 通道），由驱动或用户代码决定是否读取；
- 默认整体超时 15 秒（设置可调），超时后 `RunResult.timedOut = true`。

```cpp
struct RunRequest
{
    QString programPath;
    QString workingDirectory;
    QStringList programArgs;   // 驱动模式开关（如 --case），由 RunnerEngine 按模式分发
    QByteArray stdinData;
    int timeoutMs = 15000;
};
```

---

## 6.8 TestEngine

输入：`RunResult` + 期望输出列表。

- 按行比较，忽略每行首尾空白；
- 全部用例结果完整展示（示例用例数量有限，全部失败也展示）；
- 输出 `vector<TestResult>`，UI 显示 Pass/Fail、期望输出、实际输出、耗时、退出码；
- 比对规则后续在设置中提供选项（精确比较等）。

---

## 6.9 SubmissionService

状态机：

```text
Idle
  │ Submit（默认先本地测试，可跳过）
  ▼
Submitting
  │ 提交成功，进入轮询
  ▼
Waiting（提交后约 2s 首轮快轮询，未出结果则每 60s 轮询，最多 5 轮慢轮询）
  ├─ 判题完成 → Success / Failed（WA / TLE / MLE / RE / CE）
  └─ 首轮 + 5 轮慢轮询无结果 → Timeout（停止轮询）
        │
        ▼
     本地保留提交记录，用户可手动 Resubmit → Submitting
```

要点：

- 提交内容只包含 `solution.cpp`，不包含 `main.cpp`；
- 轮询由 QTimer 驱动，间隔可注入（Config：fastPollDelayMs / pollIntervalMs / maxPollRetries）；快轮询为 M3 联调回填（判题实测约 2s 内完成，见 6.2.1 回填记录），60s×5 兜底沿用 PRD 8.6 基线；
- 提交成功即落库 `submission`（status=Pending），判题完成 / 超时 UPDATE（status / detail / judged_at）；提交失败不落库（TDD 6.10 提交失败策略：保留编辑器内容，可再次提交）；
- 结果写入 `submission` 表，历史可在提交面板查看；
- 判题超时按 25.5 的“判题超时”策略提示，本地保留记录可重提。

---

## 6.10 ErrorRecovery

实现 PRD 25.5 的错误分级与恢复策略：

| 错误类型 | 处理组件 | 自动恢复 | 手动恢复 |
|---|---|---|---|
| 网络失败 | NetworkRetry | 指数退避 3 次（2s/4s/8s），成功后静默恢复队列 | 横幅“立即重试”；系统网络设置 |
| Session 失效 | LoginWidget | 不自动重试；可静默刷新一次 | “登录已过期”横幅 + 自动打开 LoginWidget 重新登录（内嵌浏览器） |
| Toolchain 损坏 | ToolchainOverlay | 启动自检；运行中异常暂停子进程 | 一键修复 / 导出日志 / 手动选择路径 |
| 提交失败 | SubmitPanel | 不自动重试 | 显示错误并定位代码，保留结果，允许再次提交 |
| 磁盘空间不足 | DiskNotify | 暂停写盘任务 | 清理缓存/日志或修改目录 |
| 判题超时 | SubmitPanel | 已停止轮询，不自动重试 | 本地保留记录，手动重新提交 |

错误码：统一目录 `err::errorText()`（`common/error_codes.h`，全量映射 0xE001~0xE00C，UI 提示优先取自该目录），详见 16 附录；场景 → 错误码的映射见上表组件列，非 1:1。

---

## 6.11 SettingsService

存储于 SQLite `settings` 表（KV，`SettingsService` 类型化读写，V1.8 落地），V0.1 默认值：

| 配置项 | 默认值 | 状态 |
|---|---|---|
| autoSaveIntervalSec | 60 | 已落地（设置页可调 30~600s） |
| runTimeoutMs | 15000 | 已落地（设置页可调） |
| compileTimeoutMs | 30000 | 已落地（设置页可调） |
| judgeFastPollMs / judgePollIntervalSec / judgeMaxRetries | 2000 / 60 / 5 | 已落地（设置页可调，对应 PRD 8.6 轮询策略） |
| listFreshnessHours | 24 | 已落地（题目列表缓存新鲜度，V1.8） |
| themeMode | dark | 已落地（视图菜单切换持久化，V1.8） |
| ideFontPointSize | 10 | 已落地（界面字体 pt，8~16） |
| editorFontPointSize | 12 | 已落地（编辑器等宽 pt，10~24） |
| editorFgColor | （空=跟随主题） | 已落地（编辑器正文 #RRGGBB；语法高亮仍走主题 token） |
| `ui.layout_state` | （空=默认布局） | 已落地（`uiLayoutState()` / `setUiLayoutState()`；窗口几何、Splitter 与三面板可见性，版本化 JSON 后 Base64 编码；损坏或不兼容状态拒绝恢复） |
| submitAutoTest | true | 提交面板勾选项（暂未持久化，P1） |
| workspaceDir | `Documents/AlgoIDE/workspaces`（可改） | P1 |
| compilerStd | `c++17` | 固定（ADR-04 跟随判题环境），P1 再议 |
| compilerFlags | `-O2 -pipe -Wall` | 固定，P1 再议 |
| siteBaseUrl | `https://leetcode.cn` | 固定（Site::Cn），国际版切换 P1 |
| logLevel | info | 固定，P1 |
| proxyMode | auto（P1 提供切换） | P1 |

主窗口 `layoutChanged` 由移动、缩放、Splitter 拖动与面板显隐触发；Application 使用 400 ms 单次 QTimer 去抖写入布局。`closeEvent` 发出 `layoutSaveRequested`，停止计时器并同步保存；启动时在 `window.show()` 前恢复，恢复期间不触发保存。`activateBottomTab()` 先恢复底栏可见性，再切标签及处理焦点。

---

## 6.12 类级设计与文件归属（M1/M2）

第 6 章以上为模块级设计；本节补充 M1/M2 的类级设计——文件归属、类清单、信号/槽连接与依赖注入约定，作为开工前的实现基准。

### 6.12.1 文件清单

### M1：题目系统与登录

```text
src/common/
  problem.h            # Problem / ProblemDetail / ProblemQuery / ProblemListPage
  submission.h         # Submission / SubmissionResult / JudgeStatus
  session.h            # Session
  error_codes.h        # 0xE001 ~ 0xE006
src/infra/
  sqlite_store.h/.cpp        # 建表 / 迁移 / 访问封装
  secure_storage.h/.cpp      # DPAPI（CryptProtectData，CurrentUser）
  network_client.h/.cpp      # QNAM 封装：Cookie 注入（按请求 URL 取）、超时、错误分类
src/core/
  problem_service.h/.cpp     # 编排 Provider + Cache
  problem_cache.h/.cpp       # problem_cache 表读写、24h 刷新策略
src/providers/leetcode/
  leetcode_provider.h/.cpp   # IProblemProvider 实现
  leetcode_dto.h/.cpp        # 响应 DTO + 容错解析（联调回填点，见 6.2.2）
  leetcode_api_spec.h        # 端点 / operation 常量表
  leetcode_cookie.h/.cpp     # 结构化 Cookie：筛选 + 日志脱敏 + 序列化 + cookieHeader
  leetcode_client.h/.cpp     # QNAM 认证客户端（userStatus，错误分类）
  leetcode_session_types.h   # LoginState / AuthResult
  leetcode_session_manager.h/.cpp  # Cookie/状态机/持久化；QPluginLoader 按需加载登录浏览器
  leetcode_session_store.h/.cpp    # 会话加密持久化（JSON → DPAPI → session 表）
  login_browser.h                 # LoginBrowser/Factory/Sink 接口（不依赖 WebEngine）
  login_browser_plugin.h/.cpp      # plugins/login 动态库：WebEngine 视图、Profile、CookieStore
src/ui/
  main_window.h/.cpp  problems_panel.h/.cpp  problem_detail_panel.h/.cpp
  error_banner.h/.cpp  login_widget.h/.cpp
  problem_list_model.h/.cpp      # QAbstractListModel：题目列表数据源（MVD，见 6.12.5）
  problem_filter_model.h/.cpp    # QSortFilterProxyModel：搜索/难度/标签过滤
  problem_item_delegate.h/.cpp   # QStyledItemDelegate：题号/难度色块/标题绘制（省略号 + tooltip）
src/app/
  application.h/.cpp         # 组合根：装配服务与全部信号连接
```

### M2：编辑器与本地编译运行

```text
src/core/
  workspace_manager.h/.cpp     # 工作区创建 / 打开 / metadata.json 读写
  toolchain_manager.h/.cpp     # Health Check、Ready/Missing/Broken 状态机
  compile_error.h              # CompileErrorItem
  compiler_service.h/.cpp      # 后台编译 + 错误解析
  runner_engine.h/.cpp         # Run / Test 执行编排（模式分发、超时）
  test_engine.h/.cpp           # ---CASE--- 切分与用例比对（6.8）
  test_driver/
    signature_parser.h/.cpp    # metaData JSON → ProblemSignature
    type_codec_spec.h          # LeetCode 类型 ↔ C++ 类型注册表（含 parse/print 代码片段）
    test_driver_generator.h/.cpp  # 生成 main.cpp / Manual Mode 占位
src/infra/
  process_engine.h/.cpp        # QProcess + Job Object 超时杀进程树
  task_executor.h/.cpp         # QThreadPool 封装
src/resources/
  lc_support.h                 # 随安装包分发的运行时头（parse / print / CaseReader）
  algoide_stl.h                # 本地编译 STL prelude（-include，含 using namespace std）
src/ui/
  code_editor_view.h/.cpp  output_panel.h/.cpp  toolchain_overlay.h/.cpp  status_bar.h/.cpp
  error_list_model.h/.cpp      # QAbstractListModel：编译错误列表（MVD）
  test_result_list_model.h/.cpp  # QAbstractListModel：测试结果列表（MVD）
```

### M3：本地测试完善与提交判题

```text
src/common/
  test_case.h                   # TestCase（file/input/expectedOutput/enabled/source）
src/core/
  submission_service.h/.cpp     # SubmissionService 状态机 + submission 表读写（6.9）
src/ui/
  submit_panel.h/.cpp           # Submit 面板：提交/本地测试开关/状态详情/历史（6.9）
  submit_list_model.h/.cpp      # QAbstractListModel：提交历史列表（MVD）
  case_list_model.h/.cpp        # QAbstractListModel：用例列表（MVD）
  case_edit_dialog.h/.cpp       # 用例编辑对话框（输入 + 期望输出）
src/infra/
  network_client.h/.cpp         # 增补 Origin/Referer/x-csrftoken 注入（6.2.1 回填）
tools/leetcode_probe/
  main.cpp                      # 增补 --use-app-session / --code-file / --check（6.2.2 第 4 步）
```

### M4：编辑器插件系统与 UI 打磨

```text
src/plugins/
  editor_plugin_api.h           # 插件 SDK：IEditorPlugin / ISyntaxHighlightProvider /
                                # ICompletionProvider + IID + CompletionCandidate/Request（6.13.2）
  plugin_manager.h/.cpp         # QPluginLoader 扫描/加载/能力查询/错误收集（6.13.3）
  builtin/
    cpp_tokens.h                # C++ 词法表（关键字/类型/常量/std 成员/容器成员/LC 成员）
    cpp_highlighter.h/.cpp      # QSyntaxHighlighter 子类：C++ 高亮（6.13.4）
    cpp_completion_engine.h/.cpp  # 补全引擎纯函数：上下文解析/候选聚合/排序去重（6.13.4）
    cpp_highlight_plugin.h/.cpp   # 插件壳（QObject + Q_PLUGIN_METADATA）
    cpp_completion_plugin.h/.cpp
    cpp_highlight.json / cpp_completion.json  # 插件元数据
src/ui/
  code_editor_view.h/.cpp       # M4 升级：行号区/装饰/缩进/补全弹窗/查找替换（6.13.5）
  line_number_area.h/.cpp       # 行号区
  completion_popup.h/.cpp       # 补全弹窗（模型 + 委托 + 无焦点弹窗）
  find_bar.h/.cpp               # 查找/替换条
  log_panel.h/.cpp              # Log 标签页：日志文件 tail 视图
  main_window.h/.cpp            # M4：快捷键对齐 PRD 20.2、编辑/运行菜单、FindBar 装配、
                                # LogPanel、状态栏光标行列、主题联动编辑器刷新
  status_bar.h/.cpp             # 光标行列 + C++ 标准
  problems_panel.h/.cpp         # 刷新按钮 + Esc 清空搜索
  test_panel.h/.cpp             # 选中联动按钮 + 双击编辑
```

## 6.12.2 类清单

| 类 | 文件 | 层 | 职责 | 关键接口 / 信号 | 依赖注入 | 生命周期 |
|---|---|---|---|---|---|---|
| SqliteStore | infra/sqlite_store | 基础设施 | 建表、迁移、访问封装 | open()/query()/upsert() | 无 | Application 持有 |
| SecureStorage | infra/secure_storage | 基础设施 | DPAPI 加解密 | encrypt()/decrypt() | 无 | Application 持有 |
| NetworkClient | infra/network_client | 基础设施 | HTTP 封装、Cookie 注入、错误分类 | get()/post()；setCookieProvider(按 URL 取) | LeetCodeSessionManager（提供 Cookie） | Application 持有 |
| ProblemService | core/problem_service | 核心服务 | 编排 Provider + Cache | openProblem()/refreshList()；信号 detailReady/workspaceReady/networkFailed | IProblemProvider、ProblemCache | Application 持有 |
| ProblemCache | core/problem_cache | 核心服务 | 缓存读写与刷新策略 | get()/put() | SqliteStore | Application 持有 |
| LeetCodeProvider | providers/leetcode | Provider | IProblemProvider 实现 | fetchProblems/fetchProblemDetail/submit/pollSubmission | NetworkClient、ApiSpec、Dto | Application 持有（工厂创建） |
| LeetCodeDto | providers/leetcode | Provider | 响应解析（容错） | parseXxxJson() | 无（静态） | 无状态 |
| LeetCodeApiSpec | providers/leetcode | Provider | 端点 / operation 常量 | 静态常量 | 无 | 无状态 |
| WorkspaceManager | core/workspace_manager | 核心服务 | 工作区创建/打开/元数据/按题输入草稿 | createWorkspace()/openWorkspace()/loadCustomInput()/saveCustomInput() | SqliteStore、SettingsService | Application 持有 |
| ToolchainManager | core/toolchain_manager | 核心服务 | Health Check、状态机 | detect()；信号 statusChanged | ProcessEngine | Application 持有 |
| CompilerService | core/compiler_service | 核心服务 | 后台编译、错误解析 | build()；信号 compileFinished | TaskExecutor、ProcessEngine、ToolchainManager | Application 持有 |
| RunnerEngine | core/runner_engine | 核心服务 | Run/Test 执行编排 | run()/test()；信号 runFinished | ProcessEngine、TaskExecutor | Application 持有 |
| TestEngine | core/test_engine | 核心服务 | ---CASE--- 切分与用例比对 | runAll()；信号 finished | RunnerEngine | Application 持有 |
| SignatureParser | core/test_driver | 核心服务 | metaData → ProblemSignature | parse(json) → ProblemSignature | JsonUtil | 无状态 |
| TypeCodecSpec | core/test_driver | 核心服务 | 类型注册表（含代码片段） | lookup(type) | 无（静态表） | 无状态 |
| TestDriverGenerator | core/test_driver | 核心服务 | 生成 main.cpp / 占位 | generate(signature) → 文本 | SignatureParser、TypeCodecSpec | 无状态 |
| ProcessEngine | infra/process_engine | 基础设施 | 进程启停、超时杀进程树 | start()/stop()/kill() | 无 | Application 持有 |
| TaskExecutor | infra/task_executor | 基础设施 | 后台任务调度 | run(fn) → QFuture | 无 | Application 持有 |
| Application | app/application | 组合根 | 装配对象图与信号连接 | run() | 全部服务 | main 持有 |
| MainWindow | ui/main_window | UI | 主窗口布局、动作与面板协调 | layoutState()/restoreLayoutState()/setPanelVisible()；信号 layoutChanged/layoutSaveRequested | 无核心服务，经 Application 接线 | main 持有 |
| ProblemListModel | ui/problem_list_model | UI | 题目列表数据源（Model） | setProblems()/reset(); 角色 ProblemId/Difficulty/Title/Tags/PaidOnly | ProblemService（数据） | ProblemsPanel 持有 |
| ProblemFilterModel | ui/problem_filter_model | UI | 题号/中英文标题/slug 搜索与难度/标签过滤（Proxy） | setKeyword()/setDifficulty()/setTags()；`TagKeysRole` 匹配标签多语言键 | ProblemListModel | ProblemsPanel 持有 |
| ProblemListBridge | ui/problem_list_bridge | 旧 QML 兼容桥接 | 旧题库 QML 桥接类型；RC-6 首帧不实例化 | select()/clearFilters()/setAvailableTags()；Q_PROPERTY 与编辑信号 | ProblemFilterModel（旧路径） | 兼容保留，不由 ProblemsPanel 创建 |
| QmlTheme | ui/qml_theme | UI/QML 桥接 | 向按需 QML 面板暴露主题色及修订号 | refresh()/changed；含 `solid` / `solidInk` | theme 调色板 | Application 持有 |
| ProblemItemDelegate | ui/problem_item_delegate | UI | 原生题号/状态/难度/标题绘制（Delegate） | paint()/sizeHint() | 无 | ProblemsPanel 持有 |
| ProblemDetailModel | ui/problem_detail_model | UI | 题面 HTML、示例及安全链接数据 | setDetail()/clear()/exampleAt() | ProblemDetail | ProblemDetailPanel 持有 |
| ErrorListModel | ui/error_list_model | UI | 原生编译错误列表 | setErrors() | CompilerService | OutputPanel 持有 |
| OutputTextModel | ui/output_text_model | 旧 QML 兼容模型 | 旧 QML 输出文本模型；RC-6 原生输出页不实例化 | setText()/appendText() | 旧 OutputPanel 路径 | 兼容保留 |
| LogLineModel | ui/log_line_model | UI | 日志行列表（P2a）；等级整行着色：INFO 绿、WARNING 黄、ERROR/CRITICAL 红、DEBUG/TRACE 灰，主题切换经 `refreshTheme()` 刷新 | appendLines()/clear()/colorForLine() | LogPanel | LogPanel 持有 |
| TestResultListModel | ui/test_result_list_model | UI | 测试结果列表（M2） | setResults() | TestEngine | TestPanel 持有 |
| SubmissionService | core/submission_service | 核心服务 | 提交状态机 + 判题轮询 + submission 表读写（6.9） | submit()/resubmit()/loadHistory()；信号 stateChanged/resultReady/errorOccurred | IProblemProvider、SqliteStore | Application 持有 |
| SubmitPanel | ui/submit_panel | UI | 提交面板：按钮/本地测试开关/状态详情/历史列表（6.9） | setState()/showResult()/setHistory()；信号 submitRequested(bool) | SubmissionService（经 Application 接线） | MainWindow 持有 |
| SubmissionListModel | ui/submit_list_model | UI | 提交历史列表数据源（MVD） | setRecords() | 无 | SubmitPanel 持有 |
| CaseListModel | ui/case_list_model | UI | 用例列表数据源（MVD） | setCases() | 无 | TestPanel 持有 |
| CaseEditDialog | ui/case_edit_dialog | UI | 用例编辑对话框（输入/期望输出） | setCase()/resultCase() | 无 | TestPanel 临时创建 |
| LeetCodeCookie | providers/leetcode/leetcode_cookie | Provider | 结构化 Cookie：筛选/脱敏/序列化/请求头 | cookiesForUrl()/redactedDescription()/serializeCookies()/cookieHeader() | 无（静态） | 无状态 |
| LeetCodeClient | providers/leetcode/leetcode_client | Provider | QNAM 认证客户端（userStatus） | validateSession()；信号 validationFinished | QNAM、ApiSpec | Application 持有 |
| LeetCodeSessionManager | providers/leetcode/leetcode_session_manager | Provider | Cookie／状态机／持久化入口，按需加载登录浏览器 | webContainer()/startLogin()/logout()/refreshSession()/restore()/handleSessionExpired()；信号 stateChanged/loginSucceeded/loginFailed/sessionExpired/networkError/userInfoChanged | LeetCodeClient、LeetCodeSessionStore、LoginBrowserFactory | Application 持有 |
| LoginBrowserPlugin | providers/leetcode/login_browser_plugin | 登录插件 | 隔离 WebEngine 视图、Profile、CookieStore；经 Sink 回传 Cookie | LoginBrowserFactory::create()；LoginBrowser::load()/clearCookies()/container() | WebEngineWidgets、LoginBrowserSink | LeetCodeSessionManager 经 QPluginLoader 持有 |
| LeetCodeSessionStore | providers/leetcode/leetcode_session_store | Provider | 会话加密持久化 | save()/load()/clear() | SecureStorage、SqliteStore | LeetCodeSessionManager 持有 |
| PluginManager | plugins/plugin_manager | UI 插件层 | 编辑器插件扫描/加载/能力查询 | addSearchPath()/loadAll()/highlightProviders()/completionProviders()/loadErrors() | 无（QPluginLoader） | Application 持有（生命周期长于编辑器） |
| CppHighlighter | plugins/builtin/cpp_highlighter | 插件核心 | C++ 语法高亮（QSyntaxHighlighter 子类） | reloadColors()/highlightBlock() | 无（theme 调色板） | 编辑器持有（插件创建） |
| CppCompletionEngine | plugins/builtin/cpp_completion_engine | 插件核心 | 补全上下文解析/候选聚合/排序去重（纯函数） | analyzeContext()/complete()/filterAndSort() | 无（静态） | 无状态 |
| CppHighlightPlugin / CppCompletionPlugin | plugins/builtin/*_plugin | 插件壳 | QObject + IEditorPlugin + 能力接口 + Q_PLUGIN_METADATA | pluginId()/capabilities()/createHighlighter()/complete() | 无 | PluginManager 持有 |
| CompletionPopup | ui/completion_popup | UI | neovim 风格补全弹窗（无焦点 Popup + MVD） | setCandidates()/selectNext()/currentText()/candidateAccepted | 无 | 编辑器持有 |
| FindBar | ui/find_bar | UI | 查找/替换输入条 | open(replaceMode)/setMatchStatus()；findRequested/replaceAllRequested 等信号 | 无 | MainWindow 持有 |
| LineNumberArea | ui/line_number_area | UI | 行号区绘制（当前行强调） | paintEvent() | 编辑器 | 编辑器持有 |
| LogPanel | ui/log_panel | UI | 日志 tail（C++ 读文件 + QML 展示，P2a） | appendSystemInfo() | LogService（路径） | MainWindow 持有 |
| LoginWidget | ui/login_widget | UI | 登录五态控件（未登录/登录中/已登录/会话失效/网络错误） | setLoginState()/setUsername()/showError()；信号 connectRequested/logoutRequested/retryRequested | LeetCodeSessionManager（经 Application 接线） | MainWindow 持有 |

UI 类（MainWindow / ProblemsPanel / ProblemDetailPanel / CodeEditorView / OutputPanel / TestPanel / LoginWidget / ToolchainOverlay / ErrorBanner / StatusBar）：生命周期归 MainWindow，依赖按 6.12.3 连接，不直接构造核心服务。

首帧原生渲染（V1.26）：`ProblemsPanel` 以原生搜索／筛选控件、`QListView` 和 Delegate 展示题库，`ProblemDetailPanel` 使用原生富文本视图渲染题面及示例链接，`OutputPanel` 使用原生输入区、Tab 和错误列表，`StatusBar` 使用原生标签并对长用户名省略。首帧不创建这些区域的 `QQuickWidget`；旧 QML 资源仅作兼容保留，不能据此描述为运行时仍加载首帧 QML。

隐藏底栏按需渲染（V1.25）：`TestPanel`、`SubmitPanel`、`LogPanel`、`DebugPanel` 的模型、桥接对象与业务信号仍在启动时建立，避免延迟业务初始化；对应 `QQuickWidget`、QML 场景与图形渲染资源只在面板首次 `showEvent()` 时创建。首次显示前的数据继续保存在 C++ 模型中，创建视图后再绑定，不以跳过业务状态更新换取内存下降。

## 6.12.3 信号 / 槽连接表

| 信号 | 连接位置 | 接收槽 / 接收方 |
|---|---|---|
| ProblemsPanel::problemSelected(titleSlug) | Application | ProblemService::openProblem |
| ProblemService::listReady(ProblemListPage) | ProblemsPanel 内部 | ProblemListModel::setProblems |
| ProblemListModel::dataChanged / layoutChanged | QSortFilterProxyModel 自动 | ProblemFilterModel → 原生 QListView／ProblemItemDelegate |
| ProblemsPanel::filterChanged(关键词/难度/标签) | ProblemsPanel 内部 | ProblemFilterModel::setKeyword/setDifficulty/setTags |
| ProblemService::detailReady(ProblemDetail) | Application | ProblemDetailPanel::showDetail |
| ProblemService::detailReady(ProblemDetail) | Application | OutputPanel::setProblemExample（V1.23 当前题完整示例列表） |
| ProblemsPanel::problemSelected(titleSlug) | Application | OutputPanel::beginProblemLoading（撤下旧示例、显示加载态、保留当前输入） |
| ProblemDetailPanel::exampleFillRequested(index) | Application | OutputPanel::fillExampleInput（按原始示例索引填入，非空保护） |
| ProblemDetailPanel::exampleCaseRequested(ProblemExample) | Application | WorkspaceManager::nextCaseFile/saveCase → reloadCases → 测试页（source=custom、enabled=true） |
| OutputPanel::customInputEdited | Application | 与编辑器共用去抖定时器 → WorkspaceManager::saveCustomInput |
| ProblemService::workspaceReady(Workspace) | Application | CodeEditorView::loadWorkspace、TestPanel::reloadCases |
| CodeEditorView::textEdited | Application | WorkspaceManager::scheduleAutosave |
| CodeEditorView::errorClicked(CompileErrorItem) | CodeEditorView 内部 | locateError |
| MainWindow::runRequested(输入内容) | MainWindow | RunnerEngine::run |
| RunnerEngine::runFinished(RunResult) | Application | OutputPanel::showRunResult |
| TestPanel::testRequested | Application | TestEngine::runAll |
| TestEngine::finished(QVector\<TestResult\>) | Application | TestPanel::showResults |
| TestPanel::caseSaveRequested / caseDeleteRequested / caseToggleRequested | Application | WorkspaceManager::saveCase/deleteCase/setCaseEnabled → reloadCases（M3） |
| MainWindow::submitRequested(先本地测试) | Application | 本地测试（可跳过）→ SubmissionService::submit（M3，6.9） |
| SubmissionService::stateChanged(State) | Application | SubmitPanel::setState（M3） |
| SubmissionService::resultReady(SubmissionRecord) | Application | SubmitPanel::showResult + setHistory + 提示（M3） |
| SubmissionService::errorOccurred(错误码, 文案) | Application | ErrorBanner 提示（M3） |
| NetworkClient::sessionExpiredDetected | Application | LeetCodeSessionManager::handleSessionExpired（401/403 → 全清凭据 + 提示重新登录） |
| ToolchainManager::statusChanged(ToolchainStatus) | Application | StatusBar、ToolchainOverlay |
| ProblemService::networkFailed(错误码) | Application | ErrorRecovery::onNetworkFailed → ErrorBanner |
| MainWindow::loginRequested | Application | LeetCodeSessionManager::startLogin（失效/网络错误态时）+ LoginWidget::open |
| LoginWidget::connectRequested | Application | LeetCodeSessionManager::startLogin |
| LoginWidget::logoutRequested | Application | LeetCodeSessionManager::logout + MainWindow::setSessionStatus |
| LoginWidget::retryRequested | Application | 凭据为空 → startLogin()；否则 refreshSession() |
| LeetCodeClient::validationFinished(AuthResult) | LeetCodeSessionManager 内部 | onValidationFinished（状态迁移 + persist 落库 + 信号分发） |
| LeetCodeSessionManager::stateChanged(LoginState) | Application | LoginWidget::setLoginState |
| LeetCodeSessionManager::userInfoChanged(用户名) | Application | LoginWidget::setUsername + MainWindow::setSessionStatus + 网络态复位 |
| LeetCodeSessionManager::loginSucceeded | Application | ProblemService::refreshList（登录后刷新题目列表） |
| LeetCodeSessionManager::loginFailed / networkError(原因) | Application | LoginWidget::showError；networkError 另更新 StatusBar 网络态 |
| LeetCodeSessionManager::sessionExpired | Application | MainWindow::setSessionStatus + ErrorBanner + LoginWidget 打开（启动恢复期除外） |
| SubmitPanel::submitRequested(先本地测试) | Application | 与 MainWindow::submitRequested 同一提交流程（M4 接线修复：面板内按钮此前无响应） |
| ProblemsPanel::refreshRequested | Application | ProblemService::refreshList（M4：手动刷新题库） |
| CodeEditorView::textEdited | Application | 自动保存去抖计时器 60s → CodeEditorView::save（PRD 8.2，M4 接线） |
| CodeEditorView::filePathChanged(路径) | MainWindow 内部 | 编辑器标题显示文件名（EDITOR — solution.cpp） |
| CodeEditorView::cursorPositionChanged | MainWindow 内部 | StatusBar::setCursorPosition（光标行列，PRD 20.1） |
| FindBar::findRequested / replaceCurrentRequested / replaceAllRequested / closeRequested | CodeEditorView 内部 | findNext/findPrev/replaceCurrent/replaceAll/clearFindHighlight |
| CompletionPopup::candidateAccepted | CodeEditorView 内部 | acceptCompletion（替换前缀插入候选文本） |
| 视图菜单 深色/浅色主题 | MainWindow 内部 | theme::applyApplicationTheme + CodeEditorView::refreshTheme（高亮/行号/补全配色联动） |
| MainWindow::layoutChanged | Application | 400 ms 单次 QTimer 去抖 → SettingsService::setUiLayoutState |
| MainWindow::layoutSaveRequested（closeEvent） | Application | 停止布局去抖并同步保存布局；另同步保存编辑器与当前题输入草稿（V1.23） |
| ProblemsPanel 原生搜索框 / 难度与标签下拉框 | ProblemsPanel 内部 | ProblemFilterModel 搜索/难度/标签筛选；清空按钮统一复位 |

## 6.12.4 依赖注入约定

- 全部采用构造注入，禁止服务定位器；对象图由组合根 Application 按序装配：SqliteStore → SecureStorage → NetworkClient → LeetCodeClient + LeetCodeSessionManager（含 SecureStorage/SqliteStore 持久化）→ LeetCodeProvider（工厂，按站点选择）→ ProblemService → ToolchainManager → CompilerService → RunnerEngine → MainWindow；
- 服务所有权归 Application（QObject parent），UI 所有权归 MainWindow；跨层调用只经构造注入的接口；
- 编译 / 运行 / 网络等异步结果一律经 Qt 信号回 UI 线程（QueuedConnection），Core 不依赖 Qt Widgets；
- `lc_support.h` 与 TestDriverGenerator 的契约（运行模式、marker、用例格式、内存所有权）见 6.4.2 / 6.4.4。

## 6.12.5 UI 列表统一采用 Model/View/Delegate（MVD）

背景：PRD 34 章要求体现 Qt Model/View 能力；列表类 UI（题目列表、编译错误、测试结果）数据形态各异，用 MVD 可统一"数据源 + 过滤 + 绘制"三层职责，便于单测与复用。

规则（M1/M2 所有列表一律遵循，禁止直接向 QListWidget/QTableWidget 塞数据）：

- **Model 层**：`QAbstractListModel`（/`QAbstractTableModel`）子类，只持有数据与 Qt::UserRole 角色定义，不依赖具体 View；数据由服务层经 setter 一次性/增量注入；
- **Proxy 层**：过滤需求用 `QSortFilterProxyModel` 子类（搜索、难度、标签过滤）在 Model 与 View 之间串联，UI 输入只改 Proxy 的过滤状态，不碰 Model；
- **Delegate 层**：自绘需求用 `QStyledItemDelegate` 子类，View 仅做选择/滚动/信号转发，样式收敛在 Delegate；
- **角色命名**：每个 Model 用 `enum Roles { ... }` 声明从 `Qt::UserRole + 1` 起的角色，见 ProblemListModel；展示文本统一由 Delegate 从角色取值渲染，Model 不拼接展示字符串；
- **连接**：服务异步结果 → Model setter → Proxy 自动反映到 View，全程无需 View 感知数据变化细节（见 6.12.3）；
- **测试**：Model 逻辑（set/filter/角色取值）用 QAbstractItemModel 自带的 rowCount/data/index 断言单测，不依赖 QListView 实例。

问题列表数据流（M1）：

```text
ProblemService::listReady(ProblemListPage)
        │ setProblems()（合并缓存 + 远端增量）
        ▼
ProblemListModel（QAbstractListModel，行 = 题目，角色：FrontendId/Difficulty/Title/Tags/TitleSlug）
        │ dataChanged
        ▼
ProblemFilterModel（QSortFilterProxyModel：keyword 匹配题号/标题，difficulty/tags 过滤）
        │ layoutChanged / rowsInserted
        ▼
QListView + ProblemItemDelegate（题号左对齐、难度色块、标题、标签）
        │ clicked → ProblemsPanel::problemSelected(titleSlug)
        ▼
ProblemService::openProblem（新建/复用 Workspace，见 6.5）
```

## 6.13 编辑器插件系统（Qt Plugin，M4）

### 6.13.1 背景与决策（ADR-07）

PRD 22 章编辑器组件决策（ADR-06）的主选为 QScintilla、回退为 QPlainTextEdit + QSyntaxHighlighter。本机 Qt 发行未附带 QScintilla（第三方库，需另行下载编译），且产品诉求是"参考 neovim 的方式，编辑器能力以插件形态交付、默认内置"——因此 M4 在 ADR-06 的**回退分支**上落地：QPlainTextEdit 核心 + 自实行号区/高亮规则，并把"高亮 / 补全"等能力抽象为 Qt 插件接口，走 Qt 官方插件体系（Q_PLUGIN_METADATA / QPluginLoader / Q_DECLARE_INTERFACE）。

设计目标：

- **能力插件化**：编辑器核心（CodeEditorView）只做文本编辑与交互骨架；语法高亮、自动补全由实现插件接口的动态库提供；
- **内置与第三方同通道**：内置插件（cpp_highlight / cpp_completion）编译为动态库随应用分发到 `<exe>/plugins/editor/`，与用户自研插件经同一 PluginManager 加载，无两套机制；
- **可退化**：插件缺失/加载失败时编辑器退化为纯文本编辑，编译/运行/提交主链路不受影响（启动日志 + Log 面板可见原因）。

### 6.13.2 接口契约（src/plugins/editor_plugin_api.h）

```cpp
namespace alg::editor {

// 插件对象 IID（Q_PLUGIN_METADATA 与 Q_DECLARE_INTERFACE 共用）
constexpr const char* kEditorPluginIid = "org.algoide.EditorPlugin/1.0";

enum class Capability : quint32 { None = 0x0, SyntaxHighlight = 0x1, Completion = 0x2 };
Q_DECLARE_FLAGS(Capabilities, Capability)

struct CompletionCandidate { QString text; QString display; QString kind; QString detail; };
struct CompletionRequest   { QString fullText; int cursorPos; int lineNumber; };

// 基础接口：所有编辑器插件必须实现（插件类 = QObject + IEditorPlugin + 能力接口）
class IEditorPlugin {
  virtual QString pluginId() const = 0;           // 全局唯一，如 "builtin.cpp_highlight"
  virtual QString pluginName() const = 0;
  virtual QString pluginVersion() const = 0;
  virtual QString pluginDescription() const = 0;
  virtual Capabilities capabilities() const = 0;
  virtual int priority() const;                   // 同能力多插件排序（大者优先）
  virtual bool initialize();                      // 失败 → 卸载
  virtual void shutdown();
};

class ISyntaxHighlightProvider {
  virtual QSyntaxHighlighter* createHighlighter(QTextDocument*) = 0;  // 生命周期归编辑器
};

class ICompletionProvider {
  virtual QVector<CompletionCandidate> complete(const CompletionRequest&) = 0;  // 无状态
};
}
```

约定：

- 接口头仅依赖 QtCore/QtGui，无 Widgets 依赖（SDK 为 INTERFACE 库 `algoide_editor_plugin_api`）；
- 插件壳类：`class CppHighlightPlugin : public QObject, public IEditorPlugin, public ISyntaxHighlightProvider`，`Q_PLUGIN_METADATA(IID "org.algoide.EditorPlugin/1.0" FILE "cpp_highlight.json")` + `Q_INTERFACES(...)`；
- 插件核心逻辑（CppHighlighter / CppCompletionEngine / cpp_tokens 词法表）收敛在静态库 `algoide_editor_features`，**不含 QObject 插件壳**，可被单元测试直接链接断言；插件 DLL 与测试均链接该库；
- 新增能力 = 新增接口 + Capability 登记 + PluginManager 查询方法，编辑器侧零改动（按接口聚合）。

### 6.13.3 PluginManager（src/plugins/plugin_manager.cpp）

- 搜索路径：默认 `<应用目录>/plugins/editor`；`addSearchPath()` 追加（测试目录 / 用户插件目录）；
- `loadAll()`：QDirIterator 扫 `*.dll` → QPluginLoader::instance → qobject_cast\<IEditorPlugin\*> → initialize；失败收集 `loadErrors()`（路径 + 原因），供 Log 面板/日志展示；幂等（重载前先卸载）；
- 查询：`highlightProviders()` / `completionProviders()` 按 capability 过滤、priority 降序；
- 生命周期：Application 装配（构造注入，禁止服务定位器）；**声明顺序保证插件 DLL 生命周期长于编辑器窗口**（编辑器析构才销毁插件创建的高亮器，先卸载 DLL 会触发跨边界析构崩溃）。

### 6.13.4 内置插件

| 插件 | pluginId | 能力 | 核心逻辑 | 说明 |
|---|---|---|---|---|
| C++ 语法高亮（插件 1.1.0） | builtin.cpp_highlight | SyntaxHighlight | CppHighlighter（QSyntaxHighlighter 子类） | 关键字/内置类型/PascalCase 自定义类型/函数/字符串/字符/数字/常量/注释（含跨行）/预处理器；Raw String 默认定界符 `R"(...)"` 支持跨行，自定义 delimiter 支持单行；block state 1 为块注释、2 为默认 Raw String；颜色取自 theme 调色板，主题切换经 reloadColors + rehighlight 刷新 |
| C++ 自动补全（插件 1.2.0） | builtin.cpp_completion | Completion | CppCompletionEngine（纯函数） | `Context` 含 `objectName` / `pointerAccess`，识别带空白的 `.` / `->`；从 `vector<int> nums`、`std::string s`、`ListNode* root` 等轻量声明推断类型，匹配常见 STL、string、ListNode/TreeNode/Node 成员，未知类型以通用成员候选兜底，避免明显错误类型噪声；保留代码片段（`$0` 光标占位）、关键字/类型/常量、常用库函数、`std::` 成员与文档标识符聚合；精确前缀 > kind 权重 > 长度 > 字典序；注释/字符串内不提示，前缀 ≥3 字符时支持子序列模糊匹配 |

### 6.13.5 编辑器接入（CodeEditorView，M4）

编辑器核心能力（不依赖插件，始终可用）：

- 行号区（LineNumberArea：当前行强调色 + 加粗；viewport 左边距自适应位数）；
- 当前行高亮 / 编译错误定位行 2.5s 临时高亮 / 括号匹配（配对高亮、未配对红色波浪线）——统一 ExtraSelection 合并渲染；
- 自动缩进：回车续缩进（上一行以 `{` 结尾 +1 级）、输入 `}` 且行内仅空白时回退一级、Tab 插入 4 空格、Tab/Shift+Tab 整块缩进/反缩进（选区模式）；
- 查找/替换（FindBar 嵌入编辑器面板底部）：Ctrl+F 查找、Ctrl+H 替换、Enter/Shift+Enter 上下一个、环绕查找、匹配计数 "n / m"、全部替换；
- 自动保存（PRD 8.2）：textEdited 去抖 60s → save()（Application 接线）。

插件能力接入：

- `setPluginManager(PluginManager*)`：装配后调用一次 → 缓存 completionProviders + 重建高亮器；
- 补全交互（neovim 风格，键盘焦点始终在编辑器）：普通标识符输入 ≥2 个字符自动弹出；成员访问与限定名作用域（如 `nums.`、`root->`、`std::`）允许空前缀自动弹出；Ctrl+Space 手动（空前缀列全表）；Up/Down/Ctrl+N/Ctrl+P 导航、Enter/Tab 接受、Esc 关闭；普通输入、Backspace/Delete（含删除选区/单词）在按键结束后统一刷新一次，弹窗已关闭也重估候选；输入法、鼠标粘贴等非键盘修改在弹窗可见时实时过滤；候选去重排序复用 CppCompletionEngine::filterAndSort；弹窗为 Qt::Popup + NoFocus + 自定义 delegate（kind 徽标 + detail 灰字）；
- 析构保护（V1.20）：高亮器销毁前屏蔽文档编辑副作用并关闭补全弹窗，解绑 `QTextDocument` 时不再触发自动保存、脏标记或候选刷新；
- 主题切换：MainWindow 触发 `editor.refreshTheme()` → 高亮器 reloadColors + rehighlight + 行号区/补全弹窗重绘。

### 6.13.6 构建与部署

- `qt_add_plugin(algoide_editor_cpp_highlight/cpp_completion, CLASS_NAME <no>)`：动态插件输出到 `build/plugins/editor/`，POST_BUILD 拷贝到 `<exe>/plugins/editor/`（windeployqt 不处理自定义插件）；
- 测试注入 `ALGOIDE_PLUGIN_DIR`（插件输出目录）：PluginManager 加载单测用真实 DLL 验证 qobject_cast 跨边界、capability 过滤、错误收集与幂等重载。

---

# 7. UI 设计

## 7.1 主窗口

采用 QSplitter + QTabWidget 组合，与 PRD 20.1 布局一致：

- 左：ProblemsPanel（独立搜索行 + 难度/标签筛选 + 清空筛选 + 刷新按钮 + 题目列表；空结果提示、键盘导航、Enter 选题与 VIP 标识）；
- 中：CodeEditorView（行号区 + 语法高亮 + 自动补全 + 自动缩进 + 查找替换，见 6.13）；
- 右：ProblemDetailPanel（题目描述、示例、代码模板预览与本地化去重标签；会员题显示官方跳转说明，详情外链仅允许有效 host 的 HTTP/HTTPS）；
- 底部：Output / Test / Submit / Log / Debug 五个标签页；OutputPanel 内再分「输出」（运行结果）与「编译」（原始 g++ 输出 + 可点击错误列表）两个子页；Log 为滚动日志 tail 视图；
- 顶部：菜单（编辑：保存/查找/替换；运行：Run/Test/Submit；视图：深色/浅色主题与三面板显隐）+ 工具栏（Run / Test / Submit）；
- 状态栏：光标行列 + 当前标准（左）、网络状态、Toolchain 状态、会话状态（右）。

`MainWindow::Panel` 枚举 `Problems / Detail / Bottom`，对应可勾选动作 `toggleProblemsPanelAction` / `toggleDetailPanelAction` / `toggleBottomPanelAction`。`layoutState()` 保存窗口几何、顶部及纵向 Splitter 和三面板可见性，采用版本化 JSON 后 Base64 编码；`restoreLayoutState()` 对损坏输入返回 false 并保留现有布局。布局持久化与去抖保存见 6.11。

原生菜单注册（V1.24）：自定义 `SmoothMenu` 必须先 `menu->setTitle(title)`，再 `menuBar()->addMenu(menu)`。`QMenuBar::addMenu(QMenu*)` 使用 `menuAction()` 的既有文本，不会自动采用 `addMenu(title)` 重载的标题；漏设会产生空菜单项，并使 Windows 菜单栏高度退化。真实窗口自动点击及截图已覆盖菜单可见性、主题切换和正常关闭。

### 7.1.1 连续曲率圆角（V1.17）

- `ui/smooth_corners` 提供共享 `smoothRectanglePath()` / `paintSmoothSurface()`：采用 Figma 风格、smoothing 0.6 的三次 Bézier squircle 近似，使直线到圆角的曲率从零渐入；这是连续曲率风格，不宣称路径全部节点具有严格 G2 连续性。几何实现参考 `figma/squircle`（MIT），许可随 `licenses/` 分发并记入 `THIRD_PARTY_NOTICES.md`；
- QML 注册 `Squircle`（`SmoothRectItem` / `SmoothBorder`），路径仅在尺寸、半径或边框宽度变化时重建；接入共享按钮、输入、下拉/数字/勾选控件，以及列表选中、详情卡片、测试结果、日志、滚动条等已有面板。完整圆形控件继续使用普通圆形，无圆角表面不做无意义替换；
- 原生 `SmoothFrame / SmoothLabel / SmoothLineEdit / SmoothButton / SmoothToolButton / SmoothMenu` 复用同一路径，覆盖工具栏、菜单、查找替换、错误气泡、补全、工具链提示、登录外框和手动模式横幅；文字、图标、选区、密码掩码、菜单动作及快捷键仍由原控件实现。登录只裁外容器，不干预 WebEngine 的输入、渲染或会话；
- `tests/unit/test_smooth_ui.cpp` 覆盖路径边界、QML 加载与主题/键盘交互、原生按钮/输入/菜单状态、气泡、补全和外框遮罩。系统原生对话框及 LeetCode 登录网页内部样式不在本轮范围，真实视觉验收仍按 RC-4 执行。
- 生命周期与绘制线程边界（V1.18）：`SmoothBorder` 作为 `SmoothRectItem` 的 C++ 子对象，显式设置 `QQmlEngine::CppOwnership`，避免 QML 垃圾回收接管；`QPainterPath`、填充色及边框颜色/宽度快照由 `QMutex` 同步，避免 GUI 线程更新与 Qt Quick 渲染线程 `paint()` 并发读写，`update()` 在锁外触发。
- 关闭阶段根因（V1.19）：后续在同一 `QBindingStorage::registerDependency` 故障点取得完整调用栈，路径为 `QSyntaxHighlighter` 析构解绑 `QTextDocument` → `QPlainTextEdit::textChanged` → `CodeEditorView::textEdited` → 已析构 `autosaveTimer.start()`。组合根中 `window` 先于两个栈上定时器构造，因此定时器先析构；连接上下文却使用 `app`，不能随定时器销毁自动断开。V1.18 的圆角所有权/绘制同步加固保留，但不是该崩溃根因。
- 关闭生命周期与验证（V1.19）：`textEdited` 以 `autosaveTimer` 为接收者，`layoutChanged` / `layoutSaveRequested` 以 `layoutSaveTimer` 为接收者，定时器析构即由 Qt 断开对应回调。`tests/unit/test_main_window.cpp` 使用真实插件高亮器覆盖定时器先销毁、迟到编辑/布局信号和窗口销毁；完整 CTest 1/1 通过（54.11 秒），真实应用连续两轮启动/关闭均返回 0。长期运行稳定性及 R1/R2 人工视觉检查继续保留。

## 7.2 关键交互

- 低干扰动画（V1.24）：`QmlTheme` 统一暴露 `animationsEnabled / motionFast / motionNormal / pressScale`，正常值为 `true / 90ms / 160ms / 0.985`。共享按钮、输入、下拉、勾选与数字控件仅对颜色、边框、选中指示及按压反馈做过渡，题目列表使用短促新增／选中反馈，输出页只让当前页响应输入；不改变快捷键、焦点和模型契约。读取 Windows `SPI_GETCLIENTAREAANIMATION` 并在主题刷新时重算；`ALGOIDE_ANIMATIONS=0/1` 仅用于诊断覆盖。减少动画时为 `false / 0 / 0 / 1.0`，不延迟功能状态。
- 自定义输入示例（V1.23）：`OutputPanel::setProblemExample` 保存完整结构化示例输入列表，仅在示例列表为空时回退 `sampleTestCase`；多示例下拉切换只改变当前待填入项，不改写输入。输入为空时，无修饰键 Tab、「使用示例」及题面「填入输入」均经同一 `acceptExampleInput()` 非空保护填入；非空（含空白字符）保持普通 Tab 编辑。「清空」恢复空输入和焦点但不自动填入。输入标签按 trim 后是否有有效内容提示单用例/批量运行。选题先调用 `beginProblemLoading()` 再 `openProblem()`，避免缓存同步 `detailReady` 后被加载态覆盖；详情到达后恢复该题 `custom_input.txt` 草稿，`networkFailed` / `paidContentBlocked` 调 `finishProblemLoading()` 退出加载态。切题、自动保存和关闭均保存原样文本。无示例时显示手动输入提示并禁用入口；
- 题面示例动作（V1.23）：`ProblemDetailModel::exampleAt()` 与 QML 使用同一索引及兜底规则；「复制输入」只写剪贴板，「填入输入」发出原始示例索引，「添加为用例」携带本组输入与期望输出，经 `nextCaseFile()/saveCase()` 新增启用的 `custom` 用例，成功后刷新并切换测试页，不覆盖示例 tombstone；
- 编译错误列表：点击条目 → 编辑器跳转并添加行标记（错误行 2.5s 临时高亮）；「编译」页同时保留 g++ 原始 stdout/stderr（警告可见）；
- 编辑体验（6.13.5）：行号区当前行强调、括号匹配/未配对提示、回车续缩进、`}` 回退缩进、Tab 缩进块、补全弹窗（普通标识符 ≥2 字符；成员访问与限定名支持空前缀 / Ctrl+Space 手动 / Up/Down/Enter/Tab/Esc）、Ctrl+F/H 查找替换；
- 题库体验：搜索匹配题号、中英文标题和 slug；标签来自全量列表去重排序，刷新时按标签键尽量保留选择；清空筛选恢复完整列表，空结果提供明确提示；
- 布局与可访问性：三个区域独立显隐、启动恢复布局，底部功能自动恢复底栏；共享按钮支持 Space/Enter/Return，输入框和下拉框具备焦点/禁用状态，QML 控件补充 Accessible 名称与状态。
- 编译/运行状态反馈：开始编译显示「编译中…」，运行前显示「运行中…」，避免后台执行期间界面无变化（M3）；
- 测试面板：失败用例红色高亮，展示期望/实际输出；用例选中联动编辑/停用/删除按钮，双击直接编辑；
- 提交按钮：提交中禁用并显示状态，轮询中显示倒计时；
- Session 失效：模态框，点击“去登录”打开系统浏览器；
- Toolchain 损坏：全屏遮罩，含错误码与修复按钮；
- 网络失败：顶部非阻塞横幅 + 状态栏图标变灰；
- 磁盘不足：右下角气泡通知，任务暂停。

## 7.3 快捷键

与 PRD 20.2 一致：F6 编译并运行、F7 本地测试、Ctrl+B 仅编译、Ctrl+Enter 提交、Ctrl+S 保存、Ctrl+F 查找、Ctrl+H 替换、Ctrl+Tab 循环切换底部面板（Ctrl+Shift+Tab 反向）；Ctrl+Alt+Left / Right / Down 分别切换左侧题库、右侧详情和底部面板。编辑器内补充：Tab/Shift+Tab 缩进/反缩进、Ctrl+Space 手动补全、Up/Down/Enter/Tab/Esc 补全导航与接受。

---

# 8. 数据模型与数据库

## 8.1 核心结构体

在 PRD 28 基础上补充：

```cpp
struct ProblemDetail
{
    Problem problem;
    std::vector<TestCase> examples;   // 题目示例算例
    std::string titleSlug;
    std::string metaDataJson;         // LeetCode 题目元数据（驱动生成的关键输入）
};

struct BuildRequest
{
    std::string workingDirectory;
    std::string standard;     // c++17
    std::string flags;
    std::vector<std::string> sources;  // solution.cpp, main.cpp
    std::string output;       // main.exe
};

struct JudgeStatus
{
    std::string submissionId;
    std::string state;        // PENDING / JUDGING / DONE / FAILED
    std::string verdict;      // Accepted / Wrong Answer / ...
    std::string detail;
};
```

## 8.2 SQLite Schema

```sql
CREATE TABLE IF NOT EXISTS settings (
    key   TEXT PRIMARY KEY,
    value TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS session (
    provider_id    TEXT PRIMARY KEY,
    encrypted_data BLOB NOT NULL,
    expires_at     TEXT,               -- Cookie 最大过期时间（V1.8 起落库，不再恒空）
    username       TEXT,               -- 离线恢复回显用户名（V1.8 增补）
    created_at     TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS problem_cache (
    id                   TEXT PRIMARY KEY,   -- 题号
    title                TEXT NOT NULL,
    title_cn             TEXT,               -- cn 中文标题（V1.7 增补，旧行回退英文）
    title_slug           TEXT NOT NULL,
    difficulty           TEXT,
    status               TEXT,               -- AC/NOT_STARTED/TRIED（V1.8 增补，列表 ✅ 标记）
    question_id          TEXT,               -- 真实 questionId（V1.8 增补，提交用；旧行 NULL 回退 id）
    tags_json            TEXT,
    description          TEXT,
    translated_content   TEXT,               -- 离线展示中文描述（V0.5 增补）
    starter_code         TEXT,
    code_snippets_json   TEXT,               -- 离线展示代码模板（V0.5 增补）
    meta_json            TEXT,               -- LeetCode 题目元数据
    examples_json        TEXT,               -- 示例用例
    fetched_at           TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS workspace (
    id          INTEGER PRIMARY KEY AUTOINCREMENT,
    problem_id  TEXT NOT NULL UNIQUE,
    path        TEXT NOT NULL,
    status      TEXT NOT NULL DEFAULT 'open',
    created_at  TEXT NOT NULL,
    updated_at  TEXT NOT NULL,
    last_open_at TEXT
);

CREATE TABLE IF NOT EXISTS test_case (
    id              INTEGER PRIMARY KEY AUTOINCREMENT,
    workspace_id    INTEGER NOT NULL,
    file_name       TEXT NOT NULL DEFAULT '',       -- 用例文件名 case_NNN（M3 增补）
    input           TEXT NOT NULL,
    expected_output TEXT NOT NULL,
    source          TEXT NOT NULL DEFAULT 'custom',  -- sample / custom
    enabled         INTEGER NOT NULL DEFAULT 1
);
CREATE UNIQUE INDEX IF NOT EXISTS idx_test_case_ws_file
    ON test_case(workspace_id, file_name);           -- M3 增补：upsert 冲突目标

CREATE TABLE IF NOT EXISTS submission (
    id           INTEGER PRIMARY KEY AUTOINCREMENT,
    workspace_id INTEGER NOT NULL,
    problem_id   TEXT NOT NULL,
    source_code  TEXT NOT NULL,
    status       TEXT NOT NULL,   -- Pending / Accepted / Wrong Answer / Time Limit Exceeded /
                                  -- Memory Limit Exceeded / Runtime Error / Compile Error / Timeout
    detail       TEXT,            -- 判题详情 JSON（status_code/runtime/memory/失败输出等，M3）
    submitted_at TEXT NOT NULL,
    judged_at    TEXT
);
```

说明：

- 用例的权威存储是 `workspace/tests/` 文件（`case_NNN.{in,out,meta.json}`，meta.json 存 `source/enabled`），`test_case` 表用于 UI 索引与自定义用例管理；
- 停用用例 = 文件改名 `case_NNN.in.disabled`（驱动批量扫描只认 `*.in`，见 6.4.2）；`test_case` 表行在保存/删除/启停时同步 upsert/delete（M3）；
- `problem_cache.examples_json` 是自动导入示例用例的数据源（M3 起为 `[{"input","output"}]`，v1 纯输入字符串数组兼容）；
- 数据库文件位于应用目录：`<exe>/algoide.db`。

## 8.3 metadata.json

```json
{
  "problemId": "1",
  "title": "Two Sum",
  "titleSlug": "two-sum",
  "provider": "leetcode-cn",
  "language": "cpp",
  "templateVersion": 1,
  "mode": "auto",
  "generatedAt": "2026-08-11T12:00:00+08:00"
}
```

---

# 9. 关键流程

## 9.1 首次启动

```text
启动 → 读取设置 → Toolchain Health Check
  → Ready? ──否──→ ToolchainOverlay（一键修复 / 手动路径）
  → 是 → 检查 Session
  → 有会话 → 进入主窗口并刷新题目缓存
  → 无会话 → 引导导入 Cookie → 进入主窗口
```

## 9.2 选题

```text
选择题目 → ProblemCache 命中? ──否──→ 在线拉取详情并写缓存
  → 创建 Workspace（已存在则直接打开）
  → 生成 solution.cpp（模板）+ main.cpp（测试驱动）
  → 导入示例用例到 tests/ → 进入编辑
```

## 9.3 编译运行

```text
用户点击 Run
  → CompilerService 后台编译
  → 失败 → 错误列表 + 点击定位
  → 成功 → RunnerEngine 启动 main.exe（后台；输入框有内容 → 附加 --case 单用例，为空 → 批量跑全部用例）
  → 展示 stdout / stderr / 退出码 / 耗时
```

## 9.4 提交

```text
用户点击 Submit
  → （默认）本地测试
  → 提交 solution.cpp → Submitting
  → Waiting：60s 轮询，最多 5 次
  → Done → 展示判题结果并写入 submission
  → Timeout → 本地保留，可手动重新提交
```

---

# 10. 并发与线程模型

- UI 线程负责界面与交互；
- 编译、运行等阻塞任务通过 `TaskExecutor`（QThreadPool）执行，结果经 Qt 信号回 UI 线程；
- QProcess 在 worker 线程内创建并同步等待（`waitForFinished`），配合超时 kill；避免在 UI 线程阻塞；
- 网络请求使用 QNetworkAccessManager 异步模型；
- 提交轮询由 UI/服务线程的 QTimer 驱动；
- 所有跨线程信号使用队列连接（QueuedConnection）。

---

# 11. 安全设计

- Session 使用 DPAPI（CryptProtectData，CurrentUser）加密存储，日志中不记录 Cookie；
- 登录回调安全：一次性 token、仅绑定 127.0.0.1、Host 校验、单次有效、TTL 10 分钟、Cookie 不落日志（详见 6.1.1）；
- 不保存明文密码，不做密码登录；
- 用户程序在独立进程运行，超时 kill 进程树（Job Object），防止死循环阻塞 IDE；
- 工作目录隔离：每次构建/运行使用独立 Workspace build 目录；
- 提供“退出登录 / 清除本地数据”入口，清除后删除本地会话与缓存（可选项）。

---

# 12. 测试策略

## 12.1 单元测试

| 模块 | 测试点 |
|---|---|
| TestDriverGenerator / TypeCodec | 签名解析、int/string/vector/嵌套容器编解码、ListNode/TreeNode 编解码、多组用例输出标记、Manual Mode 回退 |
| TestEngine | 输出比对（忽略空白）、失败收集、全部失败场景 |
| SubmissionService | 状态机转换、5 次轮询超时、重提流程（Fake 网络） |
| Session 持久化 | Cookie 序列化往返、DPAPI 加密写读、旧格式/损坏 blob 拒绝清除 |
| 登录状态机 | 五态迁移、restore 三态（有效/失效/网络不可达保留）、401/403 全清链路、COOKIE_ERROR |
| 登录 UI | LoginWidget 五态按钮显隐/文案/错误展示与清空 |
| ToolchainManager | 路径检测、版本解析、Missing/Broken 判定 |
| ErrorRecovery | 退避重试次数、Session 失效不重试、错误码映射 |

## 12.2 集成测试

- 本地 Fake HTTP Server 模拟 LeetCode 列表/详情/提交/轮询接口；
- 端到端流程：选题 → 生成驱动 → 编译 → 运行 → 测试 → 提交（Fake OJ）；
- 真实 LeetCode 冒烟测试只在人工验收阶段执行，不进 CI。

## 12.3 验收映射

PRD 第 30 章 AC-01 ~ AC-09 全部纳入 Release 检查清单。

---

# 13. 里程碑任务拆分

| 里程碑 | 主要任务 |
|---|---|
| M0 脚手架 | 仓库、CMake 目标、CI、测试框架、日志、基础窗口 |
| M1 题目与登录 | 联调工作包（tools/leetcode_probe + 契约表回填，第一张任务卡）、WebEngine 登录（LeetCodeSessionManager + LeetCodeSessionStore 持久化）、SecureStorage、LeetCodeProvider、ProblemCache、ProblemsPanel、LoginWidget |
| M2 编辑与编译运行 | WorkspaceManager、TestDriverGenerator、CodeEditorView、ToolchainManager、CompilerService、RunnerEngine |
| M3 测试与提交 | TestEngine、SubmissionService、测试/提交面板、判题轮询与超时 |
| M4 打磨与发布 | 编辑器插件系统（6.13）、编辑器交互完善、UI 修复、Log 面板、性能测量、Qt IFW + ZIP 打包、README/截图、AC-01~09 验收 |

---

# 14. 风险与待确认项

## 14.1 风险

| 风险 | 影响 | 应对 |
|---|---|---|
| LeetCode 接口/登录机制变更 | 登录、题目、提交不可用 | 全部收敛在 LeetCodeProvider；Cookie 导入兜底 |
| 题目输入格式多样（链表/树/嵌套容器/设计题） | 驱动生成失败 | 以 LeetCode metaData 驱动代码生成 + TypeCodec 注册表统一扩展；不支持类型走 Manual Mode 并明确提示 |
| 编辑器插件 DLL 缺失/损坏（部署不全、被杀软拦截） | 高亮/补全能力缺失 | 编辑器退化为纯文本编辑，主链路不受影响；启动日志 + Log 面板记录加载错误；插件与主程序接口版本经 IID 字符串约束 |
| 内置 MinGW 体积大 | 安装包超 350MB | 压缩、检测复用本机、可选组件 |
| 用户程序恶意行为 | 主进程崩溃/资源耗尽 | Job Object + Timeout + 进程隔离 |

> 注：ADR-06 的 QScintilla 主选路径未引入（第三方库需另行获取，且本项目为 GPL 开源不存在许可障碍）；M4 已在回退分支（QPlainTextEdit + QSyntaxHighlighter）上以插件化方式落地全部基础编辑能力（6.13），后续如需 Scintilla 级特性可在插件层替换实现。

## 14.2 待确认项

- TypeCodec 的 V0.1 启用范围：基础类型 + 一维/二维容器 + ListNode/TreeNode（链表/树为高频数据结构，随 V0.1 发布）；复杂类型与多方法设计题仍走 Manual Mode 或 P1（已定，见 6.4.4）；
- 多方法设计题（LRUCache、Trie 等）V0.1 不支持，由 Manual Mode 兜底，P1 实现 ops/args 驱动（已定）；
- 6.2.1 基线契约条目需经 tools/leetcode_probe 联调后逐项回填"已验证 / 实测差异"；leetcode.cn 的 Cookie 名称与个别端点差异以实测为准；
- "登录后自动回跳"（自定义协议方案）列为 P1 联调项，V0.1 采用本地桥页面 + 粘贴主通道（见 6.1 / 6.1.1）；
- 运行超时默认值 15s 是否合适（可配置，实现后按实测校准）。

---

# 15. 开发规范

## 15.1 C++ 编码规范

- 以最新版 Google C++ Style Guide（2025 前后版本）为基线，结合 C++20 与 Qt 项目实际调整；
- 命名：文件名 `snake_case`；类型 `PascalCase`；函数/变量 `snake_case`；类数据成员使用尾部下划线（`member_`）；
- Qt 扩展：QObject 子类遵循 Qt 惯例，信号/槽使用 `camelCase`，信号命名可读（如 `sessionExpired`、`compileFinished`）；
- 内存与所有权：优先 `std::unique_ptr` / `std::shared_ptr`（按所有权语义选择），禁止裸 `new/delete`（由 Qt 父对象管理的小部件除外）；
- 头文件自包含，统一 `#pragma once`；include 顺序：自身头文件 → C/C++ 标准库 → 第三方 → Qt → 项目内部；
- 公共接口使用 Doxygen 注释；代码注释使用英文，对外文档使用中文；
- 错误处理：业务层通过返回值/错误码或异常表达失败，UI 边界统一转换为 PRD 25.5 的错误类型；
- 遵循 RAII，保证进程、文件、数据库连接等资源在异常路径下正确释放。

## 15.2 格式化与静态检查

- `.clang-format`：基于 Google 风格做 Qt 项目微调；CI 强制 `clang-format --dry-run --Werror`；
- `.clang-tidy`：启用 `google-*` 与核心安全、性能检查，PR 前必须通过；
- `.editorconfig`：统一换行（LF）、缩进（2 空格，Google 基线；如评审后统一调整为 4 空格则全局同步）；
- 编译告警：开发与 CI 均开启 `-Wall -Wextra -Wpedantic`，CI 将告警视为错误。

## 15.3 提交与协作规范

- 提交信息遵循 Conventional Commits：`feat / fix / docs / refactor / test / chore / build / ci`；
- 分支策略：主干开发（trunk-based），功能分支 + PR 合并，PR 至少 1 人评审（个人项目以自评 + CI 门禁兜底）；
- 版本号遵循 Semantic Versioning。`CMakeLists.txt` 的 `project(... VERSION x.y.z)` 是**唯一产品版本源**；日常功能提交不改该号。发版时改 VERSION、配置 `-DALGOIDE_RELEASE=ON`、打 git tag `vx.y.z` 并跑 `package`。未发版构建版本串为 `x.y.z-dev`（`algoide --version` / `QApplication::applicationVersion()`）。文档版本（PRD/TDD 头部）与产品版本独立。
- PR 门禁：格式化检查、静态检查、单元测试、集成测试全部通过后才可合并；
- 代码评审关注：接口设计、错误处理、资源生命周期、线程安全、与 PRD/TDD 的一致性。

## 15.4 文档规范

- 产品与设计文档统一放在 `docs/`（PRD、TDD 等），文档版本与产品里程碑对应；
- 新增技术决策在 PRD 第 40 章 ADR 或 TDD 中记录，保持“决策可追溯”；
- README 使用中英双语（中文为主），贡献指南（CONTRIBUTING.md）提供开发环境搭建与提交流程。

## 15.5 ADR-11：宿主形态（V0.x）

**决策：**

- **核心业务**保持 `Application` 组合根 + `algoide_core` 静态库，**不**把编译/题目/提交做成可热卸载插件（卸掉即不可用，同进程 DLL 仍能读会话，攻击面变大）。
- **能力插件**维持现状：编辑器高亮/补全 DLL；日后格式化、第二语言适配器也可插件化。
- **界面栈：** 允许用 **QML + 现有 C++ Model/View** 逐步替换 QWidget 壳（见 `docs/superpowers/specs/2026-08-16-qml-ui-migration-design.md`）。QML 的 `ListView`/`TableView` 直接绑 `QAbstractItemModel`，不是两套数据层。编辑器与 WebEngine 登录可后迁。

**Debugger：** V0.2 按 PRD 9.1/15 做 GDB/MI（规格 `docs/superpowers/specs/2026-08-16-gdb-debugger-design.md`），本轮只设计不实现。

**不做：** Qt IFW MaintenanceTool 在线升级仓库（安装包/ZIP 已另案）。

---

# 16. 附录：错误码

| 错误码 | 含义 | 提示层级 |
|---|---|---|
| 0xE001 | BadArgument（参数非法） | 内联提示 |
| 0xE002 | Unsupported（暂不支持） | 内联提示 |
| 0xE003 | IoFailure（文件/磁盘 IO） | 气泡通知 |
| 0xE004 | Internal（未预期内部错误） | 日志 + 模态 |
| 0xE005 | Network（网络不可达 / 超时） | 顶部横幅 + 状态栏 |
| 0xE006 | SessionExpired（会话失效） | 模态对话框 |
| 0xE007 | LoginNotCompleted（网页登录未完成） | LoginWidget 内联 |
| 0xE008 | AuthenticationFailed（Cookie 存在但未认证） | LoginWidget 内联 |
| 0xE009 | LeetCodeUnavailable（429 / 5xx / 风控） | LoginWidget 内联 + Retry |
| 0xE00A | InvalidResponse（响应无法解析） | LoginWidget 内联 |
| 0xE00B | CookieError（Cookie 转换/注入异常） | LoginWidget 内联 |
| 0xE00C | ServerError（HTTP 4xx/5xx，V1.8：与 Network 传输错误区分） | 顶部横幅 + 状态栏 |
