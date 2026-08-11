cmake_minimum_required(VERSION 3.20)
project(AlgoIDE VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

# --- 工具链约定（TDD 4）：Windows 下须用与 Qt 预编译库 ABI 匹配的 MinGW ---
if(WIN32 AND MINGW)
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

option(ALGOIDE_BUILD_TESTS "构建单元测试" ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS Widgets)
include(cmake/Spdlog.cmake)

# ================= algoide_core：Core + Infrastructure（可独立测试） =================
add_library(algoide_core STATIC
  src/infra/log_service.h
  src/infra/log_service.cpp)
target_include_directories(algoide_core PUBLIC src)
target_link_libraries(algoide_core PUBLIC Qt6::Core spdlog::spdlog_header_only)
target_compile_definitions(algoide_core PUBLIC SPDLOG_HEADER_ONLY)

# ================= algoide_ui：UI 层 =================
add_library(algoide_ui STATIC
  src/ui/main_window.h
  src/ui/main_window.cpp)
target_include_directories(algoide_ui PUBLIC src)
target_link_libraries(algoide_ui PUBLIC algoide_core Qt6::Widgets)

# ================= algoide：可执行程序 =================
add_executable(algoide WIN32
  src/app/main.cpp
  src/app/application.h
  src/app/application.cpp)
target_link_libraries(algoide PRIVATE algoide_ui)

# ================= algoide_tests：单元测试 =================
if(ALGOIDE_BUILD_TESTS)
  include(cmake/GoogleTest.cmake)
  enable_testing()
  add_executable(algoide_tests
    tests/unit/test_main.cpp
    tests/unit/test_log_service.cpp)
  target_include_directories(algoide_tests PRIVATE src)
  target_link_libraries(algoide_tests PRIVATE algoide_core GTest::gtest_main)
  add_test(NAME algoide_tests COMMAND algoide_tests)
endif()
