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

find_package(Qt6 6.8 REQUIRED COMPONENTS Widgets Network Sql Concurrent Test WebEngineWidgets)
include(cmake/Spdlog.cmake)

# ================= algoide_core：Core + Infrastructure（可独立测试） =================
add_library(algoide_core STATIC
  src/infra/log_service.h
  src/infra/log_service.cpp
  src/infra/sqlite_store.h
  src/infra/sqlite_store.cpp
  src/infra/network_client.h
  src/infra/network_client.cpp
  src/infra/secure_storage.h
  src/infra/secure_storage.cpp
  src/infra/process_engine.h
  src/infra/process_engine.cpp
  src/infra/task_executor.h
  src/core/problem_provider.h
  src/core/problem_cache.h
  src/core/problem_cache.cpp
  src/core/workspace_manager.h
  src/core/workspace_manager.cpp
  src/core/toolchain_manager.h
  src/core/toolchain_manager.cpp
  src/core/compile_error.h
  src/core/test_driver/signature_parser.h
  src/core/test_driver/signature_parser.cpp
  src/core/test_driver/type_codec_spec.h
  src/core/test_driver/type_codec_spec.cpp
  src/core/test_driver/test_driver_generator.h
  src/core/test_driver/test_driver_generator.cpp
  src/core/compiler_service.h
  src/core/compiler_service.cpp
  src/core/runner_engine.h
  src/core/runner_engine.cpp
  src/core/test_engine.h
  src/core/test_engine.cpp
  src/core/submission_service.h
  src/core/submission_service.cpp
  src/core/problem_service.h
  src/core/problem_service.cpp
  src/providers/leetcode/leetcode_dto.h
  src/providers/leetcode/leetcode_dto.cpp
  src/providers/leetcode/leetcode_provider.h
  src/providers/leetcode/leetcode_provider.cpp
  # 结构化 Cookie 与会话存储不依赖 WebEngine（仅 Qt Network/Core/Sql + DPAPI），
  # 归入 algoide_core 以便 leetcode_probe 复用应用会话解密（M3 联调）。
  src/providers/leetcode/leetcode_cookie.h
  src/providers/leetcode/leetcode_cookie.cpp
  src/providers/leetcode/leetcode_session_store.h
  src/providers/leetcode/leetcode_session_store.cpp)
