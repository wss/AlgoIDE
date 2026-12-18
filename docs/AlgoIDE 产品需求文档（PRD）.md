# AlgoIDE 产品需求文档（PRD）

**文档版本：** V1.18（正式版）
**项目名称：** AlgoIDE  
**产品类型：** Native Windows Algorithm IDE  
**产品阶段：** V0.1 / MVP 正式版  
**目标平台：** Windows 10 / 11（x64）  
**主要开发语言：** C++20  
**GUI：** Qt 6 Widgets 首帧 + 辅助面板按需 QML（View/Delegate；Model/Service 仍为 C++）
**项目性质：** 开源项目 / 个人技术作品 / 面试 Demo  
**文档状态：** 已评审定稿（V1.18：首帧原生化与 RC-6 性能验收收口）

---

# 0. 文档说明

## 0.1 文档目的与读者

本文档是 AlgoIDE V0.1 的正式产品需求文档（PRD），用于统一产品范围、需求优先级、技术决策与验收口径，供产品、开发、测试及面试评审阅读。

## 0.2 修订记录

| 版本 | 日期 | 修订说明 | 作者 |
|---|---|---|---|
| V1.18（正式版） | 2026-12-18 | RC-6：首帧题库、题面详情、输出区和状态栏迁移为原生 Widgets，Test／Submit／Log／Debug／About／Settings 保留按需 QML；状态栏长用户名按宽度省略并保留完整提示。Debug／Release 各 347 项／59 套件，均 341 通过、6 个既有工具链条件测试跳过；安装组件、插件、PDF 排除和 WebEngine 依赖检查通过。AC-08 原口径五轮冷启动 753～945 ms、首帧空闲工作集 136.1～141.3 MB，均正常退出且未加载 WebEngine，本机性能验收通过 | wss |
| V1.17（正式版） | 2026-12-18 | RC-5：登录 WebEngine 拆分为首次登录时加载的独立插件，主程序不再直接依赖浏览器 DLL；题库状态无变化时跳过事务、整表通知和模型重置，隐藏底栏按需创建 QML 渲染资源，部署排除 PDF 组件。GitHub Actions 补齐固定依赖、安装冒烟和增量格式检查；Debug／Release 各 346 项测试通过。AC-08 五轮冷启动达标，但 241.4～242.5 MB 空闲内存仍未达到 200 MB，保留独立渲染架构优化项 | wss |
| V1.16（正式版） | 2026-12-18 | 共享 QML 控件补齐按压、悬停、选中与页面切换的低干扰动画，尊重 Windows 减少动画设置；修复原生菜单标题注册顺序。运行与调试子进程按当前工具链前置 DLL 搜索目录，不修改父进程或系统 PATH，修复无外部 MinGW 环境下的运行失败；回填 RC-4 本机验收边界，AC-08 冷启动达标、空闲内存目标仍未达成 | wss |
| V1.15（正式版） | 2026-12-17 | 自定义输入支持多示例选择、清空与实际运行模式提示；按题以 `custom_input.txt` 原样保存输入草稿，并在切题、自动保存和关闭时落盘；题面每组示例支持复制输入、空输入保护填入及添加为自定义用例；修复缓存同步详情被加载态覆盖的问题；补齐工作区、输入区、题面动作和主窗口选题回归测试 | wss |
| V1.14（正式版） | 2026-12-17 | 自定义输入显示当前题第一组示例（无结构化示例时使用首组示例兜底）；输入为空时支持 Tab 或「使用示例」按钮填入，已有内容不被覆盖，切题更新待接受示例但保留用户输入，无示例时禁用入口；新增完整交互回归测试 | wss |
| V1.13（正式版） | 2026-12-16 | 日志面板四级配色明确为 INFO 绿、WARNING 黄、ERROR/CRITICAL 红、DEBUG/TRACE 灰；无等级文本使用普通正文色，深浅主题均沿用对应语义色，并更新模型回归测试 | wss |
| V1.12（正式版） | 2026-12-16 | 补全在 Backspace/Delete 及删除选区/单词后立即重估，已关闭弹窗也可恢复，并避免每次键盘编辑重复刷新；编辑器析构不再触发保存/补全副作用。日志按等级整行着色（INFO 冰蓝、WARNING 黄、ERROR/CRITICAL 红、DEBUG/TRACE 灰），适配深浅主题；新增交互与模型回归测试 | wss |
| V1.11（正式版） | 2026-12-16 | 修复关闭窗口时自动保存回调访问已析构定时器的问题；自动保存与布局保存信号随对应定时器销毁自动断开，补充真实插件高亮器销毁回归测试。完整 CTest 通过，真实应用连续两轮启动/关闭均正常退出；长期稳定性与 R1/R2 人工视觉验收继续保留 | wss |
| V1.10（正式版） | 2026-12-15 | 修复 Windows 图形初始化与 QML 圆角对象生命周期隐患：不再强制共享 OpenGL 上下文，明确边框子对象所有权并同步绘制状态；补充动态详情、完整主窗口选题与缩放回归测试，完整 CTest 通过。原始 QML 故障尚未完整复现，真实窗口关闭、长期稳定性及 R1/R2 视觉验收留待 RC-4 | wss |
| V1.9（正式版） | 2026-12-15 | 修复详情/标题摘要会员字段不兼容造成的网络请求失败，完善增量摘要局部失败与缺标题缓存兜底，会员内容边界不变；共享 QML 与原生控件接入连续曲率风格圆角，并保留键盘、焦点、选区、菜单动作和主题切换行为 | wss |
| V1.8（正式版） | 2026-12-15 | RC-1～RC-3 收口：保持 Qt 桌面技术栈；会员题只保留摘要/VIP 标识并统一官方跳转，不获取、展示、提交或离线读取详情；题库搜索与标签筛选、详情标签和安全外链完善；主窗口布局持久化、面板显隐与共享控件键盘/焦点/禁用状态完善；补全增加变量类型感知及成员/限定名即时触发，高亮增加 PascalCase 类型和 Raw String；RC-4 保留真实账号、全新 Windows 和 Release 性能验收 | wss |
| V0.1（草稿） | 2026-08-11 | 初稿：产品愿景、功能范围、架构草案 | — |
| V1.0（正式版） | 2026-08-11 | 补齐决策记录、量化验收、里程碑、风险与合规，统一 V0.1 边界 | — |
| V1.1（正式版） | 2026-08-12 | 登录方式变更：应用内 WebEngine 内嵌登录成为唯一主通道（ADR-02 修订），移除"浏览器链接导入 + 手动粘贴 Cookie"旧通道；会话经 DPAPI 加密持久化，重启自动恢复口径不变（AC-02 同步）；8.1.1 / 第 27 章同步 | wss |
| V1.2（正式版） | 2026-08-13 | M3 联调回填：8.6 判题轮询策略修订——实测判题秒级完成，改为"提交后约 2 秒首次快速轮询，未完成则每 60 秒轮询一次、最多 5 次"；其余口径不变 | wss |
| V1.3（正式版） | 2026-08-14 | M4 编辑器与插件系统：22 章补充"编辑器能力插件化"方案（ADR-07 新增）——QPlainTextEdit 核心 + Qt Plugin 插件体系，高亮/补全为内置插件随包分发，与第三方插件同通道加载；8.2 补全能力说明（行号/高亮/自动补全/自动缩进/查找替换/自动保存）；20.2 快捷键确认实现口径（F6 编译并运行 / F7 本地测试 / Ctrl+S / Ctrl+F / Ctrl+H / Ctrl+Tab）并补充编辑器内补全快捷键 | wss |
| V1.4（正式版） | 2026-08-14 | 题目列表全量与中文标题：8.1 修订——题目列表分页拉取免费用户可见的全部题目（实测 leetcode.cn 共 4406 题，原仅 100 题）；cn 站点题目标题/标签优先展示中文（titleCn/nameTranslated 字段，本地缓存迁移），支持中文搜索；8.2 补全增强修订——代码片段（fori/forr/if/while/ListNode/TreeNode/Solution 等模板，接受后光标定位占位符）、常用库函数（cmath/cstring/cstdio/cstdlib/algorithm/numeric）、std/容器成员扩充、注释字符串内不提示、模糊匹配兜底 | wss |
| V1.7（正式版） | 2026-08-17 | ADR-11 修订：允许 QML 逐步替换 View/Delegate（保留 C++ MVD 与静态库核心）；禁止核心热卸载；P0 试点题目列表 | wss |
| V1.6（正式版） | 2026-08-16 | 发布形态改为 Qt IFW 安装包 + ZIP 便携包（不再以 NSIS 为主通道）；菜单补全文件/工具/帮助；设置增加界面/编辑器字体；ADR-11：V0.x 不整体插件化核心、不 QML 重写主界面 | wss |
| V1.5（正式版） | 2026-08-15 | V0.1 审计修复与体验打磨（V1.5 范围）：8.1 增补已做标记（列表右侧 ✅，status 字段全链路）+ 标签筛选 UI；8.3/8.4/8.5 增补仅编译动作（Ctrl+B）、测试结果期望/实际对比与耗时/退出码展示、超时与崩溃显性化；8.6 增补提交失败分级内联提示、历史提交详情、判题断网不误报超时；25.4/25.5 落地——网络失败指数退避重试 3 次（2s/4s/8s）、磁盘空间检查、日志目录迁用户数据目录、错误码统一目录（0xE001~0xE00C）、时间戳统一 UTC；新增设置页（FR-12：自动保存间隔/运行与编译超时/判题轮询/缓存新鲜度/主题持久化）；AC-01 打包落地（CPack ZIP 便携包 + NSIS 可选 + 内置 MinGW-w64 工具链）；20.2 快捷键补 Ctrl+B；28 章数据模型按实现同步 | wss |

