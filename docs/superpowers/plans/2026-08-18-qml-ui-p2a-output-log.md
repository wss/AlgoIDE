# QML UI P2a — 底栏只读面板（Output / Log）

> **For agentic workers:** 按任务顺序实现；完成后勾选。本任务不包含 P2b（Test / Submit）与调试面板。

**Goal:** 用 `QQuickWidget` + QML 替换底栏「输出」「日志」的只读视图；C++ Model/Service 与对外 API 不变。

**Architecture:** 输出面板保留自定义输入（`QPlainTextEdit`）与 `errorClicked` 接线；运行/编译文本与错误列表展示迁到 `OutputPane.qml`。日志面板文件 tail / 轮询仍在 C++，`LogLineModel` 供 QML ListView 着色展示；跟随/清空经 `LogPanelBridge`。复用 `QmlTheme`；析构前 `setSource({})`。

**Tech Stack:** Qt 6.8 Quick / Qml / QuickControls2 Basic / QuickWidgets

**Spec:** `docs/superpowers/specs/2026-08-16-qml-ui-migration-design.md` §3 P2（P2a）

## Files

- Create: `src/ui/output_text_model.h` / `.cpp`
- Create: `src/ui/output_panel_bridge.h`
- Create: `src/ui/log_line_model.h` / `.cpp`
- Create: `src/ui/log_panel_bridge.h`
- Create: `qml/OutputText.qml`、`qml/OutputPane.qml`、`qml/LogView.qml`
- Modify: `src/ui/output_panel.h` / `.cpp`
- Modify: `src/ui/log_panel.h` / `.cpp`
- Modify: `src/ui/error_list_model.h` / `.cpp`（`roleNames()` 供 QML）
- Modify: `CMakeLists.txt`
- Test: `tests/unit/test_output_log_models.cpp`
- Modify: `docs/superpowers/specs/2026-08-16-qml-ui-migration-design.md`

## Tasks

- [x] Task 1: `OutputTextModel` / `OutputPanelBridge` / `LogLineModel` / `LogPanelBridge` + 单测
- [x] Task 2: `OutputText.qml` + `OutputPane.qml`；`OutputPanel` 嵌 `QQuickWidget`
- [x] Task 3: `LogView.qml`；`LogPanel` 嵌 `QQuickWidget`，保留 tail
- [x] Task 4: CMake `QML_FILES` + 构建 `algoide` / `algoide_tests`
- [x] Task 5: 更新迁移规格 P2a

## 验收

- Run/Compile 文案与进行中状态仍经 `showCompiling` / `showRunning` / `showBuildResult` / `showRunResult` / `appendOutput`
- 编译错误列表点击仍发 `errorClicked`
- 自定义输入仍为 QWidget，Run 读 `customInput()`
- 日志增量 tail、ERROR/WARN 着色、跟随滚动、清空显示
- 深浅色切换后 QML 配色更新；退出前卸 QML
- 不改 Test / Submit / Debug 面板

## 不做（P2b+）

- TestPanel / SubmitPanel QML 换壳
- 调试面板
- 登录 WebEngine、编辑器、编译/运行/提交 Service
