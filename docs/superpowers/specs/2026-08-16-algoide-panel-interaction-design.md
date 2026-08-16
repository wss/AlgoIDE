# AlgoIDE 底栏与主路径交互设计规格

**日期：** 2026-08-16  
**状态：** P0/P1/P2 已落地（2026-08-16）  
**路径：** B — 薄协调层 + 规格契约  
**优先级：** P0 → P1 → P2（用户确认）  
**依据：** PRD 20.1/20.2、TDD 7.1、瑞士风视觉规格 `2026-08-13-algoide-swiss-ui-design.md`；对照 VS Code / Visual Studio / CLion / LeetCode 网页

---

## 1. 目标与非目标

### 1.1 目标

- 在 **不改变 PRD 三栏 + 底栏信息架构** 的前提下，定义底栏/主路径的交互契约，使行为接近常见桌面 IDE + 刷题产品共识。
- 用薄协调层统一「切 Tab / 是否抢焦点」，避免规则散落在各 Panel。
- **硬验收以 P0 为准**；P1/P2 同文档写清意图，实现可分期。

### 1.2 非目标

- 不重做布局（不引入活动栏大改、不改为编辑器优先隐藏底栏）。
- 不做底栏 Auto-Hide / 浮动工具窗（JetBrains 级视窗模式）。
- 不把「是否抢焦点」做成设置项（V0.1；日后可加）。
- 不引入 toast 轰炸、按钮弹跳动画、QML。
- 本规格 **不直接改代码**；实现另开 implementation plan。

---

## 2. 跨产品共识（调研摘要）

| 共识 | 来源 | AlgoIDE 映射 |
|---|---|---|
| 展示 ≠ 抢焦点 | CLion「Activate tool window」与「Focus tool window」分离；VS Code 社区反对后台 show 抢焦点 | `activateBottomTab(tab, KeepEditor)` 为默认 |
| 失败优先问题列表 | VS「Always show Error List if build finishes with errors」 | 编译失败 → Output 内「编译」+ 错误列表 |
| 只读输出像日志 | 各 IDE Output | 无 caret、箭头光标、可选中复制 |
| Esc 回编辑器 | CLion | 焦点在底栏时 Esc → 编辑器 |
| 刷题结果自动展开 | LeetCode Run→Console / Submit→Submissions | Run→Output；Test→Test；Submit→Submit |

---

## 3. 架构：PanelCoordinator（路径 B）

### 3.1 职责边界

| 组件 | 职责 |
|---|---|
| `PanelCoordinator`（名可调整；可先作 `MainWindow`/`Application` 内单一路由函数，再抽类） | 根据事件：切换底栏 Tab；决定是否将键盘焦点交给底栏；不修改结果文案 |
| `OutputPanel` / `TestPanel` / `SubmitPanel` / `LogPanel` | 只渲染内容与内部子页；**不**擅自 `setFocus` 到日志区 |
| `CodeEditorView` | 默认焦点锚点；接收 Esc 回焦 |
| `StatusBar` | 消费 Busy/Ready（P1/P2） |

### 3.2 建议 API（实现时细化）

```text
activateBottomTab(Tab tab, FocusPolicy policy)
  Tab = Output | Test | Submit | Log
  FocusPolicy = KeepEditor | FocusPanel   // 默认 KeepEditor

notifyBusy(bool)   // P1：与状态栏对接，可后置
```

- 编译/运行结果的 **内容** 仍由现有 `showBuildResult` / `showRunResult` 等写入。
- Coordinator 在内容刷新 **前后** 调用 `activateBottomTab`，保证「切页」与「焦点」策略一致。

### 3.3 放置建议

- 优先挂在 `MainWindow`（拥有 `bottomTabs_`），由 `Application` 在 Build/Run/Test/Submit 回调里调用。
- 若逻辑超过约一个屏幕，再抽 `src/ui/panel_coordinator.h/.cpp`。

---

## 4. P0 — 底栏焦点与自动切页（硬验收）

### 4.1 事件 → 行为

| 事件 | 底栏 Tab | Output 内页 | 抢焦点？ |
|---|---|---|---|
| 编译开始 | Output | 编译 | 否 |
| 编译成功 | Output | 编译 | 否 |
| 编译失败 | Output | 编译（错误列表可见） | 否 |
| Run 开始 | Output | 输出 | 否 |
| Run 结束 | Output | 输出 | 否 |
| Test 开始 / 结束 | Test | — | 否 |
| Submit 开始 / 判题更新 | Submit | — | 否 |
| 用户点击底栏 Tab / Ctrl+Tab | 目标页 | — | **是**（用户主动） |
| Esc（焦点在底栏控件内） | 不变 | 不变 | 焦点回编辑器 |