## 0.3 术语表

| 术语 | 说明 |
|---|---|
| Problem Workspace | 每道题在本地的独立工作目录，包含代码、用例、元数据与构建产物 |
| Toolchain | 编译器、调试器等外部工具链的统称（V0.1 为 MinGW-w64 + GCC + GDB） |
| Provider | 题库、编译器、调试器等外部能力通过统一接口抽象后的实现单元 |
| LeetCodeProvider | 对接 LeetCode（中国版优先）的 Provider 实现 |
| Session | 用户在题库平台的登录态（Cookie / Token），由 AlgoIDE 管理并加密存储 |
| Online Judge（OJ） | 在线判题系统，负责接收提交并返回判题结果 |
| 测试驱动 | 自动生成的 main.cpp，用于把题目算例与用户的 Solution 类串联执行 |
| P0 / P1 / P2 | 需求优先级：P0 必须实现；P1 本版本之后尽快实现；P2 远期规划 |

## 0.4 关键决策摘要

本版 PRD 针对原草案中的开放问题作出以下决策（详细理由见 40. 关键决策记录）：

| 决策项 | 结论 |
|---|---|
| 题库站点 | V0.1 优先支持 LeetCode 中国版（leetcode.cn），预留国际版切换 |
| 登录方式 | 应用内 WebEngine 内嵌浏览器登录（唯一主通道），DPAPI 加密持久化，不支持账号密码登录 |
| 题目获取与提交 | 基于 LeetCode 网页/GraphQL 接口封装，统一收敛在 LeetCodeProvider |
| 用户代码语言 | 与 LeetCode 判题环境保持一致（当前 C++17），不限制用户写法，平台升级则跟随 |
| 编译器 | MinGW-w64 / GCC，随安装包内置，优先复用本机已有 Toolchain |
| 代码编辑器 | 基于 QScintilla，需求不满足时继承重写扩展；极端情况回退 QPlainTextEdit + QSyntaxHighlighter |
| 本地测试用例 | 题目示例 + 用户自定义用例；自动边界用例列为 P1 |
| 离线能力 | 免费题的列表、详情可缓存离线浏览，本地编码与测试可用；会员题只保留摘要和 VIP 标识，不缓存或离线读取详情；提交必须联网 |
| 本地测试模型 | 自动生成 main 测试驱动并调用用户 Solution 类，跑完题目示例算例并统计失败组；支持基础类型、容器、链表与二叉树 |
| 题目搜索 | 支持题号或标题模糊搜索 |
| 自动保存 | 默认每 1 分钟一次，间隔后续可在设置中调整 |
| Session 失效 | 模态弹窗提示，点击后自动打开系统浏览器重新导入 Cookie，返回原页面并恢复草稿 |
| 判题轮询 | 提交后约 2 秒首次快轮询；未完成则每 60 秒轮询一次、最多 5 次；超时停止并保留本地记录，可手动重新提交（V1.2 修订） |
| 错误处理 | 按类型分级提示：横幅 / 模态框 / 全屏遮罩 / 内联 / 气泡，并定义自动恢复策略 |
| 凭据存储 | 不保存明文密码；Session 使用 Windows DPAPI 加密 |
| V0.1 Debug | 不提供完整 Debugger；仅提供编译错误、运行输出与退出码 |
| 发布形态 | 安装包（Qt IFW）为主，便携版 ZIP 为辅 |

# 1. 产品概述

## 1.1 产品定位

AlgoIDE 是一款面向算法学习者的轻量级原生桌面 IDE。

其核心目标不是重新实现一个通用 IDE，而是：

> **让用户无需配置复杂的本地开发环境，安装软件、登录题库后即可使用真实编程语言开始刷算法题。**

用户不需要单独安装和配置：

- VS Code
- C/C++ 插件
- MinGW
- GCC
- GDB
- PATH
- tasks.json
- launch.json
- 编译任务
- 调试配置

AlgoIDE 将这些内容封装在统一的算法学习工作流中。

---

# 2. 产品背景

## 2.1 用户当前的典型刷题流程

以 C++ 为例，一个用户想在本地刷一道算法题，通常需要：

```text
安装 VS Code
    ↓
安装 C/C++ Extension
    ↓
安装 MinGW / GCC
    ↓
配置环境变量
    ↓
配置 compilerPath
    ↓
配置编译任务
    ↓
配置 GDB
    ↓
创建项目
    ↓
打开 LeetCode
    ↓
复制题目
    ↓
复制代码模板
    ↓
开始刷题
```

对于已经熟悉开发环境的程序员，这些步骤问题不大。

但是对于正在学习算法的用户而言，这些步骤与“学习算法”本身没有关系。

---

## 2.2 核心问题

当前产品要解决的核心问题是：

> **算法学习者缺少一个“安装即用”的本地真实编程环境。**

用户真正想做的是：

```text
选择题目
    ↓
写代码
    ↓
运行
    ↓
测试
    ↓
Debug
    ↓
提交
```

而不是：

```text
配置 IDE
    ↓
配置编译器
    ↓
配置 Debugger
    ↓
解决环境问题
    ↓
开始刷题
```

---

# 3. 产品目标

## 3.1 核心目标

### G1：安装即用

用户安装 AlgoIDE 后，可以在尽可能少的配置步骤下开始刷题。

目标流程：

```text
安装
 ↓
启动
 ↓
登录
 ↓
选择题目
 ↓
开始编码
```

---

### G2：提供真实本地编程环境

用户不是在一个模拟环境中写代码，而是在本地真实运行：

```text
Source Code
    ↓
Compiler
    ↓
Executable
    ↓
Runtime
```

第一阶段重点支持：

> C++ + MinGW-w64 + GCC

---

### G3：提供本地测试能力

用户可以在提交之前：

```text
编译
 ↓
运行
 ↓
测试
 ↓
查看输出
```

尽可能在本地发现：

- 编译错误
- Runtime Error
- 输出错误
- 输入处理错误
- 基本逻辑错误

---

### G4：提供本地 Debug 能力（V0.2 目标）

产品愿景是最终支持：

```text
Breakpoint
Step Over
Step Into
Continue
Variable Watch
Call Stack
```

底层使用：

> GDB

**V0.1 边界：不提供完整 Debugger。** V0.1 只通过编译错误、标准输出/错误和退出码帮助用户定位问题；完整的 GDB/MI 调试器在 V0.2 交付。

---

### G5：与在线题库连接

第一阶段以 LeetCode 为主要题库来源。

用户可以：

```text
登录
 ↓
获取题目
 ↓
选择题目
 ↓
本地编写
 ↓
本地测试
 ↓
提交
 ↓
查看结果
```

但产品架构不应该与 LeetCode 强耦合。

---

# 4. 非目标

V0.1 不追求成为：

- VS Code 替代品
- Visual Studio 替代品
- JetBrains 替代品
- 完整 C++ IDE
- 通用软件开发 IDE
- 全功能代码编辑器
- 在线编程平台

AlgoIDE 的边界应该明确：

> **只解决算法学习场景中的本地编码、编译、测试、调试和提交问题。**

---

# 5. 目标用户

## 5.1 核心用户

### 用户 A：算法初学者

特点：

- 正在学习 C++ / Java / Python 等语言
- 开始刷 LeetCode
- 不熟悉本地开发环境
- 不希望花时间配置 IDE

核心需求：

> “我只想打开软件，然后开始刷题。”

---

## 5.2 用户 B：准备面试的开发者

特点：

- 已经会编程
- 正在集中刷算法题
- 希望本地快速验证代码
- 偶尔需要 Debug
- 希望统一管理刷题记录

核心需求：

> “我不想每道题都在浏览器、IDE 和终端之间切换。”

---

