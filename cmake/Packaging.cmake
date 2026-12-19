# ================= 安装包与内置工具链（AC-01 / ADR-05） =================
# - algoide.exe + Qt 运行库（windeployqt）+ 内置编辑器插件 + LICENSE；
# - 可选内置 MinGW-w64（ALGOIDE_BUNDLE_TOOLCHAIN，根目录 ALGOIDE_MINGW_ROOT 或 PATH）；
# - CPack：检测到 Qt IFW（binarycreator）则同时生成 IFW 安装包 + ZIP；否则仅 ZIP。
#   本轮不做 MaintenanceTool 在线升级仓库。
option(ALGOIDE_BUNDLE_TOOLCHAIN "随安装包内置 MinGW-w64 工具链（安装即用）" ON)
set(ALGOIDE_MINGW_ROOT "" CACHE PATH "MinGW-w64 根目录（含 bin/g++.exe；留空则从 PATH 自动探测）")

function(alg_find_mingw_root out_var)
  if(ALGOIDE_MINGW_ROOT)
    set(${out_var} "${ALGOIDE_MINGW_ROOT}" PARENT_SCOPE)
    return()
  endif()
  find_program(ALGOIDE_GXX g++ HINTS "$ENV{PATH}")
  if(ALGOIDE_GXX)
    get_filename_component(_gxx_bin "${ALGOIDE_GXX}" DIRECTORY)
    get_filename_component(_gxx_root "${_gxx_bin}" DIRECTORY)
    set(${out_var} "${_gxx_root}" PARENT_SCOPE)
  else()
    set(${out_var} "" PARENT_SCOPE)
  endif()
endfunction()

include(GNUInstallDirs)
install(TARGETS algoide RUNTIME DESTINATION . COMPONENT App)
install(TARGETS algoide_login_browser
        RUNTIME DESTINATION plugins/login COMPONENT App
        LIBRARY DESTINATION plugins/login COMPONENT App)
install(FILES
  "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE"
  "${CMAKE_CURRENT_SOURCE_DIR}/THIRD_PARTY_NOTICES.md"
  DESTINATION . COMPONENT App)
install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/licenses/"
        DESTINATION licenses COMPONENT App)

