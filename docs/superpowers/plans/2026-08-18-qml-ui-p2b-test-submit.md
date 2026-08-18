# QML UI P2b — 底栏 Test / Submit 换壳

> **For agentic workers:** 按任务顺序实现；完成后勾选。本任务不含调试面板与 P3。

**Goal:** 用 `QQuickWidget` + QML 替换底栏「测试」「提交」的只读/列表展示区；按钮、勾选、用例编辑对话框仍为 QWidget；C++ Service 与对外 API/信号不变。

**Architecture:**  
- Test：顶部按钮行留 QWidget；总结文案 + 用例列表 + 详情只读区迁 `TestPane.qml`。`CaseListModel` 补 `roleNames()` / `ActualRole`；`TestPanelBridge` 承载选中行、总结与详情文案，双击发 `editRequested`。  
- Submit：提交按钮 +「提交前本地测试」勾选留 QWidget；状态/错误条 + 判题详情 + 历史列表迁 `SubmitPane.qml`。`SubmissionListModel` 补 `roleNames()`；`SubmitPanelBridge` 承载状态/错误/详情，历史点击发 `historyActivated(recordId)`。  
复用 `QmlTheme`；析构前 `setSource({})`。

**Tech Stack:** Qt 6.8 Quick / Qml / QuickControls2 Basic / QuickWidgets

**Spec:** `docs/superpowers/specs/2026-08-16-qml-ui-migration-design.md` §3 P2b

## Files

- Create: `src/ui/test_panel_bridge.h`
- Create: `src/ui/submit_panel_bridge.h`
- Create: `qml/TestPane.qml`、`qml/SubmitPane.qml`
- Modify: `src/ui/case_list_model.h` / `.cpp`（`roleNames`、`ActualRole`）
- Modify: `src/ui/submit_list_model.h` / `.cpp`（`roleNames`）
- Modify: `src/ui/test_panel.h` / `.cpp`
- Modify: `src/ui/submit_panel.h` / `.cpp`
- Modify: `CMakeLists.txt`
- Test: `tests/unit/test_test_submit_models.cpp`（或扩展 `test_m2_models.cpp`）
- Modify: 迁移规格 P2b 验收

## Tasks

- [x] Task 1: Model `roleNames` + Bridge + 单测
- [x] Task 2: `TestPane.qml`；`TestPanel` 嵌 `QQuickWidget`
- [x] Task 3: `SubmitPane.qml`；`SubmitPanel` 嵌 `QQuickWidget`
- [x] Task 4: CMake + 构建 `algoide` / `algoide_tests`
- [x] Task 5: 更新迁移规格 P2b

## 验收

- F7 /「运行全部用例」总结与色点状态仍正确；选中用例看输入/期望/实际；添加/编辑/启停/删除仍走对话框与现有信号
- 提交按钮与勾选仍为 QWidget；状态机文案、错误条、判题详情、历史点击回填详情仍可用
- 深浅色切换后 QML 配色更新；退出前卸 QML
- 不改 Debug / 登录 / 编辑器 / Service

## 不做

- 调试面板 QML
- P3 设置/关于
- 主窗口壳、筛选条、菜单/工具栏/状态栏
