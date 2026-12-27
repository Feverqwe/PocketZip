# Keep the Windows entrypoints and their app-local dependencies in the package root.
set(notices_destination share/licenses/pocketzip)
set(runtime_destination .)
# Registration is a separate Menu-page operation; installing files never writes
# associations or registers the extension on the build machine.
if(VCPKG_MANIFEST_MODE)
    if(NOT TARGET Qt6::QWindowsIntegrationPlugin)
        find_package(Qt6QWindowsIntegrationPlugin REQUIRED PATHS "${Qt6Gui_DIR}")
    endif()
    # App-local DLL copying alone misses dynamically loaded Qt plugins and
    # their dependencies. Use Qt's deployment API for the build-tree app too.
    qt6_generate_deploy_script(TARGET pocketzip NAME pocketzip_build_tree
        OUTPUT_SCRIPT pocketzip_build_deploy_script CONTENT "
set(QT_DEPLOY_PREFIX \"$<TARGET_FILE_DIR:pocketzip>\")
qt_deploy_runtime_dependencies(
    EXECUTABLE \"$<TARGET_FILE:pocketzip>\"
    BIN_DIR . LIB_DIR . PLUGINS_DIR . GENERATE_QT_CONF NO_TRANSLATIONS
    INCLUDE_PLUGINS qoffscreen qsvgicon qsvg)
")
    add_custom_command(TARGET pocketzip POST_BUILD
        COMMAND ${CMAKE_COMMAND} -P "${pocketzip_build_deploy_script}"
        VERBATIM)
endif()

set(POCKETZIP_WINDOWS_RUNTIME "${POCKETZIP_CODEC_RUNTIME_DIR}" CACHE PATH
    "Official pinned Windows runtime prepared by scripts/build-codec-runtime.ps1")
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/zlib/LICENSE"
    DESTINATION "share/licenses/pocketzip/zlib")
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/docs/upstream-baseline.json" windows_runtime_baseline)
string(JSON windows_runtime_revision GET "${windows_runtime_baseline}" revision)
string(JSON windows_runtime_repository GET "${windows_runtime_baseline}" repository)
if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(ARM64|arm64|aarch64)$")
    set(windows_runtime_architecture arm64)
elseif(CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(windows_runtime_architecture x86_64)
else()
    set(windows_runtime_architecture x86)
endif()
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/cmake/VerifyWindowsRuntime.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/VerifyWindowsRuntime.cmake" @ONLY)
install(SCRIPT "${CMAKE_CURRENT_BINARY_DIR}/VerifyWindowsRuntime.cmake")
install(TARGETS pocketzip pocketzip-updater pocketzip_shell pocketzip_device_reader
    pocketzip_smb_server pocketzip_native_mount smb2
    RUNTIME DESTINATION "${runtime_destination}"
    LIBRARY DESTINATION "${runtime_destination}")
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/libsmb2/COPYING"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/libsmb2/LICENCE-LGPL-2.1.txt"
    DESTINATION share/licenses/pocketzip/libsmb2)
install(FILES "$<TARGET_FILE:pocketzip>" DESTINATION "${runtime_destination}"
    RENAME pocketzip-gui.exe)
install(FILES "${POCKETZIP_WINDOWS_RUNTIME}/pocketzip-cli.exe" "${POCKETZIP_WINDOWS_RUNTIME}/pocketzip-codecs.dll"
    DESTINATION "${runtime_destination}")
pocketzip_install_format_packs()
install(FILES "${POCKETZIP_WINDOWS_RUNTIME}/runtime.json"
    DESTINATION share/pocketzip)
install(FILES "${POCKETZIP_WINDOWS_RUNTIME}/LICENSE.txt"
    DESTINATION share/licenses/pocketzip/archive-engine)
include(cmake/InstallNotices.cmake)
qt6_generate_deploy_script(TARGET pocketzip OUTPUT_SCRIPT windows_deploy_script CONTENT "
set(QT_DEPLOY_BIN_DIR \"${runtime_destination}\")
qt_deploy_runtime_dependencies(
    EXECUTABLE \"$<TARGET_FILE:pocketzip>\"
    LIB_DIR \"${runtime_destination}\" GENERATE_QT_CONF NO_TRANSLATIONS)
")
install(SCRIPT "${windows_deploy_script}")
