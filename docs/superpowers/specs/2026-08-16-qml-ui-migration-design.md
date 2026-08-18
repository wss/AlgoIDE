# AlgoIDE QML 界面迁移

**日期：** 2026-08-16（修订 2026-08-18）  
**状态：** 已确认；P0～P3 与收尾换壳（设置/调试/筛选/状态栏/面板按钮 + 控件质感）已落地  
**与 ADR-11 关系：** 核心业务留在 `algoide_core` 静态库，**禁止**热卸载式「万物插件」。**允许**用 QML **逐步替换 View/Delegate 壳**；C++ `QAbstractItemModel`（MVD）与 Service 保持不变。编辑器与登录 WebEngine **不换**；主菜单/工具栏仍原生。

## 1. 结论

- QML 只替换前端展示层；业务与数据仍在 C++。
- Model 继续 `QAbstractListModel` / Proxy；QML 用 `roleNames()` 绑定（如 `model.translatedTitle`、`model.status`）。
- Delegate 迁到 QML `delegate:`，不重写数据层。

```text
Sqlite / Service（C++）
        ↓
QAbstractItemModel（C++，已有 MVD）
        ↓
QML View + Delegate（逐步替换 QWidget View）
```

WebEngine 登录：继续 `QWebEngineView`，不重写登录协议。  
编辑器：继续 `QPlainTextEdit` + editor 插件；**最后**再考虑嵌入策略。

## 2. 不做什么

- 不把 Compiler / Problem / Submission 拆成可随机卸载插件。
- 不一次性扔掉全部 QWidget。
- 不用 QML `TextEdit` 重做代码编辑器。

## 3. 迁移顺序

1. **P0** 题目列表：`QQuickWidget` 嵌进 `ProblemsPanel`，绑 `ProblemFilterModel` ✅
2. **P1** 题目详情：`QQuickWidget` + `ProblemDetailModel` + `ProblemDetail.qml` ✅
3. **P2** 底栏 Output/Test/Submit/Log
   - **P2a** Output / Log 只读换壳 ✅
   - **P2b** Test / Submit（按钮/勾选/编辑对话框仍 QWidget；列表与只读详情 QML） ✅
4. **P3** 关于对话框 QML ✅
5. **收尾** 设置 / 调试 / 筛选条 / 状态栏 / 面板按钮 QML + 共享控件质感 ✅（见 `2026-08-18-qml-ui-finish-polish-design.md`）
6. **明确不换** 编辑器、登录 WebEngine、主菜单/工具栏（原生）；用例编辑对话框 / 颜色选择器仍用系统对话框
7. **可选** 主窗口 Splitter/底栏 Tab 外壳、输出区「自定义输入」TextArea 再迁 QML
8. **换壳后债（2026-08-19）** 优先收敛主题契约与启用态，暂不扩换壳：见 `2026-08-19-qml-ui-tech-debt-convergence.md`

## 4. 技术要点

- `find_package(Qt6 … Quick Qml QuickControls2 QuickWidgets)`；`qt_add_qml_module`（URI `AlgoIDE`）
- 模型只在 UI 线程改；服务经信号回填
- `QmlTheme` 暴露与 `theme_palette.h` 对齐的色板；切主题时 `refresh()`
- 选题：QML → `ProblemListBridge::select(titleSlug)` → 现有 `problemSelected` 信号 → Application

## 5. P0 验收

- 列表滚动、筛选、中文标题与 ✅ 与现网一致
- 点击题目仍走 `ProblemService`，QML 不发 HTTP
- 深浅色切换时 QML 列表配色更新

## 6. P1 验收

- 选题后标题（中文优先）、难度色、题面 HTML、示例输入/输出、C++ 模板可见
- 空态文案保留；`showDetail` / `showEmpty` API 不变
- 深浅色切换时详情配色更新（与列表同帧刷新）

## 7. P2a 验收

- 运行/编译文案、进行中状态、调试 stdout 追加仍走现有 `OutputPanel` API
- 自定义输入仍为 QWidget；编译错误点击仍发 `errorClicked`
- 日志 tail、ERROR/WARN 着色、跟随滚动、清空显示
- 深浅色切换时 Output/Log QML 配色更新；退出前卸 QML
- Test / Submit / Debug 不在本阶段

## 8. P2b 验收

- 测试：总结文案、用例列表色点、详情输入/期望/实际仍正确；CRUD 按钮与 `CaseEditDialog` 仍为 QWidget，信号不变
- 提交：提交按钮与「提交前本地测试」勾选仍为 QWidget；状态文案、错误条、判题详情、历史点击仍可用
- 深浅色切换时 Test/Submit QML 配色更新；退出前卸 QML
- Debug / 登录 / 编辑器 / Service 不在本阶段

## 9. P3 验收（关于）

- 帮助 → 关于：版本号与简介/许可证/Qt 说明与原 QMessageBox 文案等价
- 深浅色切换后（或当前主题下打开）QML 配色正确；关闭前卸 QML
- 设置对话框本阶段仍为 QWidget
