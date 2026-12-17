# 第三方依赖（third_party）

本目录集中声明 AlgoIDE 直接引用的开源库，并在 GitHub 上提供**一键跳转到上游仓库**的入口。
源码默认 **不入库**（体积大、与版本标签对齐即可）；克隆本仓库后按下方命令拉到本目录，CMake 会优先使用。

**不要把 Qt 完整源码放进本仓库**（须与本机 MSVC kit / 官方预编译包匹配）。

## 依赖一览

| 库 | 用途 | 上游仓库 | 固定版本 | 本机路径 |
|---|---|---|---|---|
| spdlog | 滚动文件日志 | https://github.com/gabime/spdlog | v1.15.3 | `third_party/spdlog/` |
| GoogleTest | 单元测试 | https://github.com/google/googletest | v1.16.0 | `third_party/googletest/` |
| Qt 6.8 LTS | GUI / WebEngine / SQL 等 | https://github.com/qt/qt5 （官方发行包） | 6.8.x msvc2022_64 | 系统安装，不入库 |

## 拉取到本目录

PowerShell（仓库根目录）：

```powershell
./third_party/fetch-deps.ps1
```

或手动：

```bash
git clone --depth 1 --branch v1.15.3 https://github.com/gabime/spdlog.git third_party/spdlog
git clone --depth 1 --branch v1.16.0 https://github.com/google/googletest.git third_party/googletest
```

## CMake 查找顺序

`cmake/Spdlog.cmake` / `cmake/GoogleTest.cmake`：

1. 存在 `third_party/<lib>/CMakeLists.txt` → `add_subdirectory`
2. 否则 `find_package`（`CMAKE_PREFIX_PATH` 本机预编译）
3. 否则 `FetchContent` 下载同版本 zip（未克隆时 CI / 本机仍可编）

本机 Qt + 预编译 spdlog 示例（路径按本机替换）：

```text
-DCMAKE_PREFIX_PATH="<Qt>/6.8.2/msvc2022_64;<spdlog>/release"
```

## License 提示

| 库 | 许可 |
|---|---|
| spdlog | MIT |
| GoogleTest | BSD-3-Clause |
| Qt | LGPL / 商业（按安装授权） |

AlgoIDE 本体为 GPL-3.0；分发时请一并满足各依赖许可要求。Qt WebEngine 的 Chromium 依赖、可选 MinGW-w64 工具链、对应源码获取方式和平台内容边界，详见根目录 `THIRD_PARTY_NOTICES.md`；随包许可原文位于 `licenses/`。
