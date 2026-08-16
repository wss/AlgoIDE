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
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE" DESTINATION . COMPONENT App)

# 安装期 windeployqt：把 Qt 运行库部署进安装前缀（CPack 打包时同样生效）
if(WIN32 AND TARGET Qt6::windeployqt)
  install(CODE "
    execute_process(COMMAND \"$<TARGET_FILE:Qt6::windeployqt>\"
      --no-translations --no-system-d3d-compiler
      \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/algoide.exe\")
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
    install(DIRECTORY "${ALGOIDE_MINGW_DETECTED}/" DESTINATION toolchains/mingw
            COMPONENT Toolchain
            PATTERN "*.pyc" EXCLUDE)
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
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "安装即用的算法练习 IDE（V0.1 MVP）")
set(CPACK_PACKAGE_INSTALL_DIRECTORY "AlgoIDE")
set(CPACK_PACKAGE_FILE_NAME "AlgoIDE-${PROJECT_VERSION}-win64")
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE")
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
file(GLOB _algoide_ifw_bins
  "C:/Qt/Tools/QtInstallerFramework/*/bin"
  "E:/CPPLibs/Qt/Tools/QtInstallerFramework/*/bin")
find_program(ALGOIDE_BINARYCREATOR NAMES binarycreator binarycreator.exe
  HINTS
    "$ENV{QTIFWDIR}/bin"
    ${_algoide_ifw_bins}
)
if(ALGOIDE_BINARYCREATOR)
  list(INSERT CPACK_GENERATOR 0 IFW)
  get_filename_component(_ifw_bin "${ALGOIDE_BINARYCREATOR}" DIRECTORY)
  get_filename_component(CPACK_IFW_ROOT "${_ifw_bin}" DIRECTORY)
  set(CPACK_IFW_PACKAGE_TITLE "AlgoIDE")
  set(CPACK_IFW_PACKAGE_PUBLISHER "AlgoIDE")
  set(CPACK_IFW_PACKAGE_WIZARD_DEFAULT_WIDTH 800)
  set(CPACK_IFW_PACKAGE_WIZARD_DEFAULT_HEIGHT 560)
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
    VERSION ${PROJECT_VERSION}
    ESSENTIAL FORCED_INSTALLATION)
  if(_algoide_has_toolchain)
    cpack_ifw_configure_component(Toolchain
      NAME com.algoide.toolchain
      VERSION ${PROJECT_VERSION})
  endif()
endif()