## 5.3 用户 C：学习编程的学生

特点：

- 正在学习 C++ / Java / Python
- 对编译器和调试器了解有限
- 希望通过实际题目学习

核心需求：

> “环境不要成为学习算法的障碍。”

---

# 6. 核心用户场景

## 场景 1：第一次使用

```text
用户下载安装
      ↓
启动 AlgoIDE
      ↓
确认语言（V0.1 默认 C++）
      ↓
检测 Toolchain（内置，无需手动安装）
      ↓
登录题库
      ↓
进入题目列表
```

理想状态：

> 用户在第一次启动后的几分钟内完成第一道题。

> 说明：V0.1 语言固定为 C++；Toolchain 随安装包内置，通常无需联网下载。题目列表与详情在首次联网获取后本地缓存，断网时仍可继续编码与本地测试。

---

# 7. 核心用户流程

## 7.1 刷题主流程

```text
┌─────────────┐
│   启动软件   │
└──────┬──────┘
       ↓
┌─────────────┐
│   登录账号   │
└──────┬──────┘
       ↓
┌─────────────┐
│   选择题目   │
└──────┬──────┘
       ↓
┌─────────────┐
│ 创建本地代码 │
└──────┬──────┘
       ↓
┌─────────────┐
│    编写代码  │
└──────┬──────┘
       ↓
┌─────────────┐
│   本地编译   │
└──────┬──────┘
       ↓
   编译成功？
    /      \
  No        Yes
  ↓          ↓
错误提示   本地测试
             ↓
          测试通过？
          /      \
        No        Yes
        ↓          ↓
  修复代码后重测  Submit
  （Debug 属 V0.2）  ↓
                Online Judge
                    ↓
                 Result
```

> V0.1 中“Debug”不作为正式步骤；当测试不通过时，用户依赖编译错误、输出与退出码修复代码。完整 Debugger 在 V0.2 加入。

---

# 8. MVP 功能范围

MVP 的原则：

> **只做能够证明核心产品价值的功能。**

---

## P0：必须实现

### 8.1 题目系统

支持：

- 登录题库
- 获取题目列表摘要（V1.4 修订：分页拉取全量列表，总数随题库动态增长；V1.8 起不再以历史实测推断是否存在会员题）
- 题目搜索（支持题号、英文标题、中文标题、slug 的大小写不敏感匹配；cn 站点标题优先展示中文）
- 难度筛选
- 标签筛选（由全量列表生成去重标签，支持 slug / 英文名 / 中文名匹配；刷新时尽量保留选择，可一键清空全部筛选）
- 空结果提示与键盘导航（上下键移动，Enter/Return 选题）
- 会员内容边界（V1.8 / ADR-12）：已知 `paidOnly=true` 的题目只保留列表摘要和 VIP 标识；无论当前账号是否为会员，均不获取、展示、提交或读取详情缓存，选择后统一打开官方题目页
- 已做标记（V1.5 新增：列表右侧对已完成题目显示 ✅，未做留空）
- 题目详情
- 题目描述
- 示例输入
- 示例输出
- 题目代码模板

第一阶段：

> LeetCode 优先。

### 8.1.1 题库站点与登录（V0.1 决策，V1.1 修订登录方式，V1.8 修订缓存边界）

- 站点：优先支持 LeetCode 中国版（leetcode.cn）；通过配置预留国际版（leetcode.com）切换。
- 登录方式（V1.1 唯一主通道）：应用内 WebEngine 内嵌浏览器登录——点击"账号 → 登录"在应用内打开 leetcode.cn 登录页，用户在应用内完成网页登录；登录态由 Windows DPAPI 加密保存，重启后自动恢复（会话过期除外）；不再提供"浏览器链接导入 + 手动粘贴 Cookie"旧通道。
- 不提供账号密码登录：避免验证码、密码存储与平台登录风控问题；应用不接触密码 / 验证码 / 第三方凭据。
- Session 失效处理：检测到失效（401/403）时状态栏复位并弹出"登录已过期"横幅，自动打开登录窗口，用户重新登录后自动刷新题目列表；本地代码已自动保存，不会丢失。
- 离线缓存：免费题的列表、详情与示例用例在首次获取后写入 SQLite；离线时题目浏览、编码、编译与本地测试仍可用，提交必须联网。增量补全局部失败时保留已有列表元数据，不把单题摘要失败扩大为整页网络故障；缺失标题以 slug 兜底，后续刷新再补全。
- 会员内容不进入离线详情缓存：已知会员题仅保存列表摘要和 VIP 标识，即使旧版本数据库曾存有详情也不返回；统一引导至官方题目页，会员账号不例外（ADR-12）。

---

## 8.2 代码编辑器

基本能力：

- C++ 代码编辑
- Syntax Highlight（C++ 关键字、内置类型、PascalCase 自定义类型、函数、字符串、注释与预处理器着色；Raw String 默认定界符支持跨行，自定义定界符支持单行；dark/light 双主题）
- 行号（当前行强调）
- 自动缩进（回车续缩进、右花括号回退缩进、Tab/Shift+Tab 缩进块）
- 自动补全（普通标识符输入 ≥2 字符自动弹出；`.`、`->` 成员访问与 `std::` 等限定名支持空前缀触发；Ctrl+Space 手动；支持带空白的成员访问；Backspace/Delete 及删除选区/单词后立即重估候选，弹窗关闭后也可恢复，每次键盘编辑只刷新一次）
- 补全候选（关键字、类型、代码片段——fori/forr/if/while/main/ListNode/TreeNode/Solution 等模板且接受后光标定位占位符、常用库函数（cmath/cstring/cstdio/cstdlib/algorithm/numeric）、std 成员、容器与 LeetCode 结构成员、当前文档标识符；通过 `vector<int> nums`、`std::string s`、`ListNode* root` 等轻量声明推断过滤明显错误类型的成员，未知类型保留通用候选；注释与字符串内不提示；精确前缀不足时模糊匹配兜底；Up/Down 导航、Enter/Tab 接受、Esc 关闭）
- 括号匹配（配对高亮、未配对红色提示）
- 查找（Ctrl+F）/ 替换（Ctrl+H）
- Undo / Redo
- 保存（Ctrl+S）
- 自动保存（默认每 1 分钟一次，间隔后续可在设置中调整）

高亮与补全由内置编辑器插件提供（Qt Plugin 体系，见 22 章 / TDD 6.13）；插件缺失时编辑器退化为纯文本编辑，不影响主流程。

暂不追求完整 IDE 级代码智能。

---

## 8.3 编译系统

支持：

```text
C++ Source
    ↓
G++
    ↓
Executable
```

基本功能：

- Build
- Build & Run
- 编译错误显示
- 编译错误点击定位：点击错误条目跳转并锁定到编辑器对应行
- 编译日志
- 编译状态
- 编译时间

例如：

```text
[Build]

✓ Compilation successful

Output:
main.exe

Time: 0.42 s
```

编译参数（V0.1 默认）：

```text
g++ -std=c++17 -O2 -pipe -Wall solution.cpp -o main.exe
```

版本策略：不限制用户使用 C++ 版本特性，算法题本身不依赖高版本特性；编译标准与 LeetCode 判题环境保持一致（当前为 C++17），若 LeetCode 调整判题标准，AlgoIDE 同步跟随，不额外承诺更高标准。编译参数可在设置页调整。

---

## 8.4 本地运行

用户点击：

> Run

系统：

```text
Build
 ↓
Launch executable
 ↓
Input
 ↓
Output
```

> 运行入口使用自动生成的测试驱动 main.cpp（见 8.5.1），用户无需手动编写 main()。

自定义输入与示例快捷填入（V1.15）：

- 自定义输入有有效内容时按单用例运行，留空或仅含空白字符时批量运行全部启用用例；输入标签同步显示当前实际运行模式；
- 多示例题通过下拉框切换当前示例，切换只更新待填入内容，不改写输入框；结构化示例缺失时使用首组示例 `sampleTestCase` 兜底；
- 输入完全为空时，可按 Tab 或点击「使用示例」填入当前选中的示例；已有内容（包括空白字符）不得被示例覆盖，此时 Tab 保持普通编辑行为；
- 「清空」按钮清空当前输入并恢复焦点，不自动填入示例；清空后可重新选择示例；
- 每题自定义输入草稿保存到该题工作区 `custom_input.txt`，按 UTF-8 原样保留中文、多行和尾随空白；切题、自动保存及关闭窗口时保存，重新打开题目时恢复；
- 新题详情加载期间禁用上一题示例入口，暂留当前输入；新详情到达后切换为新题自己的草稿，不把上一题输入复制过去；缓存同步详情不得被加载态覆盖，网络失败或会员题阻断时退出加载态；
- 当前题无可用示例时禁用填入入口并提示可手动输入。

