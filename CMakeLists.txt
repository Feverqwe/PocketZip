cmake_minimum_required(VERSION 3.28)

if(CMAKE_HOST_APPLE AND NOT CMAKE_OSX_SYSROOT)
    execute_process(COMMAND xcrun --show-sdk-path
        OUTPUT_VARIABLE pocketzip_macos_sdk OUTPUT_STRIP_TRAILING_WHITESPACE
        COMMAND_ERROR_IS_FATAL ANY)
    set(CMAKE_OSX_SYSROOT "${pocketzip_macos_sdk}" CACHE PATH "macOS SDK" FORCE)
endif()

project(pocketzip VERSION 0.1.34 LANGUAGES C CXX)

if(APPLE AND POLICY CMP0156)
    cmake_policy(SET CMP0156 NEW)
    if(POLICY CMP0179)
        cmake_policy(SET CMP0179 NEW)
    endif()
endif()

include(cmake/CxxStandard.cmake)
include(cmake/SourceDependencies.cmake)

include(CheckCXXSourceCompiles)
check_cxx_source_compiles("#include <expected>
int main() {
    std::expected<void, int> result;
    return result ? 0 : result.error();
}" pocketzip_cpp23_expected_supported)
if(NOT pocketzip_cpp23_expected_supported)
    message(FATAL_ERROR "C++23 std::expected is required; select a compatible compiler and standard library (Clang 19+ with Ubuntu's libstdc++, GCC 14+, or current MSVC)")
endif()

if(CMAKE_CXX_COMPILER_ID MATCHES "^(AppleClang|Clang|GNU)$")
    # These standard-library definitions are inert in C. Keep them uniform so
    # Qt Remote Objects can generate one moc parameter file for mixed targets.
    add_compile_definitions(_GLIBCXX_ASSERTIONS=1 _LIBCPP_ENABLE_HARDENING=1
        _LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_EXTENSIVE)
endif()

if(MSVC)
    add_compile_options($<$<COMPILE_LANGUAGE:CXX>:/W4> $<$<COMPILE_LANGUAGE:CXX>:/permissive->)
    # Match the pinned 7-Zip CPP/Build.mak executable stack reserve. Its
    # bounded recursive readers also run in the application and ABI tests.
    if(CMAKE_SIZEOF_VOID_P EQUAL 8)
        string(APPEND CMAKE_EXE_LINKER_FLAGS " /STACK:8388608")
    else()
        string(APPEND CMAKE_EXE_LINKER_FLAGS " /STACK:2097152")
    endif()
else()
    add_compile_options($<$<COMPILE_LANGUAGE:CXX>:-Wall>
        $<$<COMPILE_LANGUAGE:CXX>:-Wextra>
        $<$<COMPILE_LANGUAGE:CXX>:-Wpedantic>
        $<$<COMPILE_LANGUAGE:OBJCXX>:-Wall>
        $<$<COMPILE_LANGUAGE:OBJCXX>:-Wextra>
        $<$<COMPILE_LANGUAGE:OBJCXX>:-Wpedantic>)
endif()

include(cmake/BuildDiagnostics.cmake)
include(cmake/StaticAnalysis.cmake)

set(pocketzip_version_header "${POCKETZIP_7ZIP_SOURCE_DIR}/C/7zVersion.h")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${pocketzip_version_header}")
file(STRINGS "${pocketzip_version_header}" pocketzip_version_line REGEX "^#define MY_VERSION_NUMBERS ")
if(NOT pocketzip_version_line MATCHES "\"([0-9]+\\.[0-9]+)\"")
    message(FATAL_ERROR "Cannot read the upstream 7-Zip version")
endif()
set(POCKETZIP_UPSTREAM_VERSION "${CMAKE_MATCH_1}")
set(POCKETZIP_DISPLAY_VERSION "${PROJECT_VERSION}")
set_property(SOURCE src/app/main.cpp
    APPEND PROPERTY COMPILE_DEFINITIONS
    POCKETZIP_DISPLAY_VERSION="${POCKETZIP_DISPLAY_VERSION}")

option(BUILD_TESTING "Build the private test suite when present" OFF)
if(BUILD_TESTING AND NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/cmake/tests/integration.cmake")
    set(BUILD_TESTING OFF)
endif()
if(BUILD_TESTING)
    include(CTest)
endif()
set(POCKETZIP_CODEC_RUNTIME_DIR "${CMAKE_CURRENT_BINARY_DIR}/codec-runtime" CACHE PATH
    "Managed native engine and format-plugin deployment for this build tree")

# Relocated source headers must also resolve from unchanged upstream headers
# spelling MyVector.h, ../Common/MyVector.h or ../../Common/MyVector.h.
include_directories(src ${POCKETZIP_DEPENDENCY_DIR} src/dependencies/grub/include ${POCKETZIP_NATIVE_INCLUDE_DIR}/C ${POCKETZIP_7ZIP_SOURCE_DIR} ${POCKETZIP_7ZIP_SOURCE_DIR}/C ${POCKETZIP_NATIVE_INCLUDE_DIR}/CPP ${POCKETZIP_NATIVE_INCLUDE_DIR}/CPP/Common
    ${POCKETZIP_NATIVE_INCLUDE_DIR}/CPP/Windows ${POCKETZIP_NATIVE_INCLUDE_DIR}/CPP/7zip/Common ${POCKETZIP_NATIVE_INCLUDE_DIR}/CPP/7zip/UI/Common)
set_source_files_properties(src/archive/streams/LimitedStreams.cpp PROPERTIES
    INCLUDE_DIRECTORIES "${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common")

find_package(Qt6 REQUIRED COMPONENTS Widgets LinguistTools Network RemoteObjects)
get_target_property(pocketzip_qt_core_type Qt6::Core TYPE)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_GENERATOR MATCHES "^Ninja"
        AND pocketzip_qt_core_type STREQUAL "STATIC_LIBRARY"
        AND POCKETZIP_ENABLE_SANITIZERS AND NOT DEFINED CMAKE_JOB_POOL_LINK)
    # Concurrent static Qt/ASan links can exhaust RAM even with few build jobs.
    get_property(pocketzip_existing_job_pools GLOBAL PROPERTY JOB_POOLS)
    if(NOT pocketzip_existing_job_pools)
        set_property(GLOBAL PROPERTY JOB_POOLS "${CMAKE_JOB_POOLS}")
    endif()
    set_property(GLOBAL APPEND PROPERTY JOB_POOLS pocketzip_static_qt_link=1)
    set(CMAKE_JOB_POOL_LINK pocketzip_static_qt_link)
endif()
if(BUILD_TESTING AND pocketzip_qt_core_type STREQUAL "STATIC_LIBRARY"
        AND TARGET Qt6::QOffscreenIntegrationPlugin)
    # Headless widget checks need their platform plugin embedded in static Qt.
    set_property(TARGET Qt6::QOffscreenIntegrationPlugin PROPERTY QT_DEFAULT_PLUGIN 1)
endif()
find_package(Threads REQUIRED)
include(src/mount/module.cmake)
include(src/dependencies/zstd/module.cmake)
include(src/text/nls/module.cmake)
include(src/formats/exfat/module.cmake)
include(src/formats/xfs/module.cmake)
include(src/formats/fat/module.cmake)
include(src/formats/ext/module.cmake)
include(src/formats/squashfs/module.cmake)
include(src/formats/ntfs/module.cmake)
include(src/formats/hfs/module.cmake)
include(src/formats/iso/module.cmake)
include(src/formats/udf/module.cmake)
include(src/formats/mbr/module.cmake)
include(src/dependencies/lz4/module.cmake)
include(src/formats/erofs/module.cmake)
include(src/formats/f2fs/module.cmake)
include(src/formats/btrfs/module.cmake)
include(src/formats/initramfs/module.cmake)
include(src/formats/brotli/module.cmake)
include(src/formats/lz4/module.cmake)
include(src/formats/lzip/module.cmake)
include(src/formats/encrypted-dmg/module.cmake)
include(cmake/DependencyModules.cmake)
include(cmake/FormatRuntimePacks.cmake)

# Retire the former project-built plugin when reusing an existing runtime.
# Otherwise external-module discovery could restore CramFS after its removal.
file(REMOVE "${POCKETZIP_CODEC_RUNTIME_DIR}/Formats/pocketzip_cramfs${CMAKE_SHARED_MODULE_SUFFIX}")
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" OR (APPLE AND BUILD_TESTING))
    find_package(Qt6 REQUIRED COMPONENTS DBus)
    add_library(pocketzip_launcher STATIC src/ui/progress/qtlauncherprogress.cpp src/ui/progress/qtlauncherprogress.h)
    target_include_directories(pocketzip_launcher PUBLIC src ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP)
    target_link_libraries(pocketzip_launcher PUBLIC Qt6::DBus)
    set_target_properties(pocketzip_launcher PROPERTIES AUTOMOC ON AUTOUIC OFF)
    add_library(pocketzip_linux_taskbar STATIC src/ui/progress/qttaskbarprogress_linux.cpp src/ui/progress/qttaskbarprogress.h)
    target_link_libraries(pocketzip_linux_taskbar PUBLIC pocketzip_launcher Qt6::Widgets)
    set_target_properties(pocketzip_linux_taskbar PROPERTIES AUTOMOC OFF AUTOUIC OFF)
endif()

set(property_name_resource "${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/UI/FileManager/PropertyName.rc")
set(extract_resource "${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/UI/GUI/Extract.rc")
set(file_manager_resource "${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/UI/FileManager/resource.rc")
set(progress_resource "${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/UI/FileManager/ProgressDialog2.rc")
set(update_resource "${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/UI/GUI/resource3.rc")
set(overwrite_resource "${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/UI/FileManager/OverwriteDialog.rc")
set(gui_resource "${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/UI/FileManager/resourceGui.rc")
set(explorer_resource "${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/UI/Explorer/resource2.rc")
set(language_resource "${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/UI/FileManager/LangPage.rc")
set(codec_icon_resource "${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Bundles/Format7zF/resource.rc")
set(resource_strings_header "${CMAKE_CURRENT_BINARY_DIR}/ResourceStrings.h")
add_custom_command(OUTPUT "${resource_strings_header}"
    COMMAND "${CMAKE_COMMAND}" "-DRESOURCE_FILES=${property_name_resource};${extract_resource};${file_manager_resource};${progress_resource};${update_resource};${overwrite_resource};${gui_resource};${explorer_resource};${language_resource};${codec_icon_resource}"
        "-DMIXED_RESOURCE_FILES=${file_manager_resource};${progress_resource};${overwrite_resource};${explorer_resource};${language_resource};${codec_icon_resource}"
        "-DOUTPUT_FILE=${resource_strings_header}" -P "${CMAKE_CURRENT_SOURCE_DIR}/scripts/lib/rc_strings.cmake"
    DEPENDS "${property_name_resource}" "${extract_resource}" "${file_manager_resource}"
        "${progress_resource}" "${update_resource}" "${overwrite_resource}" "${gui_resource}" "${explorer_resource}" "${language_resource}" "${codec_icon_resource}" scripts/lib/rc_strings.cmake
    VERBATIM)

qt_standard_project_setup()

include(src/devices/module.cmake)

include(cmake/components/native.cmake)
include(src/fileops/overwrite/module.cmake)

include(src/formats/zip/module.cmake)
target_link_libraries(pocketzip_common PUBLIC pocketzip_zip)
if(BUILD_TESTING)
    include(src/formats/rar/module.cmake)
    set_property(SOURCE src/archive/codecs/archivecodeccatalog.cpp APPEND PROPERTY
        COMPILE_DEFINITIONS POCKETZIP_SOURCE_RAR)
endif()

set(pocketzip_windows_icon "${PROJECT_SOURCE_DIR}/resources/pocketzip.ico")
include(cmake/components/presentation.cmake)

include(cmake/components/resources.cmake)

add_library(pocketzip_folder_loader STATIC
    src/filemanager/providers/filesystemfolderloader.cpp src/filemanager/providers/filesystemfolderloader.h
    src/filemanager/providers/qtfolderprojection.cpp src/filemanager/providers/qtfolderprojection.h)
target_include_directories(pocketzip_folder_loader PUBLIC src)
target_link_libraries(pocketzip_folder_loader PUBLIC pocketzip_location Qt6::Core)
include(cmake/PortComponents.cmake)
include(cmake/WindowComponent.cmake)

qt_add_executable(pocketzip src/app/main.cpp src/app/desktopidentity.h)
target_include_directories(pocketzip PRIVATE src)
target_link_libraries(pocketzip PRIVATE
    Qt6::Widgets pocketzip_window pocketzip_gui_entry pocketzip_file_manager_entry)
if(WIN32)
    # Keep the original icon resource ID for the native entry points.
    add_dependencies(pocketzip pocketzip_device_reader)
    file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/application_icon.rc" CONTENT
        "#include \"${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/UI/FileManager/resourceGui.h\"\nIDI_ICON ICON \"${pocketzip_windows_icon}\"\n" @ONLY)
    set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/application_icon.rc" PROPERTIES
        OBJECT_DEPENDS "${pocketzip_windows_icon}")
    target_sources(pocketzip PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/application_icon.rc")
endif()
add_custom_command(TARGET pocketzip POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:pocketzip>
        "$<TARGET_FILE_DIR:pocketzip>/pocketzip-gui${CMAKE_EXECUTABLE_SUFFIX}"
    VERBATIM)

set_target_properties(pocketzip PROPERTIES
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)
add_custom_target(pocketzip_mount_runtime
        COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:pocketzip_smb_server>
            "$<TARGET_FILE_DIR:pocketzip>/$<TARGET_FILE_NAME:pocketzip_smb_server>"
        DEPENDS pocketzip_smb_server VERBATIM)
add_dependencies(pocketzip pocketzip_mount_runtime)
if(TARGET pocketzip_native_mount)
    add_custom_command(TARGET pocketzip_mount_runtime POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:pocketzip_native_mount>
            "$<TARGET_FILE_DIR:pocketzip>/$<TARGET_FILE_NAME:pocketzip_native_mount>" VERBATIM)
    add_dependencies(pocketzip_mount_runtime pocketzip_native_mount)
endif()
pocketzip_deploy_format_packs()
if(BUILD_TESTING)
    pocketzip_deploy_exfat()
    pocketzip_deploy_xfs()
    pocketzip_deploy_fat()
    pocketzip_deploy_ext()
    pocketzip_deploy_squashfs()
    pocketzip_deploy_ntfs()
    pocketzip_deploy_hfs()
    pocketzip_deploy_iso()
    pocketzip_deploy_udf()
    pocketzip_deploy_mbr()
    pocketzip_deploy_erofs()
    pocketzip_deploy_f2fs()
    pocketzip_deploy_btrfs()
    pocketzip_deploy_linux_frames()
    pocketzip_deploy_brotli()
    pocketzip_deploy_lz4_frame()
    pocketzip_deploy_lzip()
    pocketzip_deploy_encrypted_dmg()
endif()
if(APPLE)
    include(cmake/MacAssociationBundle.cmake)
endif()
if(WIN32)
    include(cmake/WindowsInstall.cmake)
else()
    include(cmake/UnixInstall.cmake)
endif()
include(cmake/VcpkgNotices.cmake)
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/THIRD_PARTY_NOTICES.md"
    DESTINATION "${notices_destination}")
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/qhexview/LICENSE"
    DESTINATION "${notices_destination}/qhexview")
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/efsw/LICENSE"
    DESTINATION "${notices_destination}/efsw")
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/PackageInfo.json"
    CONTENT "{\"version\":\"${PROJECT_VERSION}\",\"display_version\":\"${POCKETZIP_DISPLAY_VERSION}\",\"upstream_version\":\"${POCKETZIP_UPSTREAM_VERSION}\",\"qt_version\":\"${Qt6_VERSION}\"}\n")

