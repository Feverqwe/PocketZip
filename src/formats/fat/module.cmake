# Linux FAT/NLS C code is isolated in a GPL format module.
add_library(pocketzip_fat_probe STATIC src/formats/fat/FatHeader.cpp)
target_include_directories(pocketzip_fat_probe PRIVATE "${POCKETZIP_7ZIP_SOURCE_DIR}/CPP")
set_target_properties(pocketzip_fat_probe PROPERTIES POSITION_INDEPENDENT_CODE ON
    AUTOMOC OFF AUTOUIC OFF)
add_library(pocketzip_fat MODULE
    src/formats/fat/FatHandler.cpp src/formats/common/moduleexports.cpp
    src/formats/fat/inode.c src/formats/fat/misc.c src/formats/fat/dir.c
    src/text/nls/nls_base.c src/text/nls/fatnames.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive/Common/ItemNameUtils.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive/ArchiveExports.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/StreamUtils.cpp
    src/archive/streams/LimitedStreams.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/ProgressUtils.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/PropId.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Compress/CopyCoder.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Windows/PropVariant.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Windows/PropVariantUtils.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Windows/PropVariantConv.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Windows/TimeUtils.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/MyWindows.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/MyString.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/MyVector.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/IntToString.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/StringConvert.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/UTFConvert.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/CpuArch.c ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Alloc.c)
target_include_directories(pocketzip_fat PRIVATE src ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive)
target_link_libraries(pocketzip_fat PRIVATE Threads::Threads pocketzip_nls_system pocketzip_fat_probe)
set_target_properties(pocketzip_fat PROPERTIES AUTOMOC OFF AUTOUIC OFF PREFIX "" OUTPUT_NAME pocketzip-format-fat
    C_STANDARD 11 C_STANDARD_REQUIRED ON)
if(UNIX AND NOT APPLE)
    target_link_options(pocketzip_fat PRIVATE "-Wl,-Bsymbolic")
endif()
if(WIN32)
    target_sources(pocketzip_fat PRIVATE src/formats/common/moduleexports.def)
    target_link_libraries(pocketzip_fat PRIVATE oleaut32)
endif()
function(pocketzip_deploy_fat)
    add_custom_target(pocketzip_fat_runtime ALL
        COMMAND "${CMAKE_COMMAND}" -E make_directory
            "${POCKETZIP_CODEC_RUNTIME_DIR}/Formats"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:pocketzip_fat>"
            "${POCKETZIP_CODEC_RUNTIME_DIR}/Formats/$<TARGET_FILE_NAME:pocketzip_fat>"
        DEPENDS pocketzip_fat VERBATIM)
    add_dependencies(pocketzip pocketzip_fat_runtime)