支持：

- 标准输入
- 标准输出
- 标准错误
- Exit Code
- Runtime
- Timeout

---

## 8.5 本地测试

### 8.5.1 运行模型（V0.1 决策）

LeetCode 的提交代码是函数式 `class Solution`，本地运行需要可执行入口。因此：

- 用户选择题目后，AlgoIDE 自动填充 LeetCode 提供的代码模板，并自动生成测试驱动 `main.cpp`（默认提供 `main()`）；
- 测试驱动逐组读取题目示例算例，调用用户的 `Solution` 类并输出结果；
- 本地测试使用题目提供的示例算例（可见用例），**不是**提交 OJ 时的全量隐藏测试集；
- 运行全部算例后统计：通过的组与失败的组；失败组展示用例编号、期望输出、实际输出；
- 示例算例数量有限（通常只有几组），因此所有用例结果全部展示：通过的组显示 ✓，失败的组显示 ✗ 及期望/实际输出；即使全部失败也完整展示；
- 输出比对默认忽略每行首尾空白并按行比较；比对规则后续在设置中提供选项。
- 类型支持：V0.1 通过 TypeCodec 支持基础类型（int / long / double / bool / string）、一维/二维容器、链表 ListNode 与二叉树 TreeNode；复杂格式（多方法设计题等）暂不支持并提示手动模式。

用户可以运行：

```text
Test Case 1
Test Case 2
Test Case 3
```

结果：

```text
✓ Case 1
✓ Case 2
✗ Case 3

Expected:
[0, 1]

Actual:
[0, 2]
```

用例来源（V0.1）：

1. 题目自带的示例输入/输出（首次获取时自动导入）；
2. 用户自定义用例（可在测试面板添加、编辑、启用/停用）。

题面示例操作（V1.15）：每组结构化示例提供「复制输入」「填入输入」「添加为用例」。复制只写剪贴板；填入沿用自定义输入的非空保护；添加用例将本组输入与期望输出保存为新的启用用例，来源为 `custom`，成功后刷新并切换到测试页，不覆盖已有用例，也不改变原示例用例的停用/删除规则。

每个用例的结果至少包含：Pass/Fail、期望输出、实际输出、运行时间、退出码。

---

## 8.6 提交

提交前：

```text
Local Test
    ↓
User clicks Submit
    ↓
Code packaged
    ↓
Online Judge
    ↓
Submission Result
```

结果：

```text
Accepted
Wrong Answer
Time Limit Exceeded
Memory Limit Exceeded
Runtime Error
Compile Error
```

提交流程说明：

- 默认在提交前自动执行一次本地测试（用户可跳过）；
- 提交后进入"等待判题"状态：约 2 秒后首次快速轮询（判题实测秒级完成），未出结果则每 1 分钟轮询一次，最多轮询 5 次；
- 首次 + 5 次仍未返回结果则停止轮询并提示"判题超时"，提交记录保留在本地；
- 用户可稍后手动"重新提交"，无需重写代码；
- 判题结果与提交历史写入本地 SQLite。

---

# 9. P1 功能

## 9.1 Debugger

基于 GDB。

支持：

- Start Debug
- Breakpoint
- Continue
- Pause
- Step Over
- Step Into
- Step Out
- Stop
- Variables
- Watch
- Call Stack
- Current Line

---

## 9.2 多语言

MVP 只保证：

> C++

P1 可以考虑：

```text
C++
Python
Java
Rust
Go
```

架构上从第一天就避免把 Compiler Engine 写死为 GCC。

---

# 10. P2 功能

未来增加：

### AI 学习助手

AI 能获取：

```text
题目
+
用户代码
+
编译错误
+
测试结果
+
Debug 信息
```

提供：

- 思路提示
- 错误解释
- 复杂度分析
- 代码 Review
- Debug 辅助
- 学习建议

但 AI **不属于 V0.1 核心功能**。

---

# 11. 产品核心架构

整体架构：

```text
┌──────────────────────────────────────┐
│              AlgoIDE                 │
├──────────────────────────────────────┤
│              UI Layer                │
│                                      │
│ Problem │ Editor │ Test │ Debug      │
├──────────────────────────────────────┤
│              Core Layer              │
│                                      │
│ Problem │ Compiler │ Runner │ Debug  │
├──────────────────────────────────────┤
│          Infrastructure Layer        │
│                                      │
│ Process │ FileSystem │ Database       │
├──────────────────────────────────────┤
│           External Systems           │
│                                      │
│ MinGW/GCC │ GDB │ LeetCode           │
└──────────────────────────────────────┘
```

核心原则：

> **UI 与业务逻辑解耦。**

---

# 12. Problem Provider

题目系统采用 Provider 抽象。

```cpp
class IProblemProvider
{
public:
    virtual ~IProblemProvider() = default;

    virtual std::vector<Problem> getProblems() = 0;

    virtual Problem getProblem(
        const ProblemId& id
    ) = 0;

    virtual SubmissionResult submit(
        const Submission& submission
    ) = 0;
};
```

第一阶段：

```text
IProblemProvider
       │
       └── LeetCodeProvider
```

未来：

```text
IProblemProvider
│
├── LeetCodeProvider
├── CodeforcesProvider
├── AtCoderProvider
└── LocalProvider
```

这样可以避免产品从架构层面绑定单一平台。

---

# 13. Compiler Engine

定义统一接口：

```cpp
class ICompiler
{
public:
    virtual ~ICompiler() = default;

    virtual BuildResult build(
        const BuildRequest& request
    ) = 0;
};
```

第一阶段：

```text
ICompiler
    │
    └── MinGWCompiler
             │
             └── g++.exe
```

未来：

```text
ICompiler
│
├── MinGWCompiler
├── ClangCompiler
└── MSVCCompiler
```

---

# 14. Process Engine

AlgoIDE 的重要基础模块。

负责启动和管理：

```text
g++.exe
gdb.exe
solution.exe
```

Qt 中可以使用：

> QProcess

主要职责：

- Process Start
- Process Stop
- stdin
- stdout
- stderr
- Exit Code
- Timeout
- Environment
- Working Directory

---

# 15. Debugger Engine

第一阶段：

```text
DebuggerService
      ↓
GDB
      ↓
GDB/MI
```

UI 不直接操作 GDB。

正确结构：

```text
UI
 ↓
DebuggerService
 ↓
GDB Adapter
 ↓
GDB/MI
```

未来可以替换：

```text
GDB
LLDB
```

而不影响 UI。

---

# 16. Toolchain Manager

这是“安装即用”体验的关键模块。

负责：

- 检测编译器
- 检测 GDB
- 管理 Toolchain
- 配置环境
- 设置编译参数
- 设置运行环境

目标：

> 用户不需要手动配置 PATH。

理想流程：

```text
First Launch
     ↓
Toolchain Detection
     ↓
Found?
 /     \
Yes     No
 ↓       ↓
Ready   Install / Configure
```

V0.1 分发决策：

- MinGW-w64 随安装包内置（`toolchains/mingw`），实现“安装即用”；
- 启动时先检测本机已有 Toolchain（PATH 或常见安装目录），检测到则优先复用；
- 未检测到或版本不满足时使用内置 Toolchain；用户全程无需配置 PATH。
- 提供“一键修复”入口：Toolchain 异常时调用安装包修复/重建 `toolchains/` 目录；修复失败时支持导出诊断日志与手动选择路径（见 25.5）。

---

# 17. Toolchain 与 IDE 解耦

不建议将 MinGW 永久硬编码进 IDE。

目录设计：

```text
AlgoIDE/
│
├── AlgoIDE.exe
├── resources/
├── plugins/
└── toolchains/
    └── mingw/
```

未来：

```text
toolchains/
├── mingw/
├── llvm/
└── msvc/
```

这样 IDE 本体和编译器可以独立升级。

---

# 18. 本地项目结构

每一道题对应一个独立 Problem Workspace。

例如：

```text
workspace/
└── leetcode/
    └── two-sum/
        ├── solution.cpp
        ├── metadata.json
        ├── tests/
        │   ├── case_001.in
        │   ├── case_001.out
        │   └── ...
        └── build/
```

用户代码与题目元数据分离。

---

# 19. 本地数据库

SQLite 用于保存：

- 登录信息引用
- 题目缓存
- 本地题目记录
- 刷题状态
- 代码版本
- 最近打开题目
- 提交记录
- 本地设置

建议：

```text
algoide.db
```

不直接把所有题目资源永久写死在程序中。

V0.1 主要数据表（建议）：

| 表 | 用途 |
|---|---|
| settings | 本地设置 |
| session | 题库登录态（加密字段） |
| problem_cache | 题目列表、详情、示例用例缓存 |
| workspace | 题目工作区与刷题状态 |
| test_case | 本地自定义用例 |
| submission | 提交记录与判题结果 |

