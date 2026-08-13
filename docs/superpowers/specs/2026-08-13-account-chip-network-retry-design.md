# AlgoIDE 顶栏账号芯片与网络失败重试 · 设计

**日期：** 2026-08-13  
**状态：** 已确认（brainstorm）  
**范围：** 顶栏右侧账号入口、下拉菜单、网络失败重试入口迁移；不改动登录 WebEngine 主通道与 DPAPI 会话语义。

---

## 1. 背景与目标

当前账号入口在菜单栏「账号」，网络失败的「立即重试」挂在顶部居中 `ErrorBanner` 气泡内。用户要求：

- 顶栏右侧提供可点击的**账号芯片**，点击弹出**下拉框**；
- 「网络请求失败」相关重试做成**独立入口**，放在**账号下拉**中（非整气泡内嵌按钮）；
- 顶部 toast 仍可短暂提示文案，但**不再带重试按钮**。

视觉与交互已在 Visual Companion 中选定：账号位置 = 顶栏右侧（方案 A）；失败重试 = 下拉内（方案 B）；toast = 纯文案短提示（方案 A）。实现路径采用**方案 1：芯片取代菜单栏「账号」**。

---

## 2. 交互设计

### 2.1 账号芯片（顶栏右侧）

- 位置：主工具栏右侧，与 Run / Test 同排（Run/Test 左侧，账号靠右）。
- 文案：
  - 未登录：`账号 · 登录`（或等价短文案，须带 ▾ 暗示可展开）；
  - 已登录：`账号 · {username}`。
- 行为：单击弹出 `QMenu`（下拉），不直接打开登录窗。
- 失败态：网络失败且尚未恢复时，芯片显示**红点**（或等价弱提示）；恢复后清除。

### 2.2 下拉菜单内容

| 条件 | 菜单项 | 行为 |
|------|--------|------|
| 网络失败未恢复 | 顶部：`立即重试`（可带副文案「网络请求失败」） | 触发与现有 `retryRequested` 相同的列表刷新 |
| 未登录 | `登录…` | `loginRequested` → 打开 LoginWidget |
| 已登录 | `退出登录` | `logoutRequested` |

- 登录 / 退出互斥启用（与现 `setSessionStatus` 逻辑一致）。
- 「立即重试」仅在失败态可见；成功刷新或下次非失败结果后隐藏，并清红点。

### 2.3 Toast

- 网络失败（非 Session 过期）：`ErrorBanner` **仅** `showToast("网络请求失败，已展示本地缓存内容")`（或同等文案），**无**「立即重试」按钮、无自动长驻。
- Session 过期：保持现有 toast「登录已过期，请重新登录」；不在账号下拉塞重试（走重新登录）。
- 普通提示（如「请先选择一道题目」）不变。

### 2.4 菜单栏

- **移除**菜单栏独立「账号」菜单，避免双入口。
- 若需快捷键：将 `&L` / `&O` 挂到芯片下拉对应 `QAction`（可选，V0.1 可先不做独立加速键）。

### 2.5 状态栏

- 底部「已登录 / 未登录」可保留作次要状态（本设计不强制移除）；会话权威入口变为顶栏芯片。

---

## 3. 组件与接线

### 3.1 UI

- `MainWindow`：在现有 `QToolBar` 增加账号 `QToolButton`（`PopupMode = InstantPopup` 或 `MenuButtonPopup` + 菜单），`objectName` 建议 `accountToolButton`。
- 菜单项：`loginAction_` / `logoutAction_` 迁到该菜单；新增 `retryNetworkAction_`（或等价）。
- 对外 API 建议：
  - `setSessionStatus(username)`：更新芯片文案 + 登录/退出启用态；
  - `setNetworkErrorActive(bool)`：红点 + 「立即重试」可见性；
  - 信号：`loginRequested` / `logoutRequested` / `networkRetryRequested`（或复用既有命名，与 `ErrorBanner::retryRequested` 解耦后由 Application 统一接 `ProblemService::refreshList`）。

### 3.2 ErrorBanner

- 错误可重试路径不再展示气泡内按钮；`showError` 可改为内部调用纯 toast，或调用方改用 `showToast`。
- 可保留 `retryRequested` 信号一段时间以免破坏测试，但 Application **不再**依赖气泡重试；以账号菜单为准。若无引用则删除重试 UI 与信号（优先精简）。

### 3.3 Application

- `ProblemService::networkFailed`：
  - SessionExpired → toast + 既有过期流；
  - 其他 → toast 文案 + `window.setNetworkErrorActive(true)`；
- 账号 `networkRetryRequested` → `ProblemService::refreshList`；
- 列表刷新成功路径 → `setNetworkErrorActive(false)`。

---

## 4. 视觉约束（对齐瑞士风）

- 芯片：线框次要控件（与 Test 同级），非白实心主 CTA。
- 「立即重试」在菜单内可用主 CTA 样式行（或普通菜单项 + 失败态强调）；不回到气泡内嵌大按钮。
- 红点：语义色 hard / 错误红，直径约 6px，不抢过芯片文字。
- 主题：暗/亮双主题同步 token。

---

## 5. 非目标

- 不改 WebEngine 登录主通道、DPAPI、会话校验。
- 不把账号挪到 PROBLEMS 面板或顶栏左侧。
- 不做系统托盘网络入口（PRD P1）。
- 不在本任务中做整站瑞士风抛光剩余项（Output/Test 等）。

---

## 6. 验收标准

1. 顶栏右侧可见账号芯片；点击弹出下拉。
2. 未登录下拉可「登录…」；已登录可「退出登录」；菜单栏无独立「账号」菜单。
3. 模拟/触发网络失败后：短暂 toast（无重试按钮）+ 芯片红点 + 下拉出现「立即重试」。
4. 点「立即重试」触发题目列表刷新；成功后红点与菜单项消失。
5. Session 过期仍走登录过期提示与重新登录，不出现网络「立即重试」。
6. 现有 LoginWidget / 会话 restore 行为不被破坏；相关单测更新并通过。

---

## 7. 决策记录

| 项 | 选择 |
|----|------|
| 账号位置 | 顶栏右侧（Companion A） |
| 失败重试位置 | 账号下拉（Companion B） |
| Toast | 纯文案短提示，无重试（Companion A） |
| 实现路径 | 芯片取代菜单「账号」（方案 1） |