endfunction()
if(BUILD_TESTING)
    find_package(Python3 3.9 REQUIRED COMPONENTS Interpreter)
    qt_add_executable(fat_module_tests tests/formats/fat/fat_module_tests.cpp tests/formats/fat/support/fat_test_support.h)
    set_target_properties(fat_module_tests PROPERTIES AUTOMOC ON)
    target_include_directories(fat_module_tests PRIVATE src ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP)
    target_link_libraries(fat_module_tests PRIVATE pocketzip_panel Qt6::Test)
    target_compile_definitions(fat_module_tests PRIVATE
        "POCKETZIP_FAT_MODULE=\"$<TARGET_FILE:pocketzip_fat>\""
        "POCKETZIP_FAT_RUNTIME=\"${POCKETZIP_CODEC_RUNTIME_DIR}\""
        "POCKETZIP_FAT_PYTHON=\"${Python3_EXECUTABLE}\""
        "POCKETZIP_FAT_FIXTURE=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/formats/fat/support/fat_fixture.py\"")
    if(WIN32)
        target_link_libraries(fat_module_tests PRIVATE oleaut32)
    endif()
    add_dependencies(fat_module_tests pocketzip_fat_runtime)
    add_test(NAME fat_module COMMAND fat_module_tests -silent)
    set_tests_properties(fat_module PROPERTIES TIMEOUT 45)
    qt_add_executable(fat_directory_tests tests/formats/fat/fat_directory_tests.cpp tests/formats/fat/support/fat_test_support.h)
    set_target_properties(fat_directory_tests PROPERTIES AUTOMOC ON)
    target_include_directories(fat_directory_tests PRIVATE src ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP)
    target_link_libraries(fat_directory_tests PRIVATE pocketzip_filesystem Qt6::Test)
    get_target_property(fat_test_definitions fat_module_tests COMPILE_DEFINITIONS)
    target_compile_definitions(fat_directory_tests PRIVATE ${fat_test_definitions})
    if(WIN32)
        target_link_libraries(fat_directory_tests PRIVATE oleaut32)
    endif()
    add_dependencies(fat_directory_tests pocketzip_fat_runtime)
    add_test(NAME fat_directory COMMAND fat_directory_tests -silent)
    set_tests_properties(fat_directory PROPERTIES TIMEOUT 45)
    qt_add_executable(fat_stream_tests tests/formats/fat/fat_stream_tests.cpp tests/formats/fat/support/fat_test_support.h)
    set_target_properties(fat_stream_tests PROPERTIES AUTOMOC ON)
    target_include_directories(fat_stream_tests PRIVATE src ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP)
    target_link_libraries(fat_stream_tests PRIVATE pocketzip_filesystem Qt6::Test)
    target_compile_definitions(fat_stream_tests PRIVATE ${fat_test_definitions})
    if(WIN32)
        target_link_libraries(fat_stream_tests PRIVATE oleaut32)
    endif()
    add_dependencies(fat_stream_tests pocketzip_fat_runtime)
    add_test(NAME fat_stream COMMAND fat_stream_tests -silent)
    set_tests_properties(fat_stream PROPERTIES TIMEOUT 45)
    qt_add_executable(fat_maximum_tests tests/formats/fat/fat_maximum_tests.cpp tests/formats/fat/support/fat_test_support.h)
    set_target_properties(fat_maximum_tests PROPERTIES AUTOMOC ON)
    target_include_directories(fat_maximum_tests PRIVATE src ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP)
    target_link_libraries(fat_maximum_tests PRIVATE pocketzip_filesystem Qt6::Test)
    target_compile_definitions(fat_maximum_tests PRIVATE ${fat_test_definitions})
    if(WIN32)
        target_link_libraries(fat_maximum_tests PRIVATE oleaut32)
    endif()
    add_dependencies(fat_maximum_tests pocketzip_fat_runtime)
    add_test(NAME fat_maximum COMMAND fat_maximum_tests -silent)
    set_tests_properties(fat_maximum PROPERTIES TIMEOUT 180 PROCESSORS 4)
    qt_add_executable(fat_table_tests tests/formats/fat/fat_table_tests.cpp tests/formats/fat/support/fat_test_support.h)
    set_target_properties(fat_table_tests PROPERTIES AUTOMOC ON)
    target_include_directories(fat_table_tests PRIVATE src ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP)
    target_link_libraries(fat_table_tests PRIVATE pocketzip_filesystem Qt6::Test)
    target_compile_definitions(fat_table_tests PRIVATE ${fat_test_definitions})
    if(WIN32)
        target_link_libraries(fat_table_tests PRIVATE oleaut32)
    endif()
    add_dependencies(fat_table_tests pocketzip_fat_runtime)
    add_test(NAME fat_table COMMAND fat_table_tests -silent)
    set_tests_properties(fat_table PROPERTIES TIMEOUT 45)
    qt_add_executable(fat_table_prompt_tests tests/formats/fat/fat_table_tests.cpp tests/formats/fat/support/fat_test_support.h
        tests/ui/support/layout_inspection.cpp)
    set_target_properties(fat_table_prompt_tests PROPERTIES AUTOMOC ON)
    target_include_directories(fat_table_prompt_tests PRIVATE src ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP)
    target_link_libraries(fat_table_prompt_tests PRIVATE pocketzip_location Qt6::Test)
    target_compile_definitions(fat_table_prompt_tests PRIVATE ${fat_test_definitions}
        POCKETZIP_FAT_TABLE_PROMPT)
    if(WIN32)
        target_link_libraries(fat_table_prompt_tests PRIVATE oleaut32)
    endif()
    add_dependencies(fat_table_prompt_tests pocketzip_fat_runtime)
    add_test(NAME fat_table_prompt COMMAND fat_table_prompt_tests -silent limitedTableConsent)
    set_tests_properties(fat_table_prompt PROPERTIES TIMEOUT 45 RESOURCE_LOCK pocketzip_ui_artifacts
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;POCKETZIP_UI_REPORT_DIR=${CMAKE_BINARY_DIR}/ui-reports")
    if(APPLE)
        set_property(TEST fat_table_prompt PROPERTY ENVIRONMENT
            "QT_QPA_PLATFORM=cocoa;POCKETZIP_UI_REPORT_DIR=${CMAKE_BINARY_DIR}/ui-reports")
    endif()
    # Compound is the other handler using the shared CClusterInStream reader.
    add_test(NAME compound_stream COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/archive/compound_stream_tests.py
        ${POCKETZIP_CODEC_RUNTIME_DIR})
    set_tests_properties(compound_stream PROPERTIES TIMEOUT 45)
endif()

# The GPL reader sources use their own upstream-shaped include root.
target_include_directories(pocketzip_fat BEFORE PRIVATE ${POCKETZIP_NATIVE_INCLUDE_DIR}/CPP ${POCKETZIP_NATIVE_INCLUDE_DIR}/CPP ${POCKETZIP_7ZIP_SOURCE_DIR})
