# Panel Interaction P1/P2 Implementation Plan

> Spec: `docs/superpowers/specs/2026-08-16-algoide-panel-interaction-design.md`

**Goal:** P1 主路径反馈 + P2 密度/空态扫尾。

---

### Task 1: P1 Busy + 文案 + toast

- [x] `SubmissionService::stateChanged` → `setStatusBusy` + Submit 切页 KeepEditor
- [x] 判题成功去掉 toast；超时保留
- [x] Test：`showProgress`（编译中 / 测试中）
- [x] 状态栏文案：忙碌… / 就绪

### Task 2: P2 空态

- [x] 底栏 Tab 已为英文 Output/Test/Submit/Log
- [x] Test / Submit / Log 空态短说明
- [x] Submit/Log 只读无 caret

### Task 3: 构建

- [x] `cmake --build build --target algoide`
