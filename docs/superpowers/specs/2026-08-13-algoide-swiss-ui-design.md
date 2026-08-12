# AlgoIDE 瑞士风 IDE 界面设计规格

**日期：** 2026-08-13  
**状态：** 已落地 UI 主题层（2026-08-13）  
**范围：** V0.1 主界面视觉焕新（Qt 6 Widgets 可落地）  
**依据：** PRD 第 20 章、TDD 第 7 章；头脑风暴会话定案

---

## 1. 目标与非目标

### 1.1 目标

- 在 **不改变 PRD 20.1 信息架构** 的前提下，将主界面升级为 **现代化瑞士风极简 IDE** 观感。
- 风格可映射到现有 `MainWindow` / `ProblemsPanel` / `CodeEditorView` / `ProblemDetailPanel` / `OutputPanel` / `TestPanel` / `LoginWidget` / `ToolchainOverlay` / `ErrorBanner` / `StatusBar`。
- 交付 **深色默认 + 浅色对称** 两套主题 token，便于 QSS / `theme_palette` 实现。

### 1.2 非目标

- 不重做布局信息架构（不改为编辑器优先隐藏底栏、不引入活动栏大改版）。
- 不在本规格中实现代码；实现需另开 implementation plan。
- 不引入 QML；保持 Qt Widgets。
- V0.1 不含完整 Debugger 面板视觉（底栏预留标签位即可，与 PRD 一致）。

---

## 2. 定案摘要

| 项 | 选择 |
|---|---|
| 范围 | 视觉焕新；PRD 三栏 + 底栏不变 |
| 方案 | **结构瑞士风**（非纯 QSS 重绘、非编辑器优先） |
| 主题 | 双主题；**深色默认** |
| 主 CTA 实心色 | **白 / 墨对调**（深色主题白实心；浅色主题近墨实心） |
| 线型强调 | 冰蓝 `#4FC3F7`（Dark）/ `#1A8FD6`（Light），用于选中条等 |
| 密度 | 均衡 IDE |

Companion 原型路径（本地会话）：`.superpowers/brainstorm/*/content/design-*.html`

---

## 3. 信息架构（与 PRD 对齐）

```text
┌─────────────────────────────────────────────────────────────┐
│ ALGOIDE │ 菜单 │ … │ C++17 │ Run │ Test │ Submit │ 账号     │
├──────────────┬──────────────────────────┬───────────────────┤
│ PROBLEMS     │ EDITOR                   │ PROBLEM           │
│ 搜索/筛选     │ solution.cpp             │ 题干/示例/标签     │
│ 题目列表      │ 代码编辑区                │                   │
├──────────────┴──────────────────────────┴───────────────────┤
│ Output │ Test │ Submit │ Log                                │
├─────────────────────────────────────────────────────────────┤
│ Ready · 网络 …                          Ln,Col · C++17/MinGW│
└─────────────────────────────────────────────────────────────┘
```

- 可选：菜单下、三栏上放置非模态 `ErrorBanner`（会话过期 / 网络失败）。
- 工具链不可用时：`ToolchainOverlay` 全屏 dim，不销毁工作区。

---

## 4. 视觉语言（结构瑞士风）

### 4.1 原则

1. **硬边**：圆角 0；无大阴影卡片。
2. **发丝分割**：1px `bg3` 边框区分面板，不用厚重色块堆叠。
3. **字距小标题**：`PROBLEMS` / `PROBLEM` / `EDITOR` / `TOOLCHAIN` 等，10px + letter-spacing ≈ 0.12–0.14em，颜色 `text2`。
4. **选中指示**：列表项左侧 2px 线（`lineAccent`）；背景仅轻微抬升（`bg2`/`bg1` 差一级）。
5. **按钮层级**：
   - Primary：`solid` 实心 + `solidInk` 字（仅主操作，如 Run、重新检测、打开登录页）。
   - Secondary：1px 描边 + `text0`/`text1` 字（Test、Submit、取消等）。
   - Danger 入口：红描边或红点，**不用大红实心块**抢主 CTA。
6. **语义色隔离**：绿 / 琥珀 / 红只用于难度与 Pass/Fail/错误，不充当品牌主色。

### 4.2 字体与间距

| 角色 | 建议 | 说明 |
|---|---|---|
| UI | Segoe UI，回退微软雅黑 | 菜单/面板/按钮 |
| 代码 | Cascadia Mono / Consolas | 编辑器与等宽输出 |
| UI 字号 | 12–13px 正文；10px 小标题；11px 状态栏 | |
| 代码字号 | 12–13px，行高 ≈ 1.55 | |
| 内边距 | 面板 10–12px | 均衡密度 |
| 顶栏 | 单行：品牌 + 菜单 + 主操作 | 不做成双层厚工具条 |

---

## 5. 设计令牌

实现时同步维护 `theme.qss` 与 `src/ui/theme_palette.h`（现有约定不变）。

| Token | Dark（默认） | Light | 用途 |
|---|---|---|---|
| `bg0` | `#0F0F0F` | `#F4F4F2` | 窗口底 |
| `bg1` | `#141414` | `#FAFAF8` | 侧栏 / 面板 |
| `bg2` | `#1A1A1A` | `#FFFFFF` | 编辑器 / 输入 / 选中浅底 |
| `bg3` | `#262626` | `#D8D8D4` | 发丝边框 / 分割 |
| `text0` | `#F2F2EE` | `#1A1A1A` | 主文本 |
| `text1` | `#A8A8A4` | `#5A5A54` | 次文本 |
| `text2` | `#6E6E6A` | `#8A8A84` | 弱化 / 小标题 |
| `solid` | `#F2F2F0` | `#1A1A1A` | 主 CTA 实心 |
| `solidInk` | `#0A0A0A` | `#FAFAF8` | 主 CTA 文字 |
| `lineAccent` | `#4FC3F7` | `#1A8FD6` | 选中条等线型强调 |
| `easy` | `#3FB950` | 同色相可略深 | 难度 Easy / PASS |
| `medium` | `#E3B341` | 同色相可略深 | 难度 Medium / 网络警告 |
| `hard` | `#F85149` | 同色相可略深 | 难度 Hard / FAIL / 错误 |
| `overlayDim` | `rgba(12,12,12,0.82)` | `rgba(244,244,242,0.82)` | Toolchain 遮罩 |

