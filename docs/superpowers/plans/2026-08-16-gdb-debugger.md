# GDB Debugger 实现计划（V0.2）

> 规格：`docs/superpowers/specs/2026-08-16-gdb-debugger-design.md`  
> 本文件在规格批准后再按任务拆 PR。当前**不要**开始写 DebuggerService。

## 文件地图（预定）

- `src/core/toolchain_manager.*` — `debuggerPath()` / 探测 gdb
- `src/core/gdb_mi_session.h/.cpp` — MI 读写与解析
- `src/core/debugger_service.h/.cpp` — 状态机
- `src/ui/debug_panel.*` — 底栏页（或日后 QML 绑同一 model）
- `src/ui/code_editor_view.*` — 行号槽断点
- `tests/unit/test_gdb_mi.cpp` — Fake gdb 进程

## 任务（批准后执行）

1. 单测：解析一段固定的 `*stopped` MI 文本 → 结构体  
2. ToolchainManager 找 `gdb.exe`  
3. 调试专用编译 `-g -O0` → `build/main_debug.exe`  
4. DebuggerService start/stop + 代数取消  
5. 断点 UI + 栈/变量模型  
6. 文档：TDD 新开 6.14，PRD V0.2 状态改为进行中  

每步单独可测、可合并。
