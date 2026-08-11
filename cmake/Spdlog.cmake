# 查找 spdlog：优先本机预编译安装（CMAKE_PREFIX_PATH），否则 FetchContent 拉源码。
# 本机：-DCMAKE_PREFIX_PATH="E:/CPPLibs/spdlog/release"
include(FetchContent)

find_package(spdlog QUIET CONFIG)
if(TARGET spdlog::spdlog_header_only)
  message(STATUS "spdlog: 使用本机安装（header-only）")
  if(WIN32 AND MINGW)
    # 预编译 spdlog（MSVC 构建）的 config 携带 MSVC 专属编译选项
    # （/Zc:__cplusplus，未加编译器 ID 保护），会污染 MinGW 构建，清空之。
    set_property(TARGET spdlog::spdlog_header_only PROPERTY INTERFACE_COMPILE_OPTIONS "")
  endif()
else()
  message(STATUS "spdlog: 未找到本机安装，FetchContent 下载")
  FetchContent_Declare(
    spdlog
    URL https://github.com/gabime/spdlog/archive/refs/tags/v1.15.3.zip
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
  set(SPDLOG_BUILD_EXAMPLE OFF CACHE BOOL "" FORCE)
  set(SPDLOG_BUILD_TESTS OFF CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(spdlog)
endif()

if(WIN32 AND MINGW)
  # spdlog 的 CMake 对非 MSVC Windows 默认定义 SPDLOG_FWRITE_UNLOCKED，
  # 但 UCRT 版 MinGW 的 stdio.h 仅当 __MSVCRT_VERSION__ >= 0x800 时才声明
  # _fwrite_nolock，导致编译失败。取消该宏，回退到 flockfile/fwrite 实现。
  target_compile_options(spdlog::spdlog_header_only INTERFACE "-USPDLOG_FWRITE_UNLOCKED")
endif()
