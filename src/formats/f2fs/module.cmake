# GRUB's GPL-3.0-or-later reader stays in its own archive-only module.
add_library(pocketzip_f2fs_core STATIC src/formats/f2fs/f2fs.c)
target_include_directories(pocketzip_f2fs_core PRIVATE src)
target_link_libraries(pocketzip_f2fs_core PRIVATE pocketzip_lz4)
set_target_properties(pocketzip_f2fs_core PROPERTIES AUTOMOC OFF AUTOUIC OFF
    POSITION_INDEPENDENT_CODE ON C_STANDARD 11 C_STANDARD_REQUIRED ON)
add_library(pocketzip_f2fs MODULE
    src/formats/f2fs/f2fshandler.cpp src/formats/f2fs/f2fsarchivereader.cpp src/formats/common/moduleexports.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive/ArchiveExports.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/StreamUtils.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/PropId.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Windows/PropVariant.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/MyWindows.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/MyString.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/MyVector.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/IntToString.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/StringConvert.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/UTFConvert.cpp)
target_include_directories(pocketzip_f2fs PRIVATE src ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive)
target_link_libraries(pocketzip_f2fs PRIVATE pocketzip_f2fs_core Threads::Threads)
set_target_properties(pocketzip_f2fs PROPERTIES AUTOMOC OFF AUTOUIC OFF PREFIX "" OUTPUT_NAME pocketzip-format-f2fs)
if(UNIX AND NOT APPLE)
    target_link_options(pocketzip_f2fs PRIVATE "-Wl,-Bsymbolic")
endif()
if(WIN32)
    target_sources(pocketzip_f2fs PRIVATE src/formats/common/moduleexports.def)
    target_link_libraries(pocketzip_f2fs PRIVATE oleaut32)
endif()
function(pocketzip_deploy_f2fs)
    add_custom_target(pocketzip_f2fs_runtime ALL
        COMMAND "${CMAKE_COMMAND}" -E make_directory
            "${POCKETZIP_CODEC_RUNTIME_DIR}/Formats"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:pocketzip_f2fs>"
            "${POCKETZIP_CODEC_RUNTIME_DIR}/Formats/$<TARGET_FILE_NAME:pocketzip_f2fs>"
        DEPENDS pocketzip_f2fs VERBATIM)
    add_dependencies(pocketzip pocketzip_f2fs_runtime)
endfunction()
if(BUILD_TESTING)
    qt_add_executable(f2fs_module_tests tests/formats/f2fs/f2fs_module_tests.cpp
        ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Windows/PropVariant.cpp
        ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/MyWindows.cpp
        ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/MyString.cpp
        ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/MyVector.cpp
        ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/IntToString.cpp
        ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/StringConvert.cpp
        ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/UTFConvert.cpp)
    target_include_directories(f2fs_module_tests PRIVATE src ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP)
    set_target_properties(f2fs_module_tests PROPERTIES AUTOMOC ON)
    target_link_libraries(f2fs_module_tests PRIVATE Qt6::Test)
    target_compile_definitions(f2fs_module_tests PRIVATE
        "POCKETZIP_F2FS_MODULE=\"$<TARGET_FILE:pocketzip_f2fs>\""
        "POCKETZIP_F2FS_FIXTURES=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/f2fs\"")
    if(WIN32)
        target_link_libraries(f2fs_module_tests PRIVATE oleaut32)
    endif()
    add_dependencies(f2fs_module_tests pocketzip_f2fs)
    add_test(NAME f2fs_module COMMAND f2fs_module_tests -silent)
    set_tests_properties(f2fs_module PROPERTIES TIMEOUT 45)
    qt_add_executable(f2fs_native_tests tests/formats/f2fs/f2fs_native_tests.cpp)
    set_target_properties(f2fs_native_tests PROPERTIES AUTOMOC ON)
    target_include_directories(f2fs_native_tests PRIVATE src tests)
    target_link_libraries(f2fs_native_tests PRIVATE pocketzip_filesystem Qt6::Test)
    target_compile_definitions(f2fs_native_tests PRIVATE
        "POCKETZIP_F2FS_RUNTIME=\"${POCKETZIP_CODEC_RUNTIME_DIR}\""
        "POCKETZIP_F2FS_FIXTURES=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/f2fs\"")
    add_dependencies(f2fs_native_tests pocketzip_f2fs_runtime)
    add_test(NAME f2fs_native COMMAND f2fs_native_tests -silent)
    set_tests_properties(f2fs_native PROPERTIES TIMEOUT 45)
endif()