# 安装期 windeployqt：分别扫描主程序与登录插件；WebEngine 运行库统一放安装前缀。
# 不传 --no-pdf：未安装 PDF 模块的 Qt 6.8.2 不支持该选项；qpdf 插件仍显式排除。
if(WIN32 AND TARGET Qt6::windeployqt)
  install(CODE "
    execute_process(COMMAND \"$<TARGET_FILE:Qt6::windeployqt>\"
      --no-translations --no-system-d3d-compiler
      --exclude-plugins qpdf
      --qmldir \"${CMAKE_CURRENT_SOURCE_DIR}/qml\"
      \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/algoide.exe\"
      RESULT_VARIABLE _algoide_deploy_result)
    if(NOT _algoide_deploy_result EQUAL 0)
      message(FATAL_ERROR \"主程序 Qt 运行库部署失败：\${_algoide_deploy_result}\")
    endif()
    execute_process(COMMAND \"$<TARGET_FILE:Qt6::windeployqt>\"
      --no-translations --no-system-d3d-compiler
      --exclude-plugins qpdf
      --dir \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}\"
      \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/plugins/login/algoide_login_browser.dll\"
      RESULT_VARIABLE _algoide_login_deploy_result)
    if(NOT _algoide_login_deploy_result EQUAL 0)
      message(FATAL_ERROR \"登录插件 WebEngine 运行库部署失败：\${_algoide_login_deploy_result}\")
    endif()
  " COMPONENT App)
endif()

# 内置编辑器插件（TDD 6.13：与第三方插件同通道，PluginManager 扫描 <exe>/plugins/editor）
if(TARGET algoide_editor_cpp_highlight)
  install(FILES
    "$<TARGET_FILE:algoide_editor_cpp_highlight>"
    "$<TARGET_FILE:algoide_editor_cpp_completion>"
    DESTINATION plugins/editor
    COMPONENT App)
endif()

set(_algoide_has_toolchain FALSE)
if(ALGOIDE_BUNDLE_TOOLCHAIN)
  alg_find_mingw_root(ALGOIDE_MINGW_DETECTED)
  if(ALGOIDE_MINGW_DETECTED AND EXISTS "${ALGOIDE_MINGW_DETECTED}/bin/g++.exe")
    # 只分发 IDE 需要的 C++ 编译、链接和 GDB 调试能力，不搬运完整 WinLibs 开发套件。
    # 保留 gcc/g++、binutils、标准库、lto1、GDB、Python DLL/标准库/pretty printer。
    # 删除额外语言前端、独立构建/文档/静态分析工具和 Python 自测数据；不修改第三方二进制。
    install(DIRECTORY "${ALGOIDE_MINGW_DETECTED}/" DESTINATION toolchains/mingw
            COMPONENT Toolchain
            PATTERN "share/cmake-*" EXCLUDE
            PATTERN "share/man" EXCLUDE
            PATTERN "share/info" EXCLUDE
            PATTERN "share/doc" EXCLUDE
            PATTERN "lib/python3.9/test" EXCLUDE
            PATTERN "include/python3.9" EXCLUDE
            PATTERN "lib/libpython*.a" EXCLUDE
            PATTERN "install-tools" EXCLUDE
            PATTERN "cc1.exe" EXCLUDE
            PATTERN "cc1obj.exe" EXCLUDE
            PATTERN "cc1objplus.exe" EXCLUDE
            PATTERN "f951.exe" EXCLUDE
            PATTERN "gfortran.exe" EXCLUDE
            PATTERN "lto-dump.exe" EXCLUDE
            PATTERN "cmake.exe" EXCLUDE
            PATTERN "cmcldeps.exe" EXCLUDE
            PATTERN "cpack.exe" EXCLUDE
            PATTERN "ctest.exe" EXCLUDE
            PATTERN "ninja.exe" EXCLUDE
            PATTERN "doxygen.exe" EXCLUDE
            PATTERN "ccache.exe" EXCLUDE
            PATTERN "cppcheck.exe" EXCLUDE
            PATTERN "ctags.exe" EXCLUDE
            PATTERN "readtags.exe" EXCLUDE
            PATTERN "premake5.exe" EXCLUDE
            PATTERN "pkgconf.exe" EXCLUDE
            PATTERN "pexports.exe" EXCLUDE
            PATTERN "ntldd.exe" EXCLUDE
            PATTERN "wl-*.exe" EXCLUDE
            PATTERN "yasm.exe" EXCLUDE
            PATTERN "ytasm.exe" EXCLUDE
            PATTERN "vsyasm.exe" EXCLUDE
            PATTERN "nasm.exe" EXCLUDE
            PATTERN "ndisasm.exe" EXCLUDE
            PATTERN "jwasm.exe" EXCLUDE
            PATTERN "dos2unix.exe" EXCLUDE
            PATTERN "unix2dos.exe" EXCLUDE
            PATTERN "mac2unix.exe" EXCLUDE
            PATTERN "unix2mac.exe" EXCLUDE)
    set(_algoide_has_toolchain TRUE)
    message(STATUS "打包内置工具链：${ALGOIDE_MINGW_DETECTED}")
  else()
    message(WARNING "未找到 MinGW-w64 根目录（ALGOIDE_MINGW_ROOT 未设置且 PATH 无 g++），"
                    "安装包将不含内置工具链；可 -DALGOIDE_MINGW_ROOT=... 指定")
  endif()
endif()

# CPack：ZIP 便携包始终生成；有 Qt IFW 时另出安装向导。
# 发版请用 -DALGOIDE_RELEASE=ON 配置后再 --target package，并固定 ALGOIDE_MINGW_ROOT。
set(CPACK_PACKAGE_NAME "AlgoIDE")
set(CPACK_PACKAGE_VENDOR "AlgoIDE")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY
    "AlgoIDE Preview：登录题库、选择题目、编写 C++17、运行测试、提交判题与调试，一站式完成刷题流程。")
set(CPACK_PACKAGE_INSTALL_DIRECTORY "AlgoIDE Preview")
set(CPACK_PACKAGE_FILE_NAME "AlgoIDE-${PROJECT_VERSION}-win64")
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE")
set(ALGOIDE_IFW_ASSET_DIR "${CMAKE_CURRENT_SOURCE_DIR}/cmake/ifw-assets")
set(ALGOIDE_IFW_BANNER "${ALGOIDE_IFW_ASSET_DIR}/banner.png")
set(ALGOIDE_IFW_LOGO "${ALGOIDE_IFW_ASSET_DIR}/logo.png")
set(ALGOIDE_IFW_WATERMARK "${ALGOIDE_IFW_ASSET_DIR}/watermark.png")
set(ALGOIDE_IFW_WINDOW_ICON "${ALGOIDE_IFW_ASSET_DIR}/window_icon.png")
set(ALGOIDE_IFW_STYLE_SHEET "${ALGOIDE_IFW_ASSET_DIR}/installer.qss")
set(ALGOIDE_IFW_CONTROL_SCRIPT "${ALGOIDE_IFW_ASSET_DIR}/controller.qs")
set(CPACK_ARCHIVE_COMPONENT_INSTALL OFF)
if(_algoide_has_toolchain)
  set(CPACK_COMPONENTS_ALL App Toolchain)
else()
  set(CPACK_COMPONENTS_ALL App)
endif()
include(CPackComponent)
cpack_add_component(App DISPLAY_NAME "AlgoIDE" REQUIRED)
if(_algoide_has_toolchain)
  cpack_add_component(Toolchain DISPLAY_NAME "MinGW-w64 toolchain")
endif()

set(CPACK_GENERATOR "ZIP")
# 探测 Qt IFW：优先 QTIFWDIR；再扫当前 Qt SDK 与常见默认安装前缀（无个人盘符）。
# Qt6_DIR 形如 <SDK>/<version>/<kit>/lib/cmake/Qt6，向上五级即 SDK 根。
get_filename_component(_algoide_qt_sdk_root "${Qt6_DIR}/../../../../.." ABSOLUTE)
file(GLOB _algoide_ifw_bins
  "${_algoide_qt_sdk_root}/Tools/QtInstallerFramework/*/bin"
  "C:/Qt/Tools/QtInstallerFramework/*/bin")
find_program(ALGOIDE_BINARYCREATOR NAMES binarycreator binarycreator.exe
  HINTS
    "$ENV{QTIFWDIR}/bin"
    ${_algoide_ifw_bins}
)
if(ALGOIDE_BINARYCREATOR)
  list(INSERT CPACK_GENERATOR 0 IFW)
  get_filename_component(_ifw_bin "${ALGOIDE_BINARYCREATOR}" DIRECTORY)
  get_filename_component(CPACK_IFW_ROOT "${_ifw_bin}" DIRECTORY)
  set(CPACK_IFW_PACKAGE_TITLE "AlgoIDE Preview")
  set(CPACK_IFW_PACKAGE_PUBLISHER "AlgoIDE")
  set(CPACK_IFW_PACKAGE_WIZARD_STYLE "Modern")
  set(CPACK_IFW_PACKAGE_WIZARD_DEFAULT_WIDTH 680)
  set(CPACK_IFW_PACKAGE_WIZARD_DEFAULT_HEIGHT 520)
  set(CPACK_IFW_PACKAGE_WIZARD_SHOW_PAGE_LIST OFF)
  if(EXISTS "${ALGOIDE_IFW_BANNER}")
    set(CPACK_IFW_PACKAGE_BANNER "${ALGOIDE_IFW_BANNER}")
  endif()
  if(EXISTS "${ALGOIDE_IFW_LOGO}")
    set(CPACK_IFW_PACKAGE_LOGO "${ALGOIDE_IFW_LOGO}")
  endif()
  if(EXISTS "${ALGOIDE_IFW_WATERMARK}")
    set(CPACK_IFW_PACKAGE_WATERMARK "${ALGOIDE_IFW_WATERMARK}")
  endif()
  if(EXISTS "${ALGOIDE_IFW_WINDOW_ICON}")
    set(CPACK_IFW_PACKAGE_WINDOW_ICON "${ALGOIDE_IFW_WINDOW_ICON}")
  endif()
  if(EXISTS "${ALGOIDE_IFW_STYLE_SHEET}")
    set(CPACK_IFW_PACKAGE_STYLE_SHEET "${ALGOIDE_IFW_STYLE_SHEET}")
  endif()
  if(EXISTS "${ALGOIDE_IFW_CONTROL_SCRIPT}")
    set(CPACK_IFW_PACKAGE_CONTROL_SCRIPT "${ALGOIDE_IFW_CONTROL_SCRIPT}")
  endif()
  set(CPACK_IFW_PACKAGE_TITLE_COLOR "#7FB7FF")
  set(CPACK_IFW_PACKAGE_RUN_PROGRAM "@TargetDir@/algoide.exe")
  set(CPACK_IFW_PACKAGE_RUN_PROGRAM_DESCRIPTION "Launch AlgoIDE after installation")
  if(CMAKE_BUILD_TYPE STREQUAL "Debug" OR CMAKE_BUILD_TYPE STREQUAL "RelWithDebInfo")
    message(WARNING "当前为 ${CMAKE_BUILD_TYPE} 构建：安装包会附带调试控制台行为与 *d.dll。"
                    "对外发版请 -DCMAKE_BUILD_TYPE=Release -DALGOIDE_RELEASE=ON 后重新 package。")
  endif()
  message(STATUS "打包生成器：IFW（${ALGOIDE_BINARYCREATOR}）+ ZIP")
else()
  message(STATUS "打包生成器：ZIP 便携包（未检测到 Qt IFW binarycreator；"
                 "安装 Qt Installer Framework 后可生成 .exe 安装向导）")
endif()
include(CPack)
if(ALGOIDE_BINARYCREATOR)
  include(CPackIFW)
  cpack_ifw_configure_component(App
    NAME com.algoide.app
    DISPLAY_NAME "AlgoIDE 主程序"
    DESCRIPTION "AlgoIDE 主程序与运行时：题库浏览、编辑器、运行测试、提交判题、调试，以及所需 Qt 运行库。"
    LICENSES "GPL-3.0" "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE"
             "Third-party" "${CMAKE_CURRENT_SOURCE_DIR}/THIRD_PARTY_NOTICES.md"
    VERSION ${PROJECT_VERSION}
    ESSENTIAL FORCED_INSTALLATION)
  if(_algoide_has_toolchain)
    cpack_ifw_configure_component(Toolchain
      NAME com.algoide.toolchain
      DISPLAY_NAME "MinGW-w64 工具链（可选）"
      DESCRIPTION "为本机未预装编译环境的用户提供 g++ / gdb 等工具链。若你已具备可用工具链，可取消勾选以减小安装体积。"
      LICENSES "GPL-3.0" "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE"
      DEFAULT TRUE
      VERSION ${PROJECT_VERSION})
  endif()
endif()
