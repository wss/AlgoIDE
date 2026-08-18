# QML UI P0 — 题目列表嵌板

**Goal:** 在 `ProblemsPanel` 用 `QQuickWidget` 替换 `QListView`，Model 仍为 C++ `ProblemFilterModel`。

**Spec:** `docs/superpowers/specs/2026-08-16-qml-ui-migration-design.md`

## Tasks

- [x] 文档 / ADR-11
- [x] CMake Quick/Qml/QuickControls2/QuickWidgets + `qt_add_qml_module`
- [x] `QmlTheme` + `ProblemListBridge`
- [x] `qml/ProblemList.qml` + `ProblemsPanel` 接线
- [x] 主题切换 `refreshTheme`
- [x] 构建 `algoide`