---

# 20. UI 设计

## 20.1 主窗口

建议采用 IDE 风格：

```text
┌─────────────────────────────────────────────┐
│ File Edit View Run Debug Problem Help       │
├─────────────┬──────────────────┬────────────┤
│             │                  │            │
│  Problems   │    Code Editor   │  Problem   │
│             │                  │ Description │
│  Easy       │                  │            │
│  Medium     │                  │            │
│  Hard       │                  │            │
│             │                  │            │
├─────────────┴──────────────────┴────────────┤
│ Output / Test / Debugger / Terminal         │
├─────────────────────────────────────────────┤
│ Ready                       C++17 | MinGW   │
└─────────────────────────────────────────────┘
```

左侧题库、右侧详情和底部面板可独立显示/隐藏；窗口几何、两组 Splitter 比例与三面板可见性在调整后自动保存，下次启动恢复。运行、测试、提交等功能切换底部标签时会自动恢复底栏显示。

## 20.2 主要快捷键（V0.1）

| 操作 | 快捷键 |
|---|---|
| 编译并运行 | F6 |
| 本地测试 | F7 |
| 仅编译（V1.5 新增，FR-07 Build 动作） | Ctrl + B |
| 提交 | Ctrl + Enter |
| 保存 | Ctrl + S |
| 查找 | Ctrl + F |
| 替换 | Ctrl + H |
| 切换底部面板 | Ctrl + Tab |
| 显示/隐藏左侧题库面板 | Ctrl + Alt + Left |
| 显示/隐藏右侧详情面板 | Ctrl + Alt + Right |
| 显示/隐藏底部面板 | Ctrl + Alt + Down |

快捷键以主菜单为准，允许用户自定义（P1）。

---

# 21. UI 技术方案

采用 **Qt 6 Widgets 主骨架 + 辅助面板按需 QML**（ADR-11）：菜单、工具栏、主窗口 Splitter、原生编辑器以及首帧题库、题面详情、输出区和状态栏均使用原生 Widgets；Test／Submit／Log／Debug／About／Settings 在首次显示时加载 QML，WebEngine 仅由首次登录时加载的独立插件使用，Model／Service 仍为 C++。V0.1 不迁移 Electron／Tauri，也不做整窗 QML 重写。

共享 QML 控件与原生按钮、输入框、菜单、补全及提示容器采用连续曲率风格圆角，兼顾圆角观感和原有交互状态。平台系统对话框及 LeetCode 登录网页内部样式不属于本轮界面改造范围，最终视觉观感保留人工验收。

原因：

- 产品属于传统 Desktop IDE
- Dock / Splitter / Tree / Table 等控件需求明显
- C++ 集成自然
- 适合工具型软件
- Qt Widgets 成熟
- 更符合本项目的工程属性

---

# 22. Code Editor

V0.1 决策：

> 主选 QScintilla（基于 Scintilla），提供行号、语法高亮、自动缩进、查找替换、Undo/Redo 等基础编辑能力。

若基础组件无法满足需求（例如行号样式、高亮规则、补全或快捷键交互），在 QScintilla 基础上继承重写进行扩展，而不是从零自研完整编辑器。

若 QScintilla 的 GPL 许可在发布时不可接受，则回退：

> QPlainTextEdit + QSyntaxHighlighter

回退方案需要自行实现行号区域与高亮规则，工作量略增。

不建议 V0.1 自己实现完整代码编辑器，也不引入重型编辑器框架。

**V1.3 修订（M4 落地口径，ADR-07）：** 实际实现采用 ADR-06 的回退分支——QPlainTextEdit 编辑器核心 + QSyntaxHighlighter 高亮，并把编辑器能力（语法高亮、自动补全）抽象为 Qt 插件接口（参考 neovim 的"能力由内置插件交付"思路）：

- 编辑器核心（CodeEditorView）负责文本编辑与交互骨架：行号区、当前行/错误行/括号匹配高亮、自动缩进、Tab 缩进块、查找替换、自动保存；
- 高亮与补全以**内置插件**（动态库，随安装包分发到 `plugins/editor/`）形态交付，与第三方插件经同一 PluginManager 加载（Qt Q_PLUGIN_METADATA / QPluginLoader 体系）；插件缺失时编辑器退化为纯文本编辑，不影响编译/运行/提交主链路；
- 补全交互对齐 neovim 弹出菜单：普通标识符输入 ≥2 字符自动触发；`.` / `->` 成员访问和 `std::` 等限定名支持空前缀触发；Ctrl+Space 手动、Up/Down 导航、Enter/Tab 接受、Esc 关闭、边输入边过滤；V1.8 起成员候选支持轻量变量声明类型感知，高亮支持 PascalCase 自定义类型与 Raw String（默认定界符跨行）；
- 后续如需 Scintilla 级能力，可在插件层替换实现，编辑器核心与接口不变。

详细接口契约见 TDD 6.13。

---

# 23. 技术栈

| 模块 | 技术 |
|---|---|
| Language | C++20 |
| GUI | Qt 6 Widgets |
| Build | CMake |
| Compiler | MinGW-w64 / GCC |
| Debugger | GDB |
| Process | QProcess |
| Database | SQLite |
| Syntax Highlight | QScintilla（可继承重写扩展；备选 QSyntaxHighlighter） |
| Network | Qt Network |
| JSON | Qt JSON |
| Test | Qt Test / GoogleTest |
| Packaging | Qt IFW（安装包）/ 便携版 ZIP |
| Logging | spdlog 或 Qt Logging |
| Version Control | Git |
| CI | GitHub Actions |

---

# 24. 开源策略

项目定位：

> Open Source + Technical Portfolio

建议仓库：

```text
AlgoIDE/
├── CMakeLists.txt
├── LICENSE
├── README.md
├── CONTRIBUTING.md
├── docs/
├── src/
├── tests/
├── resources/
├── third_party/
└── .github/
    └── workflows/
```

README 应重点展示：

1. 产品截图
2. 核心功能
3. Architecture
4. Build
5. Installation
6. Development Guide
7. Roadmap
8. License

---

# 25. 非功能需求

## 25.1 启动速度

目标：

> 安装后双击即可进入主界面。

不依赖：

- Node.js
- Chromium
- Web Runtime

---

## 25.2 资源占用

产品目标：

> 相比 Electron 类桌面应用保持较低的内存与磁盘占用。

V0.1 目标值（Release 阶段实测校准，作为验收参考）：

- 冷启动进入主界面：≤ 5 秒（普通 SSD 配置）
- 空闲内存：≤ 200 MB
- 安装包体积：≤ 350 MB（含内置 MinGW-w64）
- 单文件（≤ 100 行）编译：≤ 3 秒（首次冷编译除外）

Release 阶段需进行以下测量并记录结果：

- 启动内存测试
- 空闲内存测试
- 编译期间内存测试
- Debug 内存测试
- 安装包体积统计

---

## 25.3 稳定性

任何用户代码运行失败都不能导致：

> AlgoIDE 主进程崩溃。

例如：

```text
用户程序 Crash
       ↓
solution.exe Crash
       ↓
AlgoIDE 捕获
       ↓
显示 Runtime Error
```

而不是：

```text
solution.exe Crash
       ↓
AlgoIDE Crash
```

## 25.4 日志与诊断

- 本地滚动日志，记录登录、编译、运行、测试、提交等关键事件；
- 日志面板按严重等级整行着色：INFO 绿、WARNING 黄、ERROR/CRITICAL 红、DEBUG/TRACE 灰；无等级文本使用普通正文色；
- 设置页提供日志目录入口，便于问题反馈与排查；
- 用户程序运行失败不得影响 AlgoIDE 主进程（见 25.3）。

## 25.5 错误处理与恢复

V0.1 按错误类型分级提示，并定义自动恢复与手动恢复策略：

