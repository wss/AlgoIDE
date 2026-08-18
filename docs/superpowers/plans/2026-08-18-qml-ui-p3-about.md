# QML UI P3 — 关于对话框换壳

> **For agentic workers:** 按任务顺序实现；完成后勾选。本任务不含设置页表单 QML 化。

**Goal:** 用 `AboutDialog` + `About.qml` 替换 `application.cpp` 中的 `QMessageBox::about`；设置对话框本步保持 QWidget。

**Architecture:** `AboutDialog`（QDialog）嵌入 `QQuickWidget` 展示只读关于文案；`AboutModel` 暴露版本与说明字段；底部关闭按钮仍为 QWidget。复用 `QmlTheme`；析构前 `setSource({})`。版本号由调用方传入（避免 `algoide_ui` 依赖 generated `algoide_version.h`）。

**Tech Stack:** Qt 6.8 Quick / Qml / QuickControls2 Basic / QuickWidgets

**Spec:** `docs/superpowers/specs/2026-08-16-qml-ui-migration-design.md` §3 P3

## Files

- Create: `src/ui/about_model.h` / `.cpp`
- Create: `src/ui/about_dialog.h` / `.cpp`
- Create: `qml/About.qml`
- Modify: `src/app/application.cpp`（`aboutRequested` → `AboutDialog`）
- Modify: `CMakeLists.txt`
- Test: `tests/unit/test_about_model.cpp`
- Modify: 迁移规格 P3

## Tasks

- [x] Task 1: `AboutModel` + 单测
- [x] Task 2: `About.qml` + `AboutDialog`
- [x] Task 3: `application.cpp` 接线
- [x] Task 4: CMake + 构建
- [x] Task 5: 更新迁移规格

## 验收

- 帮助 → 关于 AlgoIDE：可见版本号、简介、GPL-3.0、Qt 6.8、本机编译说明
- 深浅色下配色正确；关闭对话框无 TypeError
- 设置页行为不变

## 不做

- SettingsDialog QML 换壳
- 调试面板、主窗口壳
