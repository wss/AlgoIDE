# 内置工具链来源与许可定位

## 本次本机验证基线

来源为 WinLibs 个人构建：`gcc-16.2.0-mingw-w64ucrt-14.0.0-r3`，其中 GDB 为 18.1，MinGW-w64 为 14.0.0（UCRT、POSIX threads）。工具链自身的 `version_info.txt` 随包保留；升级工具链时必须同步更新本文件和许可审计，不能沿用旧版本清单。

原始二进制发行入口：https://winlibs.com/ 。AlgoIDE 安装包只剔除与 IDE 无关的额外语言前端、独立开发工具、文档和 Python 自测数据，不修改保留的第三方二进制内容。

## 对应版本源码入口

- GCC 16.2.0：https://github.com/gcc-mirror/gcc/tree/releases/gcc-16.2.0 ，官方发布入口：https://gcc.gnu.org/ 。
- GDB 18.1：https://sourceware.org/git/?p=binutils-gdb.git;a=tree;hb=gdb-18.1-release ，官方源码下载：https://sourceware.org/gdb/download/ 。
- MinGW-w64 v14.0.0：https://github.com/mingw-w64/mingw-w64/tree/v14.0.0 ，项目入口：https://www.mingw-w64.org/ 。
- WinLibs 版本信息中列出的 Binutils 快照及其他依赖：https://sourceware.org/git/binutils-gdb.git 与 `version_info.txt` 中的项目线索。

## 许可文件

- `gcc/`：GPL-3.0、GCC Runtime Library Exception 3.1 及相关库许可。
- `gdb/`：GDB／Binutils 的 GPL-3.0、相关 GPL／LGPL 文本。
- `mingw-w64/`：MinGW-w64 主许可（涵盖未单独标记的头文件）与 winpthreads 许可；头文件中单独标记的 Public Domain、BSD 或 LGPL 声明随头文件原样保留。
- `provenance.json`：上述文本的上游 URL 和 SHA-256，便于复核，不替代许可原文。
- 工具链自带的 `lib/python3.9/LICENSE.txt` 等其他组件声明继续原样保留。

本文件提供源码与许可定位，不构成对任意未来工具链、依赖或发布方式的合规保证。公开发行前，发布者仍需核对 WinLibs 实际构建配置、可能使用的补丁及所有保留二进制依赖的对应源码和许可义务。
