# AlgoIDE QML 界面迁移（草案）

**日期：** 2026-08-16  
**状态：** 方向确认，未开工改壳  
**与 ADR-11 关系：** 核心业务仍留在 `algoide_core` 静态库，**不**做成可热卸载的“万物插件”。允许把 **QWidget 壳逐步换成 QML**，以提升视觉与动效上限。

## 1. 结论先说

- **QML 可以使用 Qt 的 Model/View。** 这是官方主路径，不是权宜之计。
- C++ 继续提供 `QAbstractListModel` / `QAbstractTableModel` / `QAbstractItemModel`，QML 用 `ListView` / `TableView` / `TreeView` 绑定。
- 现有 `ProblemListModel`、`CaseListModel`、`TestResultListModel`、`ErrorListModel`、`SubmitListModel` **应当保留**，补齐 `roleNames()`（QByteArray 角色名），QML 侧写 `model.title`、`model.difficulty` 即可。
- Delegate 从 C++ `QStyledItemDelegate` 迁到 QML `delegate: Item { ... }`，这才是“精美 UI”的来源，而不是换一套数据层。

```text
Sqlite / Service（C++）
        ↓
QAbstractItemModel（C++，已有 MVD）
        ↓
QML View + Delegate（布局、动画、主题）
```

WebEngine 登录页：继续用 `QWebEngineView`（或 QML `WebEngineView`），不必为登录重写协议。

## 2. 不做什么

- 不把 Compiler / Problem / Submission 拆成随机卸载的插件（安全与复杂度，见 TDD 15.5）。
- 不在一次 PR 里扔掉全部 QWidget（登录、分栏、插件编辑器会同时炸）。
- 编辑器第一期可仍用 `QPlainTextEdit` 经 `QWidget` 嵌入 QML（`QQuickWidget` 反过来，或 QML 里 `QQuickWidget`/`Widget` 桥）。代码编辑对 QML `TextEdit` 的行号/补全/高亮成本很高，**不要**为了“纯 QML”先重写编辑器。

## 3. 推荐迁移顺序（仍插件化“能力”而不是“核心”）

1. **主题与壳**：QML `ApplicationWindow` + 现有 C++ 服务注入 `rootContext`  
2. **题目列表 / 详情**：最吃视觉的两块，模型已是 MVD  
3. **底栏 Output/Test/Submit/Log**：同样绑现有 model  
4. **设置 / 关于**：纯表单，适合 QML  
5. **编辑器**：最后；保持 C++ 视图 + 现有 editor 插件 DLL  

编辑器高亮/补全继续走现在的 Qt Plugin，这就是“部分功能插件化”。

## 4. 技术要点

- 工程：`find_package(Qt6 COMPONENTS Quick Qml QuickControls2)`；`qt_add_qml_module`  
- 线程：模型仍只在 UI 线程改；后台服务经信号 `QueuedConnection` 回填（与现在 Application 组合根相同）  
- 主题：QML 用 `Qt.labs.settings` 或继续 `SettingsService`，暴露 `palette` 单例  
- 混合期：`QQuickWidget` 嵌进现有 `MainWindow` 做单面板试点（详情页），验证 MVD 绑定后再扩

## 5. 验收（试点阶段即可）

- 题目列表滚动、筛选、中文标题与 ✅ 与现网一致  
- 点击题目仍走 `ProblemService`，不在 QML 里发 HTTP  
- 切换深浅色 QML 与编辑器插件配色同步  
