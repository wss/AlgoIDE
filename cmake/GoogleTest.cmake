# 查找 GoogleTest：优先本机安装（CMAKE_PREFIX_PATH），否则 FetchContent 拉源码。
include(FetchContent)

find_package(GTest QUIET CONFIG)
if(TARGET GTest::gtest_main)
  message(STATUS "GoogleTest: 使用本机安装")
else()
  message(STATUS "GoogleTest: 未找到本机安装，FetchContent 下载")
  set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.16.0.zip
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
  FetchContent_MakeAvailable(googletest)
endif()