### 4.2 只读输出观感

- Output 内「输出」「编译」日志：`setCursorWidth(0)`、箭头光标、`TextSelectableByMouse`；不可键入。
- 「自定义输入」保持可编辑（I 型光标 + caret）。
- 错误列表点击：跳转编辑器行号（现有行为保留），跳转后焦点在编辑器。

### 4.3 P0 验收清单

- [ ] 自动切页从不把插入符/键盘焦点抢进只读日志区。
- [ ] 编译失败可见「编译」页与错误列表，编辑器仍可继续键入（除非用户点了错误行）。
- [ ] Esc 从底栏回到编辑器。
- [ ] Ctrl+Tab / 点击 Tab 时，焦点进入该面板合理控件（可聚焦的输入或列表，而非只读 caret）。

---

## 5. P1 — 刷题主路径反馈（意图，可分期）

### 5.1 路径

```text
编辑 ─F6─► 编译中 ─成功─► 运行中 ─► 输出就绪
           └失败─► 编译页就绪
编辑 ─F7─► 测试中 ─► Test 就绪
编辑 ─Ctrl+Enter─►（可选本地预测）─► 提交中 ─► Submit 就绪
```

### 5.2 反馈规则

| 阶段 | UI | Coordinator |
|---|---|---|
| 进行中 | 按 P0 切 Tab；面板内短文案；状态栏 Busy | `KeepEditor` |
| 成功 | 结果写入对应面板；Busy→Ready | 无 toast |
| 本地失败 | Output「编译」或 Test 失败对比 | `KeepEditor` |
| 提交/网络失败 | Submit 内联错误；会话过期走 ErrorBanner | `KeepEditor` |
| 预测失败二次确认 | 对话框；取消后焦点回编辑器 | — |

### 5.3 刻意不做

- 不把 Submit 结果塞进 Output。
- 不加重叠 toast / 按钮动画。

---

## 6. P2 — 密度与可发现性（意图，可分期）

| 项 | 决定 |
|---|---|
| 底栏外层 Tab 文案 | 统一短英文：`Output` / `Test` / `Submit` / `Log`（对齐 PRD 示意） |
| Output 内页 | 保留中文「输出」「编译」 |
| 状态栏 Busy | 编译/运行/测试/提交共用同一 Busy；结束回 Ready |
| 空态 | 短说明；无插画堆砌（对齐瑞士风 6.4） |
| 列表 | 保持现有委托密度；不卡片化 |
| 快捷键 | 菜单已有即可；底栏不加 tip chip 条 |
| i18n | 只修明显中英混用；不做全站工程 |

---

## 7. 与现有规格的关系

- **视觉**：继续遵守 `2026-08-13-algoide-swiss-ui-design.md`（硬边、token、主 CTA）。
- **账号圆形头像**：用户后续明确要求，视为对瑞士风「硬边按钮」在账号入口上的例外；本规格不回退该例外。
- **PRD 快捷键**：F6 / F7 / Ctrl+Enter / Ctrl+Tab 等不变；本规格补充 Esc 回编辑器。

---

## 8. 实现分期建议

1. **M-交互-P0：** Coordinator + 切页/焦点契约 + Esc + 只读 caret 验收。  
2. **M-交互-P1：** Busy 联动与主路径文案一致性（若已有则只对齐 Coordinator）。  
3. **M-交互-P2：** Tab 文案统一与空态文案扫尾。

---

## 9. 修订记录

| 版本 | 日期 | 说明 |
|---|---|---|
| 0.1 | 2026-08-16 | 初稿：调研 D → 默认 P0→P1→P2 → 路径 B；三节规格用户口头确认 |
| 0.2 | 2026-08-16 | P0 落地：`MainWindow::activateBottomTab` / Esc 回编辑器；Application 接线；Output 内页成败均切「编译」 |
| 0.3 | 2026-08-16 | P1/P2 落地：提交 Busy 与状态机联动；判题成功不再 toast；Test 进行中文案；状态栏「忙碌/就绪」；空态文案扫尾 |
