# Panel Interaction P0 Implementation Plan

> **For agentic workers:** Execute task-by-task. Spec: `docs/superpowers/specs/2026-08-16-algoide-panel-interaction-design.md`

**Goal:** P0 底栏焦点与自动切页契约（展示 ≠ 抢焦点 + Esc 回编辑器）。

**Architecture:** `MainWindow` 提供 `activateBottomTab(tab, FocusPolicy)`；`Application` 在 Build/Run/Test/Submit 回调中调用；`OutputPanel` 负责内页切换但不抢焦点。

**Tech Stack:** Qt 6 Widgets / C++20

---

### Task 1: MainWindow 底栏激活 API + Esc

**Files:** `src/ui/main_window.h`, `src/ui/main_window.cpp`

- [x] 增加 `BottomTab` / `FocusPolicy` 与 `activateBottomTab` / `focusEditor`
- [x] Ctrl+Tab 与用户切 Tab → `FocusPanel`；自动激活 → `KeepEditor`
- [x] Esc（焦点在底栏内）→ 回编辑器

### Task 2: OutputPanel 内页切换不抢焦点

**Files:** `src/ui/output_panel.h`, `src/ui/output_panel.cpp`

- [x] `showCompiling` / `showBuildResult` → 内页「编译」
- [x] `showRunning` / `showRunResult` → 内页「输出」
- [x] 确认只读区无 caret（已有则验收）

### Task 3: Application 接线

**Files:** `src/app/application.cpp`

- [x] 编译/运行/测试/提交各阶段调用 `activateBottomTab(..., KeepEditor)`

### Task 4: 构建验证

- [x] `cmake --build build --target algoide`
