cmake_minimum_required(VERSION 3.20)
# 产品版本（SemVer）：只在发版时改这里并打 git tag vMAJOR.MINOR.PATCH。
# 日常功能推进不改版本号。未发版构建默认带 -dev 后缀（见 ALGOIDE_RELEASE）。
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
# 发版/打包时 -DALGOIDE_RELEASE=ON，版本串为 0.1.0；开发构建为 0.1.0-dev。
option(ALGOIDE_RELEASE "发版构建：版本串不加 -dev" OFF)
if(ALGOIDE_RELEASE)
  set(ALGOIDE_VERSION_STRING "${PROJECT_VERSION}")
else()
  set(ALGOIDE_VERSION_STRING "${PROJECT_VERSION}-dev")
endif()
configure_file(
  "${CMAKE_CURRENT_SOURCE_DIR}/src/common/algoide_version.h.in"
  "${CMAKE_BINARY_DIR}/generated/algoide_version.h"
  @ONLY)
message(STATUS "AlgoIDE 产品版本：${ALGOIDE_VERSION_STRING}")

find_package(Qt6 6.8 REQUIRED COMPONENTS
  Widgets Network Sql Concurrent Test WebEngineWidgets
  Quick Qml QuickControls2 QuickWidgets)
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
  src/core/settings_service.h
  src/core/settings_service.cpp
  src/core/gdb_mi.h
  src/core/gdb_mi.cpp
  src/core/gdb_mi_session.h
  src/core/gdb_mi_session.cpp
  src/core/debugger_service.h
  src/core/debugger_service.cpp
  src/core/debug_value_format.h
  src/core/debug_value_format.cpp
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
# WorkspaceManager / CompilerService 从随包资源取用 lc_support.h、algoide_stl.h（TDD 6.4.2 / 6.6）
target_compile_definitions(algoide_core PRIVATE ALGOIDE_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")

if(WIN32)
  # SecureStorage 使用 Windows DPAPI（CryptProtectData，TDD 6.1）
  target_link_libraries(algoide_core PRIVATE crypt32)
endif()

# ================= algoide_leetcode：登录会话状态机（不依赖 WebEngine） =================
# 会话持久化复用 algoide_core 的 SecureStorage（DPAPI）/ SqliteStore。
add_library(algoide_leetcode STATIC
  src/providers/leetcode/leetcode_session_types.h
  src/providers/leetcode/leetcode_client.h
  src/providers/leetcode/leetcode_client.cpp
  src/providers/leetcode/login_browser.h
  src/providers/leetcode/leetcode_session_manager.h
  src/providers/leetcode/leetcode_session_manager.cpp)
target_include_directories(algoide_leetcode PUBLIC src)
target_link_libraries(algoide_leetcode PUBLIC algoide_core Qt6::Core Qt6::Network
                                                spdlog::spdlog_header_only)
target_compile_definitions(algoide_leetcode PUBLIC SPDLOG_HEADER_ONLY)

# WebEngine 只进入按需加载的登录插件，主程序与其静态库均不链接 WebEngine。
# Windows 的 Qt WebEngine 仅提供 MSVC 预编译库，因此插件仍要求 MSVC 2022 kit。
qt_add_plugin(algoide_login_browser
  CLASS_NAME alg::lc::LoginBrowserPlugin
  src/providers/leetcode/login_browser_plugin.h
  src/providers/leetcode/login_browser_plugin.cpp)
target_include_directories(algoide_login_browser PRIVATE src)
target_link_libraries(algoide_login_browser PRIVATE algoide_core Qt6::Widgets
                                                    Qt6::WebEngineWidgets)
target_compile_definitions(algoide_login_browser PRIVATE SPDLOG_HEADER_ONLY)
set_target_properties(algoide_login_browser PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/plugins/login"
  LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/plugins/login")

if(WIN32 AND TARGET Qt6::windeployqt)
  # 主程序已无 WebEngine 依赖，必须单独扫描登录插件部署 Chromium 运行库。
  # 不传 --no-pdf：未安装 PDF 模块的 Qt 6.8.2 不支持该选项；qpdf 插件仍显式排除。
  add_custom_command(TARGET algoide_login_browser POST_BUILD
    COMMAND Qt6::windeployqt
            --no-translations --no-system-d3d-compiler
            --exclude-plugins qpdf
            --dir "${CMAKE_BINARY_DIR}"
            "$<TARGET_FILE:algoide_login_browser>"
    COMMENT "windeployqt: 部署登录插件的 WebEngine 运行库")
endif()

# ================= algoide_editor_plugin_api：编辑器插件 SDK（TDD 6.13） =================
# 纯接口头 + 跨插件值类型；插件 DLL 与主程序（经 algoide_ui）共同链接。
add_library(algoide_editor_plugin_api INTERFACE)
target_include_directories(algoide_editor_plugin_api INTERFACE src)
target_link_libraries(algoide_editor_plugin_api INTERFACE Qt6::Core Qt6::Gui)

# ================= algoide_editor_features：内置插件核心逻辑（可独立单测） =================
add_library(algoide_editor_features STATIC
  src/plugins/builtin/cpp_tokens.h
  src/plugins/builtin/cpp_highlighter.h
  src/plugins/builtin/cpp_highlighter.cpp
  src/plugins/builtin/cpp_completion_engine.h
  src/plugins/builtin/cpp_completion_engine.cpp)
target_include_directories(algoide_editor_features PUBLIC src)
target_link_libraries(algoide_editor_features PUBLIC algoide_editor_plugin_api Qt6::Gui)

# ================= 内置编辑器插件（动态库，随应用分发到 plugins/editor/） =================
qt_add_plugin(algoide_editor_cpp_highlight
  CLASS_NAME <no>
  src/plugins/builtin/cpp_highlight_plugin.h
  src/plugins/builtin/cpp_highlight_plugin.cpp)
target_link_libraries(algoide_editor_cpp_highlight PRIVATE algoide_editor_features)

qt_add_plugin(algoide_editor_cpp_completion
  CLASS_NAME <no>
  src/plugins/builtin/cpp_completion_plugin.h
  src/plugins/builtin/cpp_completion_plugin.cpp)
target_link_libraries(algoide_editor_cpp_completion PRIVATE algoide_editor_features)

# 插件收集目录（测试的 ALGOIDE_PLUGIN_DIR 与应用的部署源均指向这里；
# 避免直接扫 build 根——那里有 windeployqt 部署的 Qt DLL）
set(ALGOIDE_PLUGIN_COLLECT_DIR "${CMAKE_BINARY_DIR}/plugins/editor")
foreach(editor_plugin algoide_editor_cpp_highlight algoide_editor_cpp_completion)
  add_custom_command(TARGET ${editor_plugin} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "${ALGOIDE_PLUGIN_COLLECT_DIR}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "$<TARGET_FILE:${editor_plugin}>" "${ALGOIDE_PLUGIN_COLLECT_DIR}/"
    COMMENT "收集编辑器插件：${editor_plugin}")
endforeach()

# ================= algoide_ui：UI 层 =================
add_library(algoide_ui STATIC
  src/plugins/plugin_manager.h
  src/plugins/plugin_manager.cpp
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
  src/ui/qml_theme.h
  src/ui/qml_theme.cpp
  src/ui/smooth_corners.h
  src/ui/smooth_corners.cpp
  src/ui/smooth_item.h
  src/ui/smooth_item.cpp
  src/ui/smooth_widgets.h
  src/ui/smooth_widgets.cpp
  src/ui/problem_list_bridge.h
  src/ui/problem_detail_panel.h
  src/ui/problem_detail_panel.cpp
  src/ui/problem_detail_model.h
  src/ui/problem_detail_model.cpp
  src/ui/error_banner.h
  src/ui/error_banner.cpp
  src/ui/code_editor_view.h
  src/ui/code_editor_view.cpp
  src/ui/line_number_area.h
  src/ui/line_number_area.cpp
  src/ui/completion_popup.h
  src/ui/completion_popup.cpp
  src/ui/find_bar.h
  src/ui/find_bar.cpp
  src/ui/log_panel.h
  src/ui/log_panel.cpp
  src/ui/log_line_model.h
  src/ui/log_line_model.cpp
  src/ui/log_panel_bridge.h
  src/ui/debug_models.h
  src/ui/debug_models.cpp
  src/ui/debug_panel.h
  src/ui/debug_panel.cpp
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
  src/ui/submit_panel_bridge.h
  src/ui/output_panel.h
  src/ui/output_panel.cpp
  src/ui/output_text_model.h
  src/ui/output_text_model.cpp
  src/ui/output_panel_bridge.h
  src/ui/test_panel.h
  src/ui/test_panel.cpp
  src/ui/test_panel_bridge.h
  src/ui/status_bar.h
  src/ui/status_bar.cpp
  src/ui/toolchain_overlay.h
  src/ui/toolchain_overlay.cpp
  src/ui/settings_dialog.h
  src/ui/settings_dialog.cpp
  src/ui/settings_bridge.h
  src/ui/settings_bridge.cpp
  src/ui/about_dialog.h
  src/ui/about_dialog.cpp
  src/ui/about_model.h
  src/ui/about_model.cpp
  src/ui/debug_panel_bridge.h
  src/ui/status_bar_model.h
  src/ui/login_widget.h
  src/ui/login_widget.cpp
  src/resources/resources.qrc)
target_include_directories(algoide_ui PUBLIC src)
target_link_libraries(algoide_ui PUBLIC algoide_core algoide_leetcode algoide_editor_plugin_api
                                      algoide_editor_features
                                      Qt6::Widgets Qt6::Network
                                      Qt6::Quick Qt6::Qml Qt6::QuickControls2 Qt6::QuickWidgets)

# QML 模块（URI AlgoIDE）：题目列表等 View，资源前缀 /qt/qml/AlgoIDE/
set(QT_QML_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/qml")
qt_add_qml_module(algoide_ui
  URI AlgoIDE
  VERSION 1.0
  RESOURCE_PREFIX /qt/qml
  OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/qml/AlgoIDE"
  NO_PLUGIN
  QML_FILES
    qml/AlgoButton.qml
    qml/AlgoTextField.qml
    qml/AlgoCheckBox.qml
    qml/AlgoComboBox.qml
    qml/AlgoSpinBox.qml
    qml/AlgoRadio.qml
    qml/ProblemList.qml
    qml/ProblemDetail.qml
    qml/OutputText.qml
    qml/OutputPane.qml
    qml/LogView.qml
    qml/TestPane.qml
    qml/SubmitPane.qml
    qml/About.qml
    qml/SettingsPane.qml
    qml/DebugPane.qml
    qml/StatusBarPane.qml
)

# ================= algoide：可执行程序 =================
add_executable(algoide WIN32
  src/app/main.cpp
  src/app/application.h
  src/app/application.cpp)
target_link_libraries(algoide PRIVATE algoide_ui)
add_dependencies(algoide algoide_login_browser)
target_include_directories(algoide PRIVATE "${CMAKE_BINARY_DIR}/generated")


# 构建后自动部署 Qt 运行库到 exe 目录（windeployqt），保证双击即可运行
if(WIN32 AND TARGET Qt6::windeployqt)
  add_custom_command(TARGET algoide POST_BUILD
    COMMAND Qt6::windeployqt
            --no-translations
            --no-system-d3d-compiler
            --exclude-plugins qpdf
            --qmldir "${CMAKE_SOURCE_DIR}/qml"
            "$<TARGET_FILE:algoide>"
    COMMENT "windeployqt: 部署 Qt 运行库到 exe 目录")
endif()
add_custom_command(TARGET algoide POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${CMAKE_SOURCE_DIR}/LICENSE" "$<TARGET_FILE_DIR:algoide>/LICENSE"
  COMMENT "复制 LICENSE 到 exe 目录")

# 内置编辑器插件部署到 <exe>/plugins/editor（PluginManager 默认搜索路径，TDD 6.13）
if(TARGET algoide_editor_cpp_highlight)
  add_custom_command(TARGET algoide POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory
            "$<TARGET_FILE_DIR:algoide>/plugins/editor"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "$<TARGET_FILE:algoide_editor_cpp_highlight>"
            "$<TARGET_FILE_DIR:algoide>/plugins/editor/"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "$<TARGET_FILE:algoide_editor_cpp_completion>"
            "$<TARGET_FILE_DIR:algoide>/plugins/editor/"
    COMMENT "部署编辑器插件到 exe 目录")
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
    tests/unit/test_output_log_models.cpp
    tests/unit/test_test_submit_models.cpp
    tests/unit/test_about_model.cpp
    tests/unit/test_network_client.cpp
    tests/unit/test_leetcode_provider.cpp
    tests/unit/test_problem_service.cpp
    tests/unit/test_settings_service.cpp
    tests/unit/test_leetcode_cookie.cpp
    tests/unit/test_leetcode_session_manager.cpp
    tests/unit/test_leetcode_session_store.cpp
    tests/unit/test_login_widget.cpp
    tests/unit/test_main_window.cpp
    tests/unit/test_smooth_ui.cpp
    tests/unit/test_cpp_completion.cpp
    tests/unit/test_cpp_highlighter.cpp
    tests/unit/test_editor_plugin_manager.cpp
    tests/unit/test_code_editor.cpp
    tests/unit/test_gdb_mi.cpp
    tests/unit/test_debug_value_format.cpp)
  target_include_directories(algoide_tests PRIVATE src)
  target_link_libraries(algoide_tests PRIVATE algoide_core algoide_ui algoide_leetcode
                        algoide_editor_features GTest::gtest_main Qt6::Test Qt6::Network
                        Qt6::WebEngineWidgets)
  add_dependencies(algoide_tests algoide_login_browser)
  add_test(NAME algoide_tests COMMAND algoide_tests)
endif()

# ================= algoide_proc_child：ProcessEngine 测试辅助子进程 =================
add_executable(algoide_proc_child
  tests/unit/helpers/process_child_main.cpp)
target_link_libraries(algoide_proc_child PRIVATE Qt6::Core)

if(TARGET algoide_tests)
  # 定向构建测试目标时也必须重建辅助进程，避免运行遗留的旧测试二进制。
  add_dependencies(algoide_tests algoide_proc_child)
  target_compile_definitions(algoide_tests PRIVATE
    ALGOIDE_PROC_CHILD_PATH="$<TARGET_FILE:algoide_proc_child>"
    ALGOIDE_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
    ALGOIDE_PLUGIN_DIR="${ALGOIDE_PLUGIN_COLLECT_DIR}")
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

# ================= 安装包与内置工具链（AC-01 / ADR-05，审计修复 H1） =================
include(cmake/Packaging.cmake)
