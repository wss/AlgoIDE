# AlgoIDE GDB Debugger 设计（V0.2）

**日期：** 2026-08-16  
**状态：** 草案（未开工实现）  
**对齐：** PRD 9.1 / 15 章 / 里程碑 V0.2；TDD 将在开工前补 6.x DebuggerService

## 1. 目标

让用户在本地对 `solution.cpp` 做完整调试：断点、单步、调用栈、局部变量/监视，而不把 GDB 细节泄漏到 UI。

V0.1 边界不变：当前仍只提供编译错误、stdout/stderr、退出码。本文件是 V0.2 的规格，**不在本轮写调试器代码**。

## 2. 范围

**做：**

- 启动调试：用 `-g -O0` 编 `main.exe`，用捆绑 MinGW 的 `gdb.exe` 经 **GDB/MI** 附着/启动
- 断点：编辑器行号槽点击切换；按文件+行持久化到工作区（如 `debug.json` 或 `metadata.json` 旁）
- 运行控制：Continue / Pause（interrupt）/ Step Over / Step Into / Step Out / Stop
- 停在断点时：当前行高亮、调用栈列表、当前帧局部变量、Watch 表达式
- 超时/崩溃：沿用 ProcessEngine 超时；Stop 发 MI `-exec-abort` 再杀进程树

**不做（V0.2 第一刀）：**

- 反汇编、寄存器窗口、内存 dump、多线程切换（算法题单线程足够）
- 远程调试、core dump
- Python/Java 调试器
- 条件断点/日志断点（可作 V0.2.1）

## 3. 架构

```text
UI（底栏 Debug 页 + 编辑器槽）
  → DebuggerService（状态机，主线程信号）
    → GdbMiSession（解析 MI 记录，后台读 gdb stdout）
      → ProcessEngine 拉起 gdb.exe --interpreter=mi2 --quiet
        → inferior = workspace/build/main.exe
```

- UI **禁止**拼 MI 命令。只调 `DebuggerService::toggleBreakpoint(file,line)` 等。
- 未来换 LLDB 只换 Adapter，服务接口不变（PRD 15）。
- `gdb.exe` 与 `g++.exe` 同目录：`ToolchainManager` 增加 `debuggerPath()`（`binDir/gdb.exe`），检测失败则 Debug 按钮禁用并提示。

## 4. 状态机

```text
Idle → Compiling(-g -O0) → StartingGdb → Running
                ↘ Error
Running → Stopped（命中断点 / step 结束 / pause）
Stopped → Running（continue/step）
任意 → Idle（stop / gdb 退出 / 会话失效）
```

切题或重新编译：必须 `stop()`，避免旧 inferior 写 UI（与 SubmissionService 代数取消同类）。

## 5. 编译与 Job Object

- 调试编译标志：`-std=c++17 -g -O0 -pipe`（不要 `-O2`，否则行号对不上）。
- 与平时 Run 的 `main.exe` 可并存：调试产物建议 `build/main_debug.exe`，避免和 F6 抢同一个 exe。
- GDB 与 inferior 必须在同一 Windows Job 里，Stop/超时才能整树杀掉；MI interrupt 用 `-exec-interrupt`，失败再 Job kill。
- 仍 `-include algoide_stl.h`，不改 `solution.cpp`。

## 6. GDB/MI 命令基线

| 用户动作 | MI |
|---|---|
| 启动 | `-file-exec-and-symbols` + `-exec-run`（或 `gdb --args main_debug.exe`） |
| 断点 | `-break-insert --source solution.cpp --line N`（工作区相对路径） |
| 删除 | `-break-delete N` |
| Continue | `-exec-continue` |
| Pause | `-exec-interrupt` |
| Step over/into/out | `-exec-next` / `-exec-step` / `-exec-finish` |
| 栈 | `-stack-list-frames` |
| 局部 | `-stack-list-variables --thread 1 --frame K --simple-values` |
| Watch | `-data-evaluate-expression` |
| 退出 | `-gdb-exit` |

解析：`^done` / `^error` / `*stopped,reason="breakpoint-hit"` / `(gdb)` 提示符。不完整行缓冲拼包。

## 7. UI（可先 QWidget，QML 壳就绪后迁同一组 Model）

底栏增加 **Debug** 页（PRD 7.1 已预留位）：

- 工具条：开始调试 / 继续 / 暂停 / 单步 / 步入 / 步出 / 停止
- 调用栈：`QAbstractListModel`（level、函数、文件、行）
- 变量：帧局部 + Watch 两表
- 编辑器：行号槽红点；Stopped 时当前行高亮（复用 error line 机制，另色）

模型必须 `roleNames()` 完整，便于日后 QML `ListView` 直接绑，无需重写服务。

## 8. 测试

- 无 gdb.exe：`detect` 报 Broken，服务拒绝 start
- Fake GDB（可测进程打 MI 脚本）：命中断点 → 发出 `stopped` + 栈至少 1 帧
- Stop 后 gdb 与 inferior 均退出（无孤儿）
- 切题取消在途调试（代数）

## 9. 建议落地顺序

1. ToolchainManager 探测 gdb  
2. GdbMiSession + Fake 单测  
3. DebuggerService 状态机 + debug exe 编译  
4. 编辑器断点槽 + 底栏 Debug 页  
5. 变量/Watch  

每步可独立合并。