| 错误类型 | 核心原因 | UI 提示层级 | 推荐话术（用户视角） | 自动恢复策略 | 手动恢复操作 |
|---|---|---|---|---|---|
| 网络失败 | 断网、代理异常、DNS 解析失败 | 非阻塞式顶部横幅 + 状态栏图标变灰 | “网络连接已中断，当前进度已自动保存。正在尝试重连...” | 指数退避重试 3 次（间隔 2s / 4s / 8s）；重连成功后静默恢复队列 | 点击横幅“立即重试”；系统托盘提供网络/代理入口（P1，V0.1 可先引导打开系统网络设置） |
| Session 失效 | Cookie/Token 过期、服务端强制下线、多端登录互踢 | 非阻塞式顶部横幅 + 自动打开登录窗口（会话失效态） | “登录已过期，请重新登录。” | 不自动重试，避免死循环；如会话具备刷新机制可静默刷新一次，仅刷新失败时才提示 | 在应用内登录窗口重新完成网页登录（WebEngine 内嵌），成功后自动刷新题目列表 |
| Toolchain 损坏 | 编译器缺失、环境变量被篡改、核心依赖 DLL 丢失 | 阻塞式全屏遮罩（严重级错误） | “检测到核心组件异常（错误码：0xE001），请尝试修复或重新安装基础环境。” | 启动时自检（Health Check）；运行中突然损坏时立即暂停所有子进程 | “一键修复”按钮（调用安装包修复程序）；修复失败时提供“导出诊断日志”和“手动选择路径” |
| 提交失败 | 服务器返回业务错误（数据校验不通过、重复提交、权限不足） | 内联提示（提交按钮旁）+ 详细错误折叠区 | “提交被拒绝：[具体业务原因]。请根据提示修改后重试。” | 不自动重试（业务错误重试无效） | 显示具体错误并定位到相关代码；保留代码与本地测试结果，修改后点击“再次提交” |
| 磁盘空间不足 | 缓存/日志/临时文件占满 | 任务进度暂停 + 右下角气泡通知 | “磁盘（C:）剩余空间不足（需至少 500 MB），任务已暂停。” | 暂停下载、编译、运行等写盘任务，避免写入失败 | 清理缓存与日志后恢复；或修改工作区/缓存目录 |
| 判题超时 | 服务端排队过长、接口异常 | 内联提示（提交面板） | “判题结果未在预期时间内返回，可稍后重新提交。” | 已停止轮询，不自动重试 | 保留本地提交记录；点击“重新提交” |

---

# 26. 安全性

本地运行用户代码具有天然风险。

因此未来需要考虑：

- Process Timeout
- Memory Limit
- CPU Limit
- Process Kill
- 工作目录隔离
- 临时文件隔离
- 环境变量隔离

V0.1 至少必须实现：

> **Timeout + Process Kill**

避免用户程序：

```cpp
while (true) {}
```

导致 IDE 无法继续工作。

凭据安全：

- 不保存明文密码；
- 题库 Session/Cookie 使用 Windows DPAPI（CurrentUser）加密后存储；
- 提供“退出登录 / 清除本地数据”入口，退出后立即删除本地会话。

---

# 27. LeetCode 集成的特殊要求

LeetCode 接入需要作为独立模块处理。

目标：

```text
Login
 ↓
Session
 ↓
Problem API / Web Interface
 ↓
Problem Model
```

需要注意：

- 登录机制可能发生变化
- 接口可能变化
- Cookie / Session 管理
- 登录方式固定为应用内 WebEngine 内嵌登录（唯一主通道），不做账号密码登录；Session 失效时提示并在应用内重新登录；WebEngine 会话经 DPAPI 加密持久化，重启自动恢复
- 提交接口稳定性
- 服务端限制
- 平台服务条款

因此：

> LeetCode Provider 不应侵入核心 IDE 架构。

如果未来 LeetCode 接口发生变化，只修改：

```text
LeetCodeProvider
```

而不修改：

```text
Editor
Compiler
Debugger
Test Engine
```

---

# 28. 核心数据模型

> 注：以下为示意模型（`std::string` 等为示意类型，实现为 Qt 值类型，见 TDD 8.1/8.2 与 `src/common/*.h`）。V1.5 按实现同步字段。

## Problem

```cpp
struct Problem
{
    std::string frontendId;   // 题号（LCP 等非数字题号殿后排序）
    std::string title;        // 英文标题
    std::string titleCn;      // 中文标题（cn 站点；空 = 回退英文展示）
    std::string titleSlug;    // 唯一标识，URL / 工作区路径用
    std::string difficulty;   // easy / medium / hard
    std::string status;       // AC / NOT_STARTED / TRIED（列表 ✅ 已做标记）
    bool paidOnly = false;    // cn 站点会员题标记
    std::vector<Tag> tags;
};
```

## ProblemDetail（题目详情）

```cpp
struct ProblemDetail
{
    std::string questionId;   // 数字 ID，提交接口必需（与 frontendId 不同，持久化到缓存）
    std::string frontendId;
    std::string title;
    std::string titleSlug;
    std::string translatedTitle;
    std::string difficulty;
    std::string content;              // HTML 题干
    std::string translatedContent;
    std::string sampleTestCase;       // 首组示例，TestDriver 种子
    std::string metaData;             // JSON，签名解析输入
    std::vector<CodeSnippet> codeSnippets;
    std::vector<Tag> tags;
    std::vector<Example> examples;    // 示例输入/期望输出
};
```

## Submission

```cpp
struct Submission
{
    std::string titleSlug;
    std::string questionId;   // 提交接口用（非 frontendId）
    std::string code;         // solution.cpp 全文
};
```

## BuildResult

```cpp
struct BuildResult
{
    bool success;

    int exitCode;

    std::string stdoutText;

    std::string stderrText;

    double duration;
};
```

## TestCase

```cpp
struct TestCase
{
    std::string file;        // case_NNN（tests/ 文件为权威存储，表仅 UI 索引）
    std::string input;
    std::string expectedOutput;
    bool enabled;
    std::string source;      // custom / example
};
```

## TestResult

```cpp
struct TestResult
{
    int caseIndex;
    std::string caseId;
    bool passed;
    std::string expected;
    std::string actualOutput;
    double durationMs;
    int exitCode;
    bool timedOut;   // V1.5：超时显性化（不再一律判 Fail）
    bool crashed;    // V1.5：异常退出显性化
};
```

## RunResult

```cpp
struct RunResult
{
    bool success;
    std::string stdoutText;
    std::string stderrText;
    int exitCode;
    double durationMs;
    bool timedOut;
};
```

## SubmissionResult

```cpp
struct SubmissionResult
{
    std::string status;      // Accepted / Wrong Answer / TLE / MLE / RE / CE
    std::string detail;      // 判题详情或错误信息
    std::string submittedAt;
};
```

## Session

```cpp
struct Session
{
    std::string providerId;
    std::string encryptedData;   // DPAPI 加密后的 Cookie/Session
    std::string expiresAt;       // Cookie 最大过期时间（V1.5 起落库，不再恒空）
    std::string username;        // V1.5：离线恢复时回显上次用户名
};
```

---

# 29. MVP UI 功能优先级

| 功能 | 优先级 |
|---|---|
| 主窗口 | P0 |
| 题目列表 | P0 |
| 题目详情 | P0 |
| 代码编辑器 | P0 |
| Build | P0 |
| Run | P0 |
| Test | P0 |
| Submit | P0 |
| Compiler Output | P0 |
| Toolchain Detection | P0 |
| 本地 Workspace | P0 |
| 登录与会话管理 | P0 |
| 本地测试用例管理 | P0 |
| 题目离线缓存 | P0 |
| 设置与日志 | P0 |
| 本地运行适配（自动 main 驱动） | P0 |
| 错误处理与恢复 | P0 |
| 判题超时本地缓存与重新提交 | P0 |
| Debugger（V0.2 交付） | P1 |
| 多语言 | P1 |
| 自动边界用例建议 | P1 |
| 自动保存间隔设置 | P1 |
| 系统托盘（网络/代理入口） | P1 |
| 学习统计 | P2 |
| AI | P2 |
| 多题库 | P2 |

---

# 30. MVP 验收标准

V0.1 是否成功，不看功能数量，而看以下流程是否完整：

## 验收流程

一个全新 Windows 环境：

```text
安装 AlgoIDE
 ↓
启动
 ↓
完成基本配置
 ↓
登录题库
 ↓
获取 Two Sum
 ↓
创建 C++ Solution
 ↓
编写代码
 ↓
点击 Run
 ↓
程序成功编译
 ↓
本地测试
 ↓
修改 Bug
 ↓
重新运行
 ↓
点击 Submit
 ↓
成功获得 Online Judge Result
```

如果这个流程可以顺畅完成：

> **V0.1 即达到核心产品目标。**

## 验收用例

| 编号 | 验收项 | 通过标准 |
|---|---|---|
| AC-01 | 全新环境安装 | 安装包含内置 Toolchain，安装后无需配置 PATH 即可启动 |
| AC-02 | 登录 | 通过应用内 WebEngine 内嵌登录建立登录态，重启后自动恢复（会话过期除外）；登录成功后状态栏显示用户名；退出登录后本地会话全部清除 |
| AC-03 | 选题与缓存 | 能获取并打开 Two Sum；断网后仍可浏览题目、编写代码与本地测试 |
| AC-04 | 编译运行 | 示例代码点击 Run 后完成编译并正确显示输出与退出码 |
| AC-05 | 本地测试 | 示例用例与用户自定义用例均可运行，Pass/Fail 显示正确 |
| AC-06 | 提交 | 能获得 OJ 判题结果并写入本地提交记录 |
| AC-07 | 稳定性 | 用户程序死循环或 Crash 时，AlgoIDE 不崩溃且能停止子进程 |
| AC-08 | 性能 | Release 实测冷启动 ≤ 5 秒、空闲内存 ≤ 200 MB |
| AC-09 | 错误恢复 | 断网、Session 失效、Toolchain 异常、提交失败、磁盘不足时按 25.5 策略提示，且当前代码不丢失 |

