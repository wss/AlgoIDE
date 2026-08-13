# 顶栏账号芯片与网络失败重试 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 顶栏右侧账号芯片 + 下拉（登录/退出/立即重试），网络失败 toast 无重试按钮，重试入口迁到账号下拉。

**Architecture:** `MainWindow` 工具栏增加 `accountToolButton`（InstantPopup + QMenu），移除菜单栏「账号」；`setNetworkErrorActive(bool)` 控制红点与「立即重试」；`Application` 将 `networkFailed` / `networkRetryRequested` / `listReady` 接到芯片与 toast；`ErrorBanner` 去掉重试 UI；`ProblemService` 在缓存兜底时仍发 `networkFailed`，以便 toast 与红点出现。

**Tech Stack:** Qt 6 Widgets（QToolBar / QToolButton / QMenu）、现有 theme.qss、GoogleTest（可选轻量）。

---

## 文件映射

| 文件 | 职责 |
|------|------|
| `src/ui/main_window.h/.cpp` | 账号芯片、下拉、会话/网络失败态 API、信号 |
| `src/ui/error_banner.h/.cpp` | 去掉重试按钮与 `retryRequested` |
| `src/app/application.cpp` | 接线：toast、setNetworkErrorActive、retry → refreshList |
| `src/core/problem_service.cpp` | 列表缓存兜底后仍 `emit networkFailed` |
| `src/resources/theme.qss` / `theme_light.qss` | `#accountToolButton` 线框样式 |
| `tests/unit/test_error_banner.cpp`（若无则跳过） | 无重试按钮行为 |

---

### Task 1: MainWindow 账号芯片与 API

**Files:**
- Modify: `src/ui/main_window.h`
- Modify: `src/ui/main_window.cpp`

- [ ] **Step 1: 更新头文件**

在 `main_window.h`：

- 前置声明 `class QToolButton;`
- 增加 `void setNetworkErrorActive(bool active);`
- 信号增加 `void networkRetryRequested();`
- 成员：`QToolButton* accountButton_`、`QAction* retryNetworkAction_`（保留 `loginAction_` / `logoutAction_`）

- [ ] **Step 2: 工具栏账号芯片替换菜单「账号」**

在 `buildUi()` 中：

1. Run/Test 之后加 Expanding spacer，再加 `accountButton_`：
   - `objectName` = `accountToolButton`
   - `setPopupMode(QToolButton::InstantPopup)`
   - `setToolButtonStyle(Qt::ToolButtonTextOnly)`
2. `QMenu* accountMenu = new QMenu(accountButton_)`
3. `retryNetworkAction_ = accountMenu->addAction(tr("立即重试"))`，默认 `setVisible(false)`
4. `loginAction_` / `logoutAction_` 加入该菜单；`logoutAction_` 默认 disabled
5. `accountButton_->setMenu(accountMenu)`；初始文案 `tr("账号 · 登录")`
6. **删除** `menuBar()->addMenu(tr("账号(&A)"))` 整段
7. 连接：login/logout 信号不变；`retryNetworkAction_` → `emit networkRetryRequested()`
8. 菜单 `aboutToShow` 仍走 `refreshMenus`（新 menu 需纳入 `findChildren`——在创建 menu 之后再绑 aboutToShow，或对 `accountMenu` 单独 connect）

- [ ] **Step 3: 实现 setSessionStatus / setNetworkErrorActive**

```cpp
void MainWindow::setSessionStatus(const QString& username) {
  statusBar_->setSessionStatus(username);
  loginAction_->setEnabled(username.isEmpty());
  logoutAction_->setEnabled(!username.isEmpty());
  if (username.isEmpty())
    accountButton_->setText(tr("账号 · 登录"));
  else
    accountButton_->setText(tr("账号 · %1").arg(username));
}

void MainWindow::setNetworkErrorActive(bool active) {
  retryNetworkAction_->setVisible(active);
  accountButton_->setProperty("networkError", active);
  accountButton_->style()->unpolish(accountButton_);
  accountButton_->style()->polish(accountButton_);
  // 红点：有失败时在文案后加 " ●"（颜色由 QSS 边框/色强化），或 setIcon 红点 pixmap
}
```

红点实现：失败时 `setIcon` 为 8×8 红色圆；清除时 `setIcon(QIcon())`。需 `#include <QPainter>` / `QPixmap`。

- [ ] **Step 4: 编译 algoide_ui**

---

### Task 2: ErrorBanner 去掉重试

**Files:**
- Modify: `src/ui/error_banner.h`
- Modify: `src/ui/error_banner.cpp`

