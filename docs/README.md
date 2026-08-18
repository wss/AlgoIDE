# AlgoIDE 文档索引

本目录存放产品与技术文档。源码旁的协作约定见仓库根目录 [AGENTS.md](../AGENTS.md)；产品一句话与视觉原则见 [PRODUCT.md](../PRODUCT.md)。

## 正式文档

| 文件 | 说明 |
|---|---|
| [AlgoIDE 产品需求文档（PRD）.md](./AlgoIDE%20产品需求文档（PRD）.md) | 已评审定稿：范围、优先级、验收标准（AC）、架构决策（ADR） |
| [AlgoIDE 技术设计文档（TDD）.md](./AlgoIDE%20技术设计文档（TDD）.md) | 实现设计：模块边界、接口、数据模型、联调回填 |

两份文档均为 **中文 UTF-8**，文件名含全角字符与空格；请用编辑器或支持 UTF-8 的工具读写，避免用会改编码的终端重定向覆盖。

## 设计规格与实现计划（superpowers）

按主题拆分的短规格 / 计划，便于单次会话落地；**与 PRD/TDD 冲突时以 PRD/TDD 为准**。

```text
docs/superpowers/
├── specs/     设计规格（做什么、不做什么）
└── plans/     实现计划（分步任务）
```

近期主题举例：

| 主题 | specs | plans |
|---|---|---|
| GDB 调试 | `2026-08-16-gdb-debugger-design.md` | `2026-08-16-gdb-debugger.md` |
| 面板交互 | `2026-08-16-algoide-panel-interaction-design.md` | `2026-08-16-panel-interaction-p0.md` 等 |
| 瑞士风 UI | `2026-08-13-algoide-swiss-ui-design.md` | — |
| QML 迁移 | `2026-08-16-qml-ui-migration-design.md` | `2026-08-17-qml-ui-p0-problem-list.md` |

说明：QML 迁移已确认（ADR-11）：**逐步替换 View/Delegate**，核心仍为 C++ MVD；P0 为题目列表嵌板。编辑器与整窗换壳仍靠后。

## 阅读建议

1. 新同学：先读根目录 [README.md](../README.md) → [PRODUCT.md](../PRODUCT.md) → PRD 第 1 章与 ADR 摘要。
2. 改功能：先查 PRD 对应章节与 TDD 模块设计，再动手；涉及登录 / Run-Test / 提交 / 调试时尤其不要推翻已定 ADR。
3. 给 AI 代理：优先遵循 [AGENTS.md](../AGENTS.md) 的构建与文档约定。