RC-5 本机复验（2026-12-18）：Release 五轮冷启动主窗口可见时间为 943～1026ms，均满足 ≤5 秒；五轮空闲工作集为 241.4～242.5MB，均未满足 ≤200MB，且未加载 WebEngine 模块。因此 **AC-08 仍未通过**，不得用延后采样、清空工作集或调整验收口径替代达标。后续优先拆分首帧 QML／图形渲染成本，并保持其余验收标准不变。真实全新 Windows、全新登录／登出／会话过期和真实在线提交仍属独立人工验收。

RC-6 本机复验（2026-12-18）：首帧四视图原生化后，Release 按原 AC-08 口径完成五轮测量，主窗口可见时间分别为 945、892、877、753、883 ms（范围 753～945 ms），5 秒首帧空闲工作集分别为 137.2、136.1、141.2、141.3、140.1 MB（范围 136.1～141.3 MB）。五轮均正常退出、未加载 WebEngine 模块，**AC-08 本机验收已通过**；未延后采样、清空工作集或放宽 ≤200 MB 标准。此前诊断中出现过一次关闭后 10 秒未退出，后续即时诊断和多轮复测均未复现。真实全新 Windows、全新登录／登出／会话过期和真实在线提交仍属独立人工验收，不因本次结果豁免。

---

# 31. 版本路线

## V0.1 — Local Algorithm IDE

目标：

> 打通最核心闭环。

```text
题目
 ↓
代码
 ↓
编译
 ↓
运行
 ↓
测试
 ↓
提交
```

重点：

- C++
- MinGW
- Qt
- LeetCode
- 本地 Workspace

---

## V0.2 — Debugger

增加：

```text
GDB
Breakpoint
Step
Variable
Call Stack
```

核心目标：

> **让算法题真正可以在本地 Debug。**

---

## V0.3 — Multi-language

增加：

```text
Python
Java
Rust
Go
```

通过统一：

```text
Language Toolchain Interface
```

实现。

---

## V0.4 — Learning System

增加：

- 刷题记录
- Tag
- Difficulty
- Progress
- 错题
- 重做
- 学习统计

---

## V0.5 — AI Assistant

增加：

- 思路提示
- 错误解释
- Debug 辅助
- 复杂度分析
- Code Review

AI 应该建立在已有：

```text
Problem
+
Code
+
Build
+
Test
+
Debug
```

基础之上。

---

## V1.0 — Algorithm Learning Platform

最终形成：

```text
                   AlgoIDE
                      │
       ┌──────────────┼──────────────┐
       │              │              │
    Problems        Coding        Learning
       │              │              │
   LeetCode        Compiler          AI
   Codeforces      Debugger        Progress
   AtCoder         Testing         Review
```

---

# 32. 竞品差异化

AlgoIDE 不试图成为：

> “另一个 VS Code。”

也不试图成为：

> “另一个 LeetCode。”

而是解决二者之间的空白：

```text
传统方式：

LeetCode
    +
VS Code
    +
MinGW
    +
GDB
    +
各种配置
```

AlgoIDE：

```text
┌──────────────────────────┐
│         AlgoIDE          │
│                          │
│ Problem                  │
│ Code                     │
│ Compiler                 │
│ Test                     │
│ Debug                    │
│ Submit                   │
│                          │
└──────────────────────────┘
```

核心差异：

> **将算法学习所需要的本地开发环境产品化。**

---

# 33. 产品核心价值主张

最终可以浓缩成一句话：

> ### 安装 AlgoIDE，登录题库，直接开始刷题。

或者：

> ### 不配置环境，只管写代码。

---

# 34. 项目的工程价值

作为开源项目和面试 Demo，AlgoIDE 不应该只是一个 GUI。

它应该体现：

### C++

- Modern C++
- RAII
- Smart Pointer
- Interface / Polymorphism
- Multithreading
- Exception Safety

### Qt

- Signals / Slots
- Model/View
- QProcess
- QThread
- Qt Widgets
- Event Loop

### 系统

- Process Management
- Compiler
- Debugger
- GDB/MI
- File System
- Environment

### 软件工程

- CMake
- Git
- Unit Test
- CI/CD
- Documentation
- Modular Architecture

### 网络

- HTTP
- Session
- API Integration
- Provider Architecture

因此该项目最终应体现：

> **“我不仅会写 C++，还能够使用 C++ 完成一个完整的桌面软件工程。”**

---

# 35. 最终产品架构

```text
                         AlgoIDE
                            │
              ┌─────────────┴─────────────┐
              │                           │
          Presentation                 Core
              │                           │
       ┌──────┼───────┐          ┌────────┼────────┐
       │      │       │          │        │        │
   Problem  Editor  Debug      Problem  Compiler  Test
       │      │       │          │        │        │
       │      │       │          │        │        │
       │      │       │       Provider  Toolchain Runner
       │      │       │          │        │        │
       │      │       │          │        │        │
       └──────┴───────┴──────────┴────────┴────────┘
                                      │
                              Infrastructure
                                      │
                         ┌────────────┼────────────┐
                         │            │            │
                       SQLite       QProcess     Network
                         │            │            │
                         │        ┌───┴───┐        │
                         │        │       │        │
                         │       GCC     GDB    LeetCode
                         │
                         └──────── Local Workspace
```

---

# 36. 第一阶段开发原则

项目开发过程中坚持以下原则：

### 原则 1：先解决核心问题

不因为 AI、统计、社交等功能扩大 MVP。

### 原则 2：Native First

优先保证：

> C++ + Qt + Windows Native Experience

### 原则 3：Core 与 UI 解耦

所有核心能力都不能直接依赖 UI。

### 原则 4：Provider 化

题库、编译器、Debugger 等外部能力尽可能通过接口抽象。

### 原则 5：工具链自动化

用户不应该手动处理 GCC/GDB 配置。

### 原则 6：本地优先

只要不需要服务器完成的工作，就优先在本地完成。

### 原则 7：先闭环，再扩展

第一目标不是“功能很多”，而是：

```text
安装
 ↓
选题
 ↓
写代码
 ↓
运行
 ↓
测试
 ↓
提交
```

完整跑通。

---

# 37. V0.1 最终定义

如果把整个产品压缩成最小可行版本：

> **AlgoIDE V0.1 是一个基于 C++/Qt 的 Windows 原生算法练习 IDE，用户无需配置 VS Code、编译器和调试环境，即可登录题库、选择算法题、使用 C++ 编写代码，并通过内置 MinGW 在本地完成编译、运行、测试，最后将代码提交至在线题库。**

第一版**不需要 AI**。

第一版**不需要多语言**。

第一版**甚至不需要完整 Debugger**。

只需要把：

```text
安装
 ↓
登录
 ↓
选题
 ↓
写 C++
 ↓
MinGW 编译
 ↓
本地运行
 ↓
本地测试
 ↓
提交
```

这一条链做到足够顺畅。

这就是 AlgoIDE 最核心的产品闭环。

---

# 38. V0.1 里程碑计划

总周期建议 8-10 周（个人开发节奏，可按实际调整），每个里程碑都有可演示结果。

## M0：项目脚手架（第 1 周）

- 仓库初始化、CMake/Qt 工程骨架、CI、单元测试框架、代码规范；
- 验收：空窗口可构建，测试框架可运行。

## M1：题目系统与登录（第 2-3 周）

- LeetCodeProvider、Session 导入与加密存储、题目列表/详情/缓存；
- 验收：可登录并浏览、搜索题目；断网可浏览已缓存题目。

## M2：编辑器与本地编译运行（第 4-6 周）

- QScintilla 编辑器、Problem Workspace、Toolchain Manager、编译/运行引擎；
- 验收：选题 → 写代码 → Run 正常输出；死循环可被终止且 AlgoIDE 不崩溃。

## M3：本地测试与提交（第 7-8 周）

- 测试用例管理、结果对比、提交与判题轮询；
- 验收：Two Sum 全流程闭环（获得 AC 或可解释的 WA/CE）。

## M4：打磨与发布（第 9-10 周）

- 错误提示、日志、性能测量、NSIS 安装包、README 与截图；
- 验收：通过第 30 章全部 AC，安装包可在全新 Windows 环境跑通。

---