- [ ] **Step 1: 删除 `retryRequested` 信号、`retryButton_`、`showError` 可改为转发 `showToast`**

保留 `showError` 作为 `showToast` 别名以免大范围改调用方，或让 `showError` 内部 `present(..., false, ...)`。删除重试按钮控件与相关布局加宽逻辑。关闭按钮：普通 toast 可不显示关闭；与现 `withRetry` 逻辑对齐为仅消息 + 自动消失。

- [ ] **Step 2: 编译**

---

### Task 3: ProblemService 缓存兜底仍报网络失败

**Files:**
- Modify: `src/core/problem_service.cpp`

- [ ] **Step 1: 在 `fetchListInternal` 的 finished 回调中**

当 `page.problems.isEmpty()` 且缓存列表非空时：

```cpp
emit listReady(ProblemListPage{0, problems});
emit networkFailed(static_cast<int>(err::Code::Network));
return;
```

（先 `listReady` 再 `networkFailed`，配合 Application：listReady 清红点、networkFailed 再点亮。）

在线成功 `putList` + `listReady` 路径不发 `networkFailed`。

- [ ] **Step 2: 若有 problem_service 单测则跑通**

---

### Task 4: Application 接线

**Files:**
- Modify: `src/app/application.cpp`

- [ ] **Step 1: 替换错误横幅接线**

```cpp
QObject::connect(&problemService, &alg::ProblemService::networkFailed, &app,
                 [&window](int errorCode) {
                   if (errorCode == static_cast<int>(alg::err::Code::SessionExpired)) {
                     window.errorBanner()->showToast(MainWindow::tr("登录已过期，请重新登录"));
                     return;
                   }
                   window.errorBanner()->showToast(
                       MainWindow::tr("网络请求失败，已展示本地缓存内容"));
                   window.setNetworkErrorActive(true);
                 });
QObject::connect(&window, &MainWindow::networkRetryRequested, &problemService,
                 &alg::ProblemService::refreshList);
QObject::connect(&problemService, &alg::ProblemService::listReady, &window,
                 [&window](const alg::ProblemListPage&) {
                   window.setNetworkErrorActive(false);
                 });
```

注意：若已有 `listReady` 连接，合并到同一 lambda 或额外 connect（Qt 允许多槽）。检查现有 `listReady` 连接，**追加** `setNetworkErrorActive(false)`，不要拆掉刷列表 UI。

因「先 listReady 再 networkFailed」，顺序保证缓存兜底时最终仍为 active=true。

SessionExpired 不调用 `setNetworkErrorActive(true)`。

- [ ] **Step 2: 删除对 `ErrorBanner::retryRequested` 的 connect**

---

### Task 5: 主题 QSS

**Files:**
- Modify: `src/resources/theme.qss`
- Modify: `src/resources/theme_light.qss`

- [ ] **Step 1: 增加账号芯片样式（线框，非 primary）**

Dark 示例：

```css
QToolButton#accountToolButton {
    border: 1px solid #333333;
    color: #A8A8A4;
    padding: 5px 12px;
}
QToolButton#accountToolButton:hover {
    border-color: #F2F2F0;
    color: #F2F2EE;
}
QToolButton#accountToolButton[networkError="true"] {
    border-color: #F85149;
}
```

Light 对称：边框/文字用 light token。

---

### Task 6: 构建与验证

- [ ] **Step 1: MSVC 构建 + 相关测试**

```powershell
cmd /c "call `"E:\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat`" && cmake --build build && set `"PATH=E:/CPPLibs/Qt/6.8.2/msvc2022_64/bin;%PATH%`" && ctest --test-dir build --output-on-failure -R `"LoginWidget|Problem`""
```

- [ ] **Step 2: 手工验收清单（对照 spec §6）**

1. 顶栏右侧账号芯片，点击出下拉  
2. 无菜单栏「账号」  
3. 网络失败：toast 无按钮 + 红点 + 下拉「立即重试」  
4. 重试成功：红点与菜单项消失  
5. Session 过期无「立即重试」  

- [ ] **Step 3: 提交（仅当用户要求时）**

---

## Spec 覆盖自检

| Spec 项 | Task |
|---------|------|
| 顶栏右侧芯片 + 下拉 | 1 |
| 登录/退出在下拉，去菜单栏账号 | 1 |
| 立即重试在下拉 + 红点 | 1, 4 |
| Toast 无重试 | 2, 4 |
| Session 过期不走网络重试 | 4 |
| 刷新成功清失败态 | 3, 4 |
| 瑞士风线框芯片 | 5 |
