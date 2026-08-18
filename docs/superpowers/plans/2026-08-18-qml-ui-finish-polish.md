# QML UI 收尾换壳与控件质感 — 实现计划

> **For agentic workers:** 按批次实现；每批可编译点测。REQUIRED：对照 `docs/superpowers/specs/2026-08-18-qml-ui-finish-polish-design.md`。

**Goal:** 剩余 View 换 QML（设置/筛选/调试/面板按钮/状态栏）+ 共享控件质感；编辑器与登录不换；主菜单仍原生。

**Architecture:** `qml/Algo*.qml` 共享控件绑定 `theme`；各面板 Bridge + 整页 QML；析构卸源。

**Tech Stack:** Qt 6.8 Quick / Controls Basic / QuickWidgets

**Spec:** `docs/superpowers/specs/2026-08-18-qml-ui-finish-polish-design.md`

## Files（总览）

- Create: `qml/AlgoButton.qml`、`AlgoTextField.qml`、`AlgoCheckBox.qml`、`AlgoComboBox.qml`、`AlgoSpinBox.qml`、`AlgoRadio.qml`
- Create: `qml/SettingsPane.qml`、`qml/DebugPane.qml`、`qml/StatusBarPane.qml`
- Create: `src/ui/settings_bridge.h`、`debug_panel_bridge.h`、`status_bar_model.h` / `.cpp`、`problems_panel_bridge` 扩展或筛选属性进现有 bridge
- Modify: ProblemsPanel（整页 QML）、SettingsDialog、DebugPanel、StatusBar、Test/Submit/Output/Log/About 内嵌按钮、ProblemList.qml、CMakeLists、迁移规格

## Tasks

- [x] ① 共享 Algo* 控件 + CMake QML_FILES
- [x] ② Settings 全 QML + Problems 筛选并入 ProblemList
- [x] ③ DebugPanel QML
- [x] ④ Test/Submit/Output 按钮进 QML + StatusBar QML
- [x] 更新规格状态 + 构建验证

## 不做

- 编辑器、登录 WebEngine、主菜单/工具栏改 QML 顶栏
- git commit（除非用户要求）
