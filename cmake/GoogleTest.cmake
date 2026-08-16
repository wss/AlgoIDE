# 查找 GoogleTest：
# 1) third_party/googletest（见 third_party/README.md）
# 2) 本机安装（CMAKE_PREFIX_PATH）
# 3) FetchContent 拉同版本 zip
#
# 上游：https://github.com/google/googletest  @ v1.16.0
include(FetchContent)

set(_ALGOIDE_GTEST_SRC "${CMAKE_SOURCE_DIR}/third_party/googletest")
if(EXISTS "${_ALGOIDE_GTEST_SRC}/CMakeLists.txt")
  message(STATUS "GoogleTest: 使用 third_party/googletest")
  set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
  set(BUILD_GMOCK ON CACHE BOOL "" FORCE)
  add_subdirectory("${_ALGOIDE_GTEST_SRC}" "${CMAKE_BINARY_DIR}/_deps/googletest-build"
                   EXCLUDE_FROM_ALL)
elseif(NOT TARGET GTest::gtest_main)
  find_package(GTest QUIET CONFIG)
  if(TARGET GTest::gtest_main)
    message(STATUS "GoogleTest: 使用本机安装")
  else()
    message(STATUS "GoogleTest: 未找到 third_party/本机安装，FetchContent 下载 v1.16.0")
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
      googletest
      URL https://github.com/google/googletest/archive/refs/tags/v1.16.0.zip
      DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
    FetchContent_MakeAvailable(googletest)
  endif()
endif()
