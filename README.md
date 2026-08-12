# AlgoIDE

> 安装 AlgoIDE，登录题库，直接开始刷题。

AlgoIDE 是一款面向算法学习者的轻量级原生桌面 IDE（Windows 10/11 x64）。
无需配置 VS Code、MinGW、PATH，安装登录后即可使用 C++ 编写算法题、本地编译运行测试，并提交到在线题库。

An install-and-go native Windows IDE for algorithm practice: pick a problem, write C++, build, run, test locally, and submit to LeetCode — no environment setup required.

## 技术栈

| 项 | 选型 |
|---|---|
| 语言 / GUI | C++20 / Qt 6.8 LTS (Widgets) |
| 构建 | CMake ≥ 3.20 + Ninja |
| 编译器（应用） | MSVC 2022（Qt WebEngine 在 Windows 仅提供 MSVC 预编译库） |
| 编译器（用户代码） | 内置 MinGW-w64 / GCC |
| 测试 | GoogleTest |
| 日志 | spdlog |

## 本机构建

```powershell
# 1. 准备好 Qt 6.8 msvc2022_64（含 WebEngine 模块）与 spdlog
# 2. 进入 VS2022 x64 开发环境后配置（WebEngine 仅 MSVC 可用）
cmd /c "call `"E:\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat`" && cmake -S . -B build-msvc -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_PREFIX_PATH=`"E:/CPPLibs/Qt/6.8.2/msvc2022_64;E:/CPPLibs/spdlog/release`" -DALGOIDE_BUILD_TESTS=ON"

cmake --build build-msvc     # 构建 algoide.exe
ctest --test-dir build-msvc --output-on-failure   # 运行单元测试（需把 Qt bin 加入 PATH）
```

## 目录结构

```text
src/
  app/       入口与组合根（Application 装配）
  ui/        Qt Widgets 界面
  core/      业务服务与接口
  infra/     Process / SQLite / 日志 / 安全存储
  providers/ LeetCodeProvider、WebEngine 登录（Cookie/Client/SessionManager/加密持久化）
  common/    数据结构、错误码、常量
tests/unit   单元测试（GoogleTest）
docs/        产品需求（PRD）与技术设计（TDD）文档
```

## 里程碑

- M0 脚手架（本里程碑）：CMake 骨架、CI、测试框架、日志、空窗口
- M1 题目与登录：LeetCodeProvider、WebEngine 内嵌登录（DPAPI 加密持久化，重启自动恢复）、题目列表/详情/缓存
- M2 编辑器与本地编译运行：QScintilla、Workspace、Toolchain、编译/运行引擎
- M3 本地测试与提交：测试驱动、结果比对、提交与判题轮询
- M4 打磨与发布：错误处理、性能测量、NSIS 安装包

详细设计见 [docs/AlgoIDE 技术设计文档（TDD）.md](docs/AlgoIDE%20技术设计文档（TDD）.md)。

## License

[GPL-3.0](LICENSE)
