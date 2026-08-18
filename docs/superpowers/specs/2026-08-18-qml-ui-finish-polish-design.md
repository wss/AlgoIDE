# QML UI 收尾换壳与控件质感

**日期：** 2026-08-18  
**状态：** 已落地  
**前置：** ADR-11；`docs/superpowers/specs/2026-08-16-qml-ui-migration-design.md`（P0～P3 关于已落地）

## 1. 目标

1. 将**剩余 View 壳**尽量换成 QML（编辑器、登录 WebEngine **不换**）。
2. 在**不改主题色板**前提下，用统一 QML 控件提升按钮等交互质感（圆角、悬停/按压、轻度过渡）。

## 2. 不做

- 不用 QML 重做代码编辑器（继续 `QPlainTextEdit` + 插件）。
- 不重写登录协议 / WebEngine。
- 不改 `theme_palette` / QSS 色板语义；不换品牌色。
- 本阶段**不**把主菜单 / 工具栏改成 QML 顶栏（仍原生 `QMenuBar`；可轻度 QSS）。
- 不把 Compiler / Problem / Submission 拆成热卸载插件。

## 3. 范围内清单

| 批次 | 内容 | 说明 |
|------|------|------|
| **①** | 共享控件皮肤 | `qml/controls/`：`AlgoButton`、`AlgoCheckBox`、`AlgoSpinBox`、`AlgoRadio`、`AlgoTextField` 等；绑定 `QmlTheme`；hover/press 过渡 |
| **②** | 设置对话框 + 列表筛选条 | `SettingsDialog` → QML 表单；`ProblemsPanel` 筛选条（题号/难度）进 QML |
| **③** | 调试面板 | `DebugPanel` View 换壳；调试 Service / GDB 仍 C++ |
| **④** | 面板内剩余按钮 + 状态栏 | Test/Submit/Output/Log/About 等仍留的 QWidget 按钮/勾选迁入对应 QML；`StatusBar` → QML |

## 4. 架构

```text
QmlTheme（已有色板）
    ↓
qml/controls/*（统一质感）
    ↓
各 *Pane.qml / Settings.qml / DebugPane.qml / StatusBar.qml
    ↑
C++ Bridge / Model（SettingsService、DebuggerService、Filter…）
```

- 仍只换 View；Service / Model 保持 C++。
- 嵌套方式对齐既有：`QQuickWidget` + `setContextProperty` + 析构 `setSource({})`。
- 主窗口壳（`QSplitter` / 底栏 `QTabWidget`）本阶段可保留；优先换其**内容**与状态栏。

## 5. 质感规范（①）

- 圆角：按钮约 4～6px；输入框约 4px。
- 状态：normal / hover / pressed / disabled；颜色取自 `theme.bg*` / `text*` / `lineAccent`；主按钮可用 `lineAccent` 描边或轻填充。
- 过渡：`Behavior on color` / `opacity`，时长约 80～120ms；不做花哨布局动画。
- 滚动条：沿用 Basic + 现有 scroll token。

## 6. 验收

- 设置：保存后仍经 `settingsSaved` 重载运行时值；主题/超时等行为不变。
- 筛选：题号/难度筛选与列表现有逻辑一致。
- 调试：断点/单步/变量展示通路不变，仅 UI 壳变化。
- 测试/提交等：按钮操作仍发原信号。
- 状态栏：光标行列、Ready、工具链名等仍更新。
- 深浅色切换后所有新 QML 立刻跟随 `QmlTheme.refresh()`。
- 退出无 QML TypeError。

## 7. 风险与顺序

- 调试面板交互重 → ③ 单独验收。
- 设置 SpinBox 等在 QML 中需仔细对齐范围/后缀。
- 建议严格按 ①→②→③→④ 合并进主干，每批可编译可点测。

## 8. 与既有迁移文档关系

本规格是 P0～P3 之后的**收尾批次**；完成后更新 `2026-08-16-qml-ui-migration-design.md` 状态表。