if(BUILD_TESTING)
    include(cmake/tests/runtime.cmake)
    include(cmake/tests/streams.cmake)
    include(cmake/tests/filesystems.cmake)
    include(cmake/tests/native_services.cmake)
    include(cmake/tests/native_archive.cmake)
    include(cmake/tests/dialogs.cmake)
    include(cmake/tests/window.cmake)
    include(cmake/tests/compression.cmake)
    include(cmake/tests/columns.cmake)
    include(cmake/tests/panels.cmake)
    include(cmake/tests/integration.cmake)
endif()

# Extract every platform's presentation sources, including those omitted by the
# current platform's target graph and sources shared through object libraries.
file(GLOB_RECURSE pocketzip_translation_sources CONFIGURE_DEPENDS
    src/*.cpp src/*.h src/*.mm)
file(GLOB pocketzip_translation_catalogs CONFIGURE_DEPENDS translations/pocketzip_*.ts)
list(REMOVE_ITEM pocketzip_translation_catalogs "${CMAKE_CURRENT_SOURCE_DIR}/translations/pocketzip_en.ts")
qt_add_lupdate(
    SOURCE_TARGETS pocketzip_filesystem
    SOURCES ${pocketzip_translation_sources}
    TS_FILES ${pocketzip_translation_catalogs}
    PLURALS_TS_FILE translations/pocketzip_en.ts
    LUPDATE_TARGET pocketzip_lupdate
    OPTIONS -no-obsolete -locations relative)
# Qt's English source strings are built in; only translated catalogs need
# qtbase merging. Keep missing-catalog warnings enabled for those languages.
qt_add_lrelease(
    TS_FILES ${pocketzip_translation_catalogs}
    MERGE_QT_TRANSLATIONS
    QT_TRANSLATION_CATALOGS qtbase
    LRELEASE_TARGET pocketzip_lrelease
    QM_FILES_OUTPUT_VARIABLE pocketzip_translated_qm_files)
qt_add_lrelease(
    TS_FILES translations/pocketzip_en.ts
    LRELEASE_TARGET pocketzip_en_lrelease
    QM_FILES_OUTPUT_VARIABLE pocketzip_english_qm_files)
add_dependencies(pocketzip_lrelease pocketzip_en_lrelease)
qt_add_resources(pocketzip_filesystem pocketzip_filesystem_translations
    PREFIX "/translations"
    BASE "${CMAKE_CURRENT_BINARY_DIR}"
    FILES ${pocketzip_translated_qm_files} ${pocketzip_english_qm_files})

include(cmake/SanitizerTests.cmake)
if(BUILD_TESTING)
    pocketzip_set_test_source_roots()
endif()
pocketzip_track_analysis_inputs()
