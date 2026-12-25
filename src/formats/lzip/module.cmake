add_library(pocketzip_lzlib_core STATIC src/formats/lzip/lzipio.c ${POCKETZIP_DEPENDENCY_DIR}/lzlib/lzlib.c)
target_include_directories(pocketzip_lzlib_core PUBLIC src ${POCKETZIP_DEPENDENCY_DIR}/lzlib)
set_target_properties(pocketzip_lzlib_core PROPERTIES AUTOMOC OFF AUTOUIC OFF
    POSITION_INDEPENDENT_CODE ON C_STANDARD 99 C_STANDARD_REQUIRED ON)

add_library(pocketzip_lzip MODULE
    src/formats/lzip/lziphandler.cpp src/formats/lzip/lzipstream.cpp src/formats/common/moduleexports.cpp
    src/formats/common/framedarchive.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive/ArchiveExports.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive/Common/DummyOutStream.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/ProgressUtils.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/StreamUtils.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/PropId.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Windows/PropVariant.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/MyWindows.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/MyString.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/IntToString.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/StringConvert.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/UTFConvert.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Alloc.c)
target_include_directories(pocketzip_lzip PRIVATE src ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP
    ${POCKETZIP_DEPENDENCY_DIR}/lzlib)
set_target_properties(pocketzip_lzip PROPERTIES AUTOMOC OFF AUTOUIC OFF PREFIX "" OUTPUT_NAME pocketzip-format-lzip
    C_STANDARD 99 C_STANDARD_REQUIRED ON)
if(UNIX AND NOT APPLE)
    target_link_options(pocketzip_lzip PRIVATE "-Wl,-Bsymbolic")
endif()
if(WIN32)
    target_sources(pocketzip_lzip PRIVATE src/formats/common/moduleexports.def)
    target_link_libraries(pocketzip_lzip PRIVATE oleaut32)
endif()

function(pocketzip_deploy_lzip)
    add_custom_target(pocketzip_lzip_runtime ALL
        COMMAND "${CMAKE_COMMAND}" -E make_directory
            "${POCKETZIP_CODEC_RUNTIME_DIR}/Formats"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:pocketzip_lzip>"
            "${POCKETZIP_CODEC_RUNTIME_DIR}/Formats/$<TARGET_FILE_NAME:pocketzip_lzip>"
        DEPENDS pocketzip_lzip VERBATIM)
    add_dependencies(pocketzip pocketzip_lzip_runtime)
endfunction()

if(BUILD_TESTING)
    qt_add_executable(lzip_tests tests/formats/lzip/lzip_tests.cpp src/formats/lzip/lzipstream.cpp)
    set_target_properties(lzip_tests PROPERTIES AUTOMOC ON C_STANDARD 99 C_STANDARD_REQUIRED ON)
    target_include_directories(lzip_tests PRIVATE src ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP ${POCKETZIP_DEPENDENCY_DIR}/lzlib)
    target_link_libraries(lzip_tests PRIVATE pocketzip_panel Qt6::Test)
    target_compile_definitions(lzip_tests PRIVATE
        "POCKETZIP_LZIP_MODULE=\"$<TARGET_FILE:pocketzip_lzip>\""
        "POCKETZIP_LZIP_RUNTIME=\"${POCKETZIP_CODEC_RUNTIME_DIR}\""
        "POCKETZIP_LZIP_FIXTURES=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/lzip\"")
    add_dependencies(lzip_tests pocketzip_lzip_runtime)
    add_test(NAME lzip COMMAND lzip_tests -silent)
    set_tests_properties(lzip PROPERTIES TIMEOUT 60)
endif()
