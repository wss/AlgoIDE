# 查找 spdlog：
# 1) third_party/spdlog（见 third_party/README.md）
# 2) 本机预编译（CMAKE_PREFIX_PATH）
# 3) FetchContent 拉同版本 zip
#
# 上游：https://github.com/gabime/spdlog  @ v1.15.3
include(FetchContent)

set(_ALGOIDE_SPDLOG_SRC "${CMAKE_SOURCE_DIR}/third_party/spdlog")
if(EXISTS "${_ALGOIDE_SPDLOG_SRC}/CMakeLists.txt")
  message(STATUS "spdlog: 使用 third_party/spdlog")
  set(SPDLOG_BUILD_EXAMPLE OFF CACHE BOOL "" FORCE)
  set(SPDLOG_BUILD_TESTS OFF CACHE BOOL "" FORCE)
  set(SPDLOG_INSTALL OFF CACHE BOOL "" FORCE)
  add_subdirectory("${_ALGOIDE_SPDLOG_SRC}" "${CMAKE_BINARY_DIR}/_deps/spdlog-build"
                   EXCLUDE_FROM_ALL)
elseif(NOT TARGET spdlog::spdlog_header_only)
  find_package(spdlog QUIET CONFIG)
  if(TARGET spdlog::spdlog_header_only)
    message(STATUS "spdlog: 使用本机安装（header-only）")
    if(WIN32 AND MINGW)
      # 预编译 spdlog（MSVC 构建）的 config 可能携带 MSVC 专属编译选项
      set_property(TARGET spdlog::spdlog_header_only PROPERTY INTERFACE_COMPILE_OPTIONS "")
    endif()
  else()
    message(STATUS "spdlog: 未找到 third_party/本机安装，FetchContent 下载 v1.15.3")
    FetchContent_Declare(
      spdlog
      URL https://github.com/gabime/spdlog/archive/refs/tags/v1.15.3.zip
      DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
    set(SPDLOG_BUILD_EXAMPLE OFF CACHE BOOL "" FORCE)
    set(SPDLOG_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(spdlog)
  endif()
endif()

if(WIN32 AND MINGW AND TARGET spdlog::spdlog_header_only)
  # spdlog 的 CMake 对非 MSVC Windows 默认定义 SPDLOG_FWRITE_UNLOCKED，
  # 但 UCRT 版 MinGW 的 stdio.h 仅当 __MSVCRT_VERSION__ >= 0x800 时才声明
  # _fwrite_nolock，导致编译失败。取消该宏，回退到 flockfile/fwrite 实现。
  target_compile_options(spdlog::spdlog_header_only INTERFACE "-USPDLOG_FWRITE_UNLOCKED")
endif()
