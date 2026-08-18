# QML UI P1 — 题目详情换壳

> **For agentic workers:** 按任务顺序实现；完成后勾选。

**Goal:** 用 `QQuickWidget` + `ProblemDetail.qml` 替换右侧详情面板的 QWidget 视图；`showDetail` / `ProblemService` 数据流不变。

**Architecture:** C++ `ProblemDetailModel`（QObject）承接 `ProblemDetail`，向 QML 暴露标题/难度/题面 HTML/示例列表/C++ 模板；示例与模板用 QML 块渲染（主题一致），题面保留 HTML（`Text.RichText`）。复用 `QmlTheme`。

**Tech Stack:** Qt 6.8 Quick / Qml / QuickControls2 Basic / QuickWidgets

**Spec:** `docs/superpowers/specs/2026-08-16-qml-ui-migration-design.md` §3 P1

## Files

- Create: `src/ui/problem_detail_model.h` / `.cpp`
- Create: `qml/ProblemDetail.qml`
- Modify: `src/ui/problem_detail_panel.h` / `.cpp`
- Modify: `CMakeLists.txt`（源文件 + `QML_FILES`）
- Modify: `docs/superpowers/specs/2026-08-16-qml-ui-migration-design.md`（P1 状态）

## Tasks

- [x] Task 1: `ProblemDetailModel`
- [x] Task 2: `ProblemDetail.qml`
- [x] Task 3: `ProblemDetailPanel` → `QQuickWidget`
- [x] Task 4: CMake + 构建 `algoide`
- [x] Task 5: 更新迁移规格 P1

## 验收

- 选题后详情标题（中文优先）、难度色、题面、示例输入/输出、C++ 模板可见
- 空态文案保留
- 深浅色切换后详情配色更新
- 不发 HTTP（仍只展示 Service 注入的数据）