target_include_directories(algoide_core PUBLIC src)
target_link_libraries(algoide_core PUBLIC Qt6::Core Qt6::Network Qt6::Concurrent Qt6::Sql spdlog::spdlog_header_only)
target_compile_definitions(algoide_core PUBLIC SPDLOG_HEADER_ONLY)
# WorkspaceManager 从随包资源分发 lc_support.h 到工作区（TDD 6.4.2）
target_compile_definitions(algoide_core PRIVATE ALGOIDE_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")

if(WIN32)
  # SecureStorage 使用 Windows DPAPI（CryptProtectData，TDD 6.1）
  target_link_libraries(algoide_core PRIVATE crypt32)
endif()

# ================= algoide_leetcode：WebEngine 登录（TDD 6.1 唯一主通道） =================
# 注意：Qt WebEngine 在 Windows 只提供 MSVC 预编译库（官方不发行 MinGW 版），
# 因此本目标及其调用方必须以 MSVC（Qt msvc2022_64）构建。
# 会话持久化（Phase 8）复用 algoide_core 的 SecureStorage（DPAPI）/ SqliteStore。
add_library(algoide_leetcode STATIC
  src/providers/leetcode/leetcode_session_types.h
  src/providers/leetcode/leetcode_client.h
  src/providers/leetcode/leetcode_client.cpp
  src/providers/leetcode/leetcode_session_manager.h
  src/providers/leetcode/leetcode_session_manager.cpp)
target_include_directories(algoide_leetcode PUBLIC src)
target_link_libraries(algoide_leetcode PUBLIC algoide_core Qt6::Core Qt6::Network
                                                Qt6::WebEngineWidgets
                                                spdlog::spdlog_header_only)
target_compile_definitions(algoide_leetcode PUBLIC SPDLOG_HEADER_ONLY)

# ================= algoide_ui：UI 层 =================
add_library(algoide_ui STATIC
  src/ui/main_window.h
  src/ui/main_window.cpp
  src/ui/theme_palette.h
  src/ui/theme_style.h
  src/ui/theme_style.cpp
  src/ui/problem_list_model.h
  src/ui/problem_list_model.cpp
  src/ui/problem_filter_model.h
  src/ui/problem_filter_model.cpp
  src/ui/problem_item_delegate.h
  src/ui/problem_item_delegate.cpp
  src/ui/problems_panel.h
  src/ui/problems_panel.cpp
  src/ui/problem_detail_panel.h
  src/ui/problem_detail_panel.cpp
  src/ui/error_banner.h
  src/ui/error_banner.cpp
  src/ui/code_editor_view.h
  src/ui/code_editor_view.cpp
  src/ui/error_list_model.h
  src/ui/error_list_model.cpp
  src/ui/test_result_list_model.h
  src/ui/test_result_list_model.cpp
  src/ui/case_list_model.h
  src/ui/case_list_model.cpp
  src/ui/case_edit_dialog.h
  src/ui/case_edit_dialog.cpp
  src/ui/submit_list_model.h
  src/ui/submit_list_model.cpp
  src/ui/submit_panel.h
  src/ui/submit_panel.cpp
  src/ui/output_panel.h
  src/ui/output_panel.cpp
  src/ui/test_panel.h
  src/ui/test_panel.cpp
  src/ui/status_bar.h
  src/ui/status_bar.cpp
  src/ui/toolchain_overlay.h
  src/ui/toolchain_overlay.cpp
  src/ui/login_widget.h
  src/ui/login_widget.cpp
  src/resources/resources.qrc)
target_include_directories(algoide_ui PUBLIC src)
target_link_libraries(algoide_ui PUBLIC algoide_core algoide_leetcode Qt6::Widgets)

# ================= algoide：可执行程序 =================
add_executable(algoide WIN32
  src/app/main.cpp
  src/app/application.h
  src/app/application.cpp)
target_link_libraries(algoide PRIVATE algoide_ui)

# 构建后自动部署 Qt 运行库到 exe 目录（windeployqt），保证双击即可运行
if(WIN32 AND TARGET Qt6::windeployqt)
  add_custom_command(TARGET algoide POST_BUILD
    COMMAND Qt6::windeployqt
            --no-translations
            --no-system-d3d-compiler
            "$<TARGET_FILE:algoide>"
    COMMENT "windeployqt: 部署 Qt 运行库到 exe 目录")
endif()

# ================= algoide_tests：单元测试 =================
if(ALGOIDE_BUILD_TESTS)
  include(cmake/GoogleTest.cmake)
  enable_testing()
  add_executable(algoide_tests
    tests/unit/test_main.cpp
    tests/unit/test_log_service.cpp
    tests/unit/test_sqlite_store.cpp
    tests/unit/test_problem_cache.cpp
    tests/unit/test_secure_storage.cpp
    tests/unit/test_process_engine.cpp
    tests/unit/test_toolchain_manager.cpp
    tests/unit/test_workspace_manager.cpp
    tests/unit/test_signature_parser.cpp
    tests/unit/test_driver_generator.cpp
    tests/unit/test_lc_support.cpp
    tests/unit/test_driver_integration.cpp
    tests/unit/test_m2_models.cpp
    tests/unit/test_compiler_service.cpp
    tests/unit/test_runner_engine.cpp
    tests/unit/test_test_engine.cpp
    tests/unit/test_submission_service.cpp
    tests/unit/test_leetcode_dto.cpp
    tests/unit/test_problem_models.cpp
    tests/unit/test_network_client.cpp
    tests/unit/test_leetcode_provider.cpp
    tests/unit/test_problem_service.cpp
    tests/unit/test_leetcode_cookie.cpp
    tests/unit/test_leetcode_session_manager.cpp
    tests/unit/test_leetcode_session_store.cpp
    tests/unit/test_login_widget.cpp)
  target_include_directories(algoide_tests PRIVATE src)
  target_link_libraries(algoide_tests PRIVATE algoide_core algoide_ui algoide_leetcode
                        GTest::gtest_main Qt6::Test Qt6::Network)
  add_test(NAME algoide_tests COMMAND algoide_tests)
endif()

# ================= algoide_proc_child：ProcessEngine 测试辅助子进程 =================
add_executable(algoide_proc_child
  tests/unit/helpers/process_child_main.cpp)
target_link_libraries(algoide_proc_child PRIVATE Qt6::Core)

if(TARGET algoide_tests)
  target_compile_definitions(algoide_tests PRIVATE
    ALGOIDE_PROC_CHILD_PATH="$<TARGET_FILE:algoide_proc_child>"
    ALGOIDE_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
endif()

# ================= algoide-probe：LeetCode 接口联调探测工具（TDD 6.2.2 工作包） =================
# 链接 algoide_core：--use-app-session 经 SqliteStore + SecureStorage(DPAPI) 解密应用会话。
add_executable(algoide-probe
  tools/leetcode_probe/main.cpp)
target_link_libraries(algoide-probe PRIVATE algoide_core Qt6::Core Qt6::Network)

if(WIN32 AND TARGET Qt6::windeployqt)
  add_custom_command(TARGET algoide-probe POST_BUILD
    COMMAND Qt6::windeployqt
            --no-translations
            --no-system-d3d-compiler
            "$<TARGET_FILE:algoide-probe>"
    COMMENT "windeployqt: 部署 Qt 运行库到 probe exe 目录")
endif()