**相对当前仓库的刻意变更：**

- 主强调实心由冰蓝改为 **白/墨 `solid`**（用户定案）。
- 冰蓝降级为 **`lineAccent`**，不再作为 Run 等实心填充。
- 深色底板由偏 VS Code 灰（`#1E1E1E` 系）收束为更冷、更近黑的瑞士风阶（`#0F0F0F` / `#141414`），浅色对称提供纸感冷灰而非暖奶油底。

---

## 6. 屏幕与状态规格

### 6.1 主工作台

- **Problems**：搜索框；难度筛选 chip（激活态白/墨描边或细线）；列表行 = 题号 + 难度色点 + 标题；当前项左 `lineAccent` 条。
- **Editor**：文件名条 + 未保存圆点（可用 `solid`）；行号 `text2`；当前行背景 `bg2` 级微差。
- **Problem**：标题、难度字标（语义色）、标签、题干、EXAMPLE 等宽块。
- **底栏**：Tab 激活 = `text0` + `solid` 发丝下划线；Test 失败行左硬红条 + Expected/Actual 对比。
- **状态栏**：Ready 绿点；网络文案；Ln/Col；UTF-8；C++17 · MinGW。

### 6.2 登录与会话（LoginWidget 五态）

| 状态 | 顶栏账号入口 | 行为 |
|---|---|---|
| 未登录 | 白/墨描边「登录」 | 打开 LoginWidget |
| 登录中 | 弱化「登录中…」 | 等待 WebEngine |
| 已登录 | 绿点 +「账号 · {user}」 | 可打开面板登出 |
| 会话失效 | 红描边「重新登录」 | 横幅 + 自动打开登录 |
| 网络错误 | 红描边「重新登录」/重试 | 内联错误 + 可 retry |

**LoginWidget：** 瑞士外框（ACCOUNT 小标题 + 标题 + 说明）+ 中央 `QWebEngineView` 官方登录页 + 底栏状态与「打开登录页」白实心主按钮。应用不接触密码。

**ErrorBanner：**

- 会话过期：暗红底、红点、说明「本地代码已自动保存」、白实心「重新登录」。
- 网络失败：暗琥珀底、琥珀点、「立即重试」描边按钮；状态栏网络态同步变灰/警告。

### 6.3 ToolchainOverlay

- 全屏 `overlayDim`；居中面板（无圆角、发丝边）。
- 展示错误码（如 `0xE003 · ToolchainBroken`）与简述。
- 主按钮「重新检测」=`solid`；次按钮「打开诊断日志」=描边。

### 6.4 空态与错误列表

- **空列表 / 未选题**：短标题 + 一行说明 + 至多一个描边操作；无插画堆砌。
- **离线有缓存**：列表顶一条琥珀提示条「离线模式 · 显示本地缓存」。
- **编译错误（Output）**：左 ErrorList（硬红选中条）/ 右 RAW；点击跳转编辑器行（PRD）。

---

## 7. Qt 落地映射

| UI 区域 | 建议控件 | 样式手段 |
|---|---|---|
| 顶栏品牌+操作 | `QMenuBar` + 右侧 `QToolBar`/`QWidget` 工具区 | QSS；主按钮 objectName 区分 primary |
| 三栏 | 水平 `QSplitter` | handle 发丝化 |
| 底栏 | `QTabWidget` + 内容页 | tab 下划线用 QSS 或自绘 |
| 题目列表 | `QListView` + `ProblemItemDelegate` | Delegate 绘色点与左指示条 |
| 编辑器 | `CodeEditorView`（QPlainTextEdit / 后续 QScintilla） | 调色板对接 token |
| 登录 | `LoginWidget` + `QWebEngineView` | 外框 QSS；内容为网页 |
| 横幅 | `ErrorBanner`（`QFrame`） | 插在菜单下 |
| 遮罩 | `ToolchainOverlay` | 上层 widget + 半透明 |

快捷键保持 PRD 20.2：F6 Run、F7 Test、Ctrl+Enter Submit、Ctrl+S、Ctrl+F/H、Ctrl+Tab 切底栏。

---

## 8. 验收对照（设计层）

- [ ] 深色默认启动观感符合本规格截图式结构瑞士风。
- [ ] 浅色主题切换后结构不变、token 对称、主 CTA 为近墨实心。
- [ ] Run 等主 CTA 不为冰蓝实心；冰蓝仅线型强调。
- [ ] 难度与 Pass/Fail 语义色不用于品牌主按钮。
- [ ] 登录五态、过期横幅、Toolchain 遮罩、空态均有对应视觉且无圆角大卡片。
- [ ] 布局仍满足 PRD 20.1 / TDD 7.1 分区与功能入口可发现性。

---

## 9. 后续

用户审阅本规格通过后：

1. 使用 writing-plans 产出实现计划（QSS / `theme_palette` / Delegate / 顶栏结构调整等任务拆分）。
2. 实现阶段再改代码；本文件只约束视觉与交互骨架。

---

## 修订记录

| 版本 | 日期 | 说明 |
|---|---|---|
| 0.1 | 2026-08-13 | 初稿：头脑风暴定案写入 |