# 39. 功能需求清单（追踪矩阵）

| ID | 需求 | 优先级 | 对应章节 |
|---|---|---|---|
| FR-01 | 题库登录与会话管理 | P0 | 8.1.1 / 19 / 27 |
| FR-02 | 题目列表、搜索与筛选 | P0 | 8.1 |
| FR-03 | 题目详情与代码模板 | P0 | 8.1 |
| FR-04 | 题目离线缓存 | P0 | 8.1.1 / 19 |
| FR-05 | C++ 代码编辑（高亮/行号/查找替换等） | P0 | 8.2 / 22 |
| FR-06 | 自动保存与本地工作区 | P0 | 8.2 / 18 |
| FR-07 | 编译（Build / Build & Run、错误点击定位） | P0 | 8.3 |
| FR-08 | 本地运行（stdin/stdout/退出码/超时） | P0 | 8.4 |
| FR-09 | 本地测试（自动 main 驱动 + 示例/自定义用例 + 失败组统计） | P0 | 8.5 |
| FR-10 | 提交与判题结果展示 | P0 | 8.6 |
| FR-11 | Toolchain 检测与内置使用 | P0 | 16 / 17 |
| FR-12 | 设置与日志 | P0 | 25.4 |
| FR-13 | Debugger（GDB/MI） | P1 | 9.1 / 15 |
| FR-14 | 编辑器高级能力（自动补全、快捷键自定义） | P1 | 8.2 / 22 |
| FR-15 | 多语言 | P1 | 9.2 |
| FR-16 | 学习统计 | P2 | 31 V0.4 |
| FR-17 | AI 助手 | P2 | 10 / 31 V0.5 |
| FR-18 | 多题库 | P2 | 12 / 31 V1.0 |
| FR-19 | 本地运行适配（自动生成 main 并调用用户类跑算例） | P0 | 8.5.1 |
| FR-20 | 错误处理与恢复（网络 / Session / Toolchain / 提交 / 磁盘 / 判题超时） | P0 | 25.5 |
| FR-21 | 判题超时本地缓存与手动重新提交 | P0 | 8.6 |
| FR-22 | 系统托盘与网络/代理入口 | P1 | 25.5 |

---

# 40. 关键决策记录（ADR）

| 编号 | 决策项 | 备选方案 | 结论 | 理由 |
|---|---|---|---|---|
| ADR-01 | 题库站点 | A. 国际版；B. 中国版；C. 双端 | 中国版优先，预留双端切换 | 目标用户以中文学习者为主，中国版生态更贴合 |
| ADR-02 | 登录方式 | A. 密码登录；B. Cookie/Session 导入；C. 双通道；D. 内嵌浏览器登录 | 应用内 WebEngine 内嵌登录为唯一主通道（V1.1 修订，取代"浏览器链接导入 + 手动粘贴 Cookie"），不做密码登录 | 内嵌浏览器登录规避验证码与密码存储，无需用户手动复制/粘贴 Cookie，稳定性与体验最佳；登录态经 DPAPI 加密持久化，重启自动恢复 |
| ADR-03 | LeetCode 接入 | A. 官方 API；B. 网页接口模拟；C. 第三方库 | 官方 GraphQL + 网页接口，收敛在 LeetCodeProvider | 保持隔离，接口变化只改一个模块 |
| ADR-04 | 用户代码标准 | A. 固定 C++17；B. 跟随 LeetCode；C. 支持到 C++23 | 跟随 LeetCode 判题标准（当前 C++17） | 算法题不依赖高版本特性，与判题环境一致即可，避免版本差异 |
| ADR-05 | Toolchain 分发 | A. 安装包内置；B. 首次联网下载；C. 仅检测已有 | 内置为主 + 检测复用已有 | 兑现“安装即用”，同时尊重用户已有环境 |
| ADR-06 | 编辑器组件 | A. QPlainTextEdit；B. QScintilla；C. 自研 | 基于 QScintilla，需求不满足时继承重写扩展；回退 QPlainTextEdit + QSyntaxHighlighter | 最小工作量获得基础能力，同时保留按需深度定制空间 |
| ADR-07 | 编辑器能力插件化（V1.3 新增） | A. 高亮/补全硬编码在编辑器；B. Qt Plugin 插件体系（Q_PLUGIN_METADATA/QPluginLoader），内置插件随包分发；C. 引入 QScintilla | 采用 B：编辑器核心 + Qt 插件接口，高亮/补全为内置插件（动态库），与第三方插件同通道加载（TDD 6.13） | 参考 neovim"能力由内置插件交付"的思路，获得可扩展性（第三方可替换高亮/补全实现）且不引入 QScintilla 第三方依赖；插件缺失可退化为纯文本编辑 |
| ADR-07 | 本地用例来源 | A. 仅示例；B. 示例+自定义；C. 自动生成 | 示例 + 自定义，自动生成 P1 | 覆盖核心验证闭环，避免 P0 范围膨胀 |
| ADR-08 | 离线能力 | A. 完全在线；B. 缓存离线；C. 完全离线 | 题目缓存离线，提交需联网 | 保证“写代码/本地测试”不被网络阻断 |
| ADR-09 | 凭据存储 | 明文 / 常规加密 / DPAPI | DPAPI 加密，不存明文密码 | 最小化泄露风险，符合桌面应用惯例 |
| ADR-11 | 宿主与 UI 栈（V1.6，V1.7 修订） | A. 核心全插件化 + 一次换 QML 壳；B. 静态库核心 + 编辑器能力插件化 + **QML 逐步替换 View**；C. 立刻双栈重写 | 采用 B：核心不热卸载；前端可用 QML 分期换壳（P0 题目列表），Model/Service 仍为 C++ MVD | 热卸载核心无用户收益且扩大攻击面；整窗一次重写风险过高；MVD 已具备 `roleNames`，适合 QML 绑定 |
| ADR-12 | 会员内容社区版边界（V1.8 新增） | A. 登录会员可获取并缓存详情；B. 已知会员题只保留列表摘要与 VIP 标识，统一官方跳转；C. 从列表隐藏会员题 | 采用 B：不获取、展示、提交或读取会员题详情缓存，会员账号亦不例外；列表仍保留摘要，便于识别和跳转 | 采用保守内容边界，避免社区版复用或离线分发会员题面；不以登录态替代平台授权，也不将此技术措施视为零纠纷保证 |

---

# 41. 风险与合规

| 风险 | 影响 | 应对 |
|---|---|---|
| LeetCode 登录机制/接口变更 | 登录或提交不可用 | Provider 隔离；接口层集中适配；Cookie 导入兜底 |
| 账号风控与服务端限制 | 频繁提交被限流/封禁 | 限制提交频率与并发；提示用户遵守平台规则 |
| 平台服务条款（ToS） | 自动登录/提交可能受限 | 文档明示“仅供学习使用”，不做绕过验证码、反爬等行为 |
| 会员题及平台内容版权 | 未经许可获取、缓存或分发会员题面可能引发投诉、下架或其他纠纷 | 已知会员题仅保留摘要和 VIP 标识并跳转官方页面；不获取、展示、提交或缓存详情，旧缓存也阻断；发布前按平台最新条款与内容授权复核，必要时咨询法律专业人士 |
| 非官方项目关系 | 用户可能误认为平台官方产品或获得平台授权 | README、许可说明与关于页明示非官方、无隶属或背书关系；不使用平台官方名义背书 |
| QScintilla（GPL）许可 | 闭源分发受限 | 项目本身开源；若未来闭源则切换回退方案 |
| 内置 MinGW 体积过大 | 安装包臃肿 | 压缩分发、检测复用本机 Toolchain |
| 用户代码恶意/崩溃 | 主进程崩溃、资源耗尽 | Timeout + Process Kill + 进程隔离；后续加资源限制 |
| Session 泄露 | 账号被盗用 | DPAPI 加密、退出登录即清除、不落盘明文 |
| 离线缓存与在线数据不一致 | 题目/用例过期 | 每次在线获取刷新缓存并记录时间戳 |
| 判题结果延迟或超时 | 用户无法及时获知结果 | 每 1 分钟轮询、最多 5 次；超时保留本地记录并支持手动重新提交 |

上述会员内容策略是开源社区版的保守工程边界，不代表平台授权、法律审查结论或“绝无纠纷”的保证；公开发行前仍需独立复核平台条款、商标及第三方许可。

---

# 42. 附录：文档阅读指引

- 产品愿景与边界：第 1-4 章
- 用户与场景：第 5-7 章
- V0.1 功能范围：第 8 章
- 架构与技术决策：第 11-23 章、第 40 章
- 里程碑计划：第 38 章
- 功能需求追踪：第 39 章
- 验收口径：第 30 章
- 风险与合规：第 41 章
