# QML 换壳后技术债收敛

**日期：** 2026-08-19  
**状态：** 本轮已落地（代码 + 审计）；R1–R2 已通过真实窗口自动输入与截图复核，R3–R6 保留人工手测

**决策：** 先收敛技术债，**暂不**新开主菜单/工具栏/编辑器 QML 换壳（见 ADR-11 / 迁移规格「明确不换」）。

## 1. 边界（钉死，避免再扩战线）

| 类别 | 内容 |
|------|------|
| **已换 QML** | 题库、详情、输出、日志、测试、提交、调试、设置、关于、状态栏；共享 `Algo*` |
| **不换（原生）** | 主菜单 `QMenuBar`/`QMenu`、工具栏 `QToolBar`、编辑器 `QPlainTextEdit`、登录 WebEngine、`FindBar`/`CompletionPopup`/`ErrorBanner`/`ToolchainOverlay`、`CaseEditDialog`、`QColorDialog`、主窗口 Splitter/底栏 Tab 条 |
| **皮肤手段** | 原生控件靠 `theme.qss` / `theme_light.qss`；QML 靠上下文 `theme`（`QmlTheme`）+ `uiTheme:` 传入共享控件。2026-12-15 起，QML `Squircle` 与原生 `Smooth*` 控件共享 `smoothRectanglePath()`，圆角采用 Figma 风格曲率渐入近似；原生文字、输入、菜单动作与快捷键仍由原控件负责 |

## 2. 收敛清单（推荐项）

### A. 主题契约

- [x] A1 共享控件属性名一律 `uiTheme`；调用处 `uiTheme: theme`（禁止 `theme: theme`）
- [x] A2 凡 `QQuickWidget`：加载与 `refreshTheme()` 走 `applyQmlThemeToQuickWidget`（已审计全部面板）
- [x] A3 `QmlTheme::refresh()` 重算缓存色并 bump `revision`；契约注释写在 `qml_theme_apply.h` / `AlgoButton.qml`
- [x] A4 工具栏 spacer `#toolBarSpacer` 透明（此前已修，本轮确认保留）

### B. 交互启用态

- [x] B1 运行/测试/编译：选题且非忙
- [x] B2 提交：选题 + 已登录 + 非忙（`SubmissionService::stateChanged` → `setStatusBusy`）
- [x] B3 调试菜单与调试面板规则对齐（Idle / Starting|Running / Stopped）
- [x] B4 无 gdb：全部调试相关禁用
- [x] B5 撤销/重做跟编辑器 `undoAvailable`/`redoAvailable`（无选题时强制灰）
- [x] B6 保存/查找/替换：有选题时可点

### C. 文档与回归

- [x] C1 本文档边界表 + 回归检查表；迁移规格 §3 增加指向本文件
- [x] C2 本轮**不做**：整窗 QML、菜单改 QML、编辑器重写

### D. 轻量清理

- [x] D1 全库检索无 `theme: theme` / Algo* 的 `property var theme`
- [x] D2 构建 `algoide` 通过

## 3. 回归检查表（手测）

| # | 步骤 | 期望 | 验证结果 |
|---|------|------|------|
| R1 | 深色 → 浅色 → 深色 | 题库搜索/下拉/刷新跟主题；无 Binding loop 日志 | ✅ 真实窗口自动输入＋截图复核 |
| R2 | 浅色看工具栏 | 无中间灰条；四按钮同系 pill | ✅ 真实窗口截图复核 |
| R3 | 未选题 | 运行/测试/编译/提交/调试/打开工作区/保存/查找灰 | 自动化通过；未人工手测 |
| R4 | 选题未登录 | 提交灰；运行等可用 | 自动化通过；未人工手测 |
| R5 | 调试 Idle / 断点暂停 / 运行中 | 菜单单步等与面板按钮一致 | 自动化通过；未人工手测 |
| R6 | 编辑后撤销 | 有历史可撤销，清空后灰 | 自动化通过；未人工手测 |

**2026-12-18 RC-4 本机复核：** R3–R6 的动作启用态、调试状态和撤销/重做已由 `tests/unit/test_main_window.cpp` 覆盖；主题刷新与 QML 共享控件另有自动化契约测试。`tests/unit/test_smooth_ui.cpp` 进一步覆盖共享曲率路径、QML 按钮键盘/主题切换、原生按钮/输入/菜单状态、补全键盘转发与外框遮罩。Release 五轮真实窗口检查均正常退出；首轮通过真实鼠标输入执行深色 → 浅色 → 深色，平均亮度为 21 → 246 → 20，截图确认 R1/R2，日志无 Binding loop 或 ReferenceError。R3–R6 不冒充完整人工手测，仍保留上述边界。

## 4. 何时再谈「继续换 QML」

R1–R6 稳定、且有明确产品痛点时，另开 ADR：仅评估**骨架**（菜单/工具栏），编辑器与登录仍不换。
