# Decoder sources retain Google's C language and source layout. No encoder is built.
file(GLOB brotli_common_sources CONFIGURE_DEPENDS "${POCKETZIP_DEPENDENCY_DIR}/brotli/c/common/*.c")
file(GLOB brotli_decoder_sources CONFIGURE_DEPENDS "${POCKETZIP_DEPENDENCY_DIR}/brotli/c/dec/*.c")
add_library(pocketzip_brotli_core STATIC ${brotli_common_sources} ${brotli_decoder_sources})
target_include_directories(pocketzip_brotli_core PUBLIC ${POCKETZIP_DEPENDENCY_DIR}/brotli/c/include)
set_target_properties(pocketzip_brotli_core PROPERTIES AUTOMOC OFF AUTOUIC OFF
    POSITION_INDEPENDENT_CODE ON C_STANDARD 99 C_STANDARD_REQUIRED ON)
add_library(pocketzip_brotli MODULE
    src/formats/brotli/BrotliHandler.cpp
    src/codecs/brotli/BrotliDecoder.cpp src/formats/common/moduleexports.cpp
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
target_include_directories(pocketzip_brotli PRIVATE src ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP
    ${POCKETZIP_DEPENDENCY_DIR}/brotli/c/include)
set_target_properties(pocketzip_brotli PROPERTIES AUTOMOC OFF AUTOUIC OFF PREFIX "" OUTPUT_NAME pocketzip-format-brotli
    C_STANDARD 99 C_STANDARD_REQUIRED ON)
if(UNIX AND NOT APPLE)
    target_link_options(pocketzip_brotli PRIVATE "-Wl,-Bsymbolic")
endif()
if(WIN32)
    target_sources(pocketzip_brotli PRIVATE src/formats/common/moduleexports.def)
    target_link_libraries(pocketzip_brotli PRIVATE oleaut32)
endif()

function(pocketzip_deploy_brotli)
    add_custom_target(pocketzip_brotli_runtime ALL
        COMMAND "${CMAKE_COMMAND}" -E make_directory
            "${POCKETZIP_CODEC_RUNTIME_DIR}/Formats"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:pocketzip_brotli>"
            "${POCKETZIP_CODEC_RUNTIME_DIR}/Formats/$<TARGET_FILE_NAME:pocketzip_brotli>"
        DEPENDS pocketzip_brotli VERBATIM)
    add_dependencies(pocketzip pocketzip_brotli_runtime)
endfunction()

if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    qt_add_executable(brotli_tests tests/formats/brotli/brotli_tests.cpp)
    set_target_properties(brotli_tests PROPERTIES AUTOMOC ON)
    target_include_directories(brotli_tests PRIVATE src ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP)
    target_link_libraries(brotli_tests PRIVATE pocketzip_panel Qt6::Test)
    target_compile_definitions(brotli_tests PRIVATE
        "POCKETZIP_BROTLI_MODULE=\"$<TARGET_FILE:pocketzip_brotli>\""
        "POCKETZIP_BROTLI_RUNTIME=\"${POCKETZIP_CODEC_RUNTIME_DIR}\""
        "POCKETZIP_BROTLI_FIXTURES=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/brotli\"")
    add_dependencies(brotli_tests pocketzip_brotli_runtime)
    add_test(NAME brotli COMMAND brotli_tests -silent)
    set_tests_properties(brotli PROPERTIES TIMEOUT 60)
endif()
