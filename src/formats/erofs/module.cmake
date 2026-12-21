# Linux C read-side code is isolated from the core engine's codec licenses.
add_library(pocketzip_erofs_liblzma STATIC
    ${POCKETZIP_DEPENDENCY_DIR}/xz/src/liblzma/common/common.c
    ${POCKETZIP_DEPENDENCY_DIR}/xz/src/liblzma/common/microlzma_decoder.c
    ${POCKETZIP_DEPENDENCY_DIR}/xz/src/liblzma/lz/lz_decoder.c
    ${POCKETZIP_DEPENDENCY_DIR}/xz/src/liblzma/lzma/lzma_decoder.c)
target_include_directories(pocketzip_erofs_liblzma PUBLIC ${POCKETZIP_DEPENDENCY_DIR}/xz/src/liblzma/api
    PRIVATE ${POCKETZIP_DEPENDENCY_DIR}/xz/src/common ${POCKETZIP_DEPENDENCY_DIR}/xz/src/liblzma/common
    ${POCKETZIP_DEPENDENCY_DIR}/xz/src/liblzma/lz ${POCKETZIP_DEPENDENCY_DIR}/xz/src/liblzma/lzma
    ${POCKETZIP_DEPENDENCY_DIR}/xz/src/liblzma/rangecoder)
target_compile_definitions(pocketzip_erofs_liblzma PUBLIC LZMA_API_STATIC
    PRIVATE HAVE_STDBOOL_H HAVE__BOOL HAVE_STDINT_H HAVE_INTTYPES_H HAVE_DECODER_LZMA1)
set_target_properties(pocketzip_erofs_liblzma PROPERTIES AUTOMOC OFF AUTOUIC OFF
    POSITION_INDEPENDENT_CODE ON C_STANDARD 11 C_STANDARD_REQUIRED ON
    C_VISIBILITY_PRESET hidden)

add_library(pocketzip_erofs_core STATIC
    src/formats/erofs/erofsreader.c src/formats/erofs/data.c src/formats/erofs/dir.c
    src/formats/erofs/xattr.c src/compat/linux/filesystem/posix_acl.c src/compat/linux/filesystem/fs_dirent.c src/compat/linux/core/xxhash.c
    src/compat/linux/core/string.c src/compat/linux/util.c
    src/formats/erofs/inode.c src/formats/erofs/super.c src/formats/erofs/zmap.c
    src/formats/erofs/decompressor.c src/formats/erofs/decompressor_lzma.c
    src/formats/erofs/decompressor_deflate.c src/formats/erofs/decompressor_zstd.c
    src/checksums/linux/crc32-main.c
    src/formats/erofs/erofsnativedecoders.c
    src/codecs/zstd/ZstdDec.c src/checksums/xxhash/Xxh64.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Alloc.c ${POCKETZIP_7ZIP_SOURCE_DIR}/C/CpuArch.c)
target_include_directories(pocketzip_erofs_core PRIVATE src)
target_link_libraries(pocketzip_erofs_core PUBLIC pocketzip_lz4 pocketzip_zstd
    pocketzip_erofs_liblzma pocketzip_zisofs_zlib pocketzip_liblzma_crc pocketzip_crc32c)
set_target_properties(pocketzip_erofs_core PROPERTIES AUTOMOC OFF AUTOUIC OFF
    POSITION_INDEPENDENT_CODE ON C_STANDARD 11 C_STANDARD_REQUIRED ON)

add_library(pocketzip_erofs MODULE
    src/formats/erofs/erofshandler.cpp src/formats/erofs/erofsarchivereader.cpp src/formats/erofs/erofsarchiveattributes.cpp
    src/archive/resources/archiveattributes.cpp src/formats/common/moduleexports.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive/ArchiveExports.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/StreamUtils.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/StreamObjects.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/InBuffer.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/OutBuffer.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/PropId.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Windows/PropVariant.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Windows/TimeUtils.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/MyWindows.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/MyString.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/MyVector.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/IntToString.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/StringConvert.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/UTFConvert.cpp)
target_include_directories(pocketzip_erofs PRIVATE src ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive)
target_link_libraries(pocketzip_erofs PRIVATE Threads::Threads)
set_target_properties(pocketzip_erofs PROPERTIES AUTOMOC OFF AUTOUIC OFF PREFIX "" OUTPUT_NAME pocketzip-format-erofs)
if(UNIX AND NOT APPLE)
    target_link_options(pocketzip_erofs PRIVATE "-Wl,-Bsymbolic")
endif()
if(WIN32)
    target_sources(pocketzip_erofs PRIVATE src/formats/common/moduleexports.def)
    target_link_libraries(pocketzip_erofs PRIVATE oleaut32)
endif()
function(pocketzip_deploy_erofs)
    add_custom_target(pocketzip_erofs_runtime ALL
        COMMAND "${CMAKE_COMMAND}" -E make_directory
            "${POCKETZIP_CODEC_RUNTIME_DIR}/Formats"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:pocketzip_erofs>"
            "${POCKETZIP_CODEC_RUNTIME_DIR}/Formats/$<TARGET_FILE_NAME:pocketzip_erofs>"
        DEPENDS pocketzip_erofs VERBATIM)
    add_dependencies(pocketzip pocketzip_erofs_runtime)
endfunction()
if(BUILD_TESTING)
    qt_add_executable(filesystem_zlib_tests tests/ui/filesystem_zlib_tests.cpp src/formats/squashfs/squashfszlib.cpp
        ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/StreamUtils.cpp
        ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/OutBuffer.cpp)
    set_target_properties(filesystem_zlib_tests PROPERTIES AUTOMOC ON)
    target_include_directories(filesystem_zlib_tests PRIVATE src ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP ${POCKETZIP_7ZIP_SOURCE_DIR})
    target_link_libraries(filesystem_zlib_tests PRIVATE pocketzip_erofs_core Qt6::Test)
    if(WIN32)
        target_link_libraries(filesystem_zlib_tests PRIVATE oleaut32)
    endif()
    add_test(NAME filesystem_zlib COMMAND filesystem_zlib_tests -silent)
    set_tests_properties(filesystem_zlib PROPERTIES TIMEOUT 30)
    qt_add_executable(erofs_reader_tests tests/formats/erofs/erofs_reader_tests.cpp)
    set_target_properties(erofs_reader_tests PROPERTIES AUTOMOC ON)
    target_include_directories(erofs_reader_tests PRIVATE src)
    target_link_libraries(erofs_reader_tests PRIVATE pocketzip_erofs_core Qt6::Test)
    target_compile_definitions(erofs_reader_tests PRIVATE
        "POCKETZIP_EROFS_FIXTURES=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/erofs\"")
    add_test(NAME erofs_reader COMMAND erofs_reader_tests -silent)
    set_tests_properties(erofs_reader PROPERTIES TIMEOUT 30)
    qt_add_executable(erofs_module_tests tests/formats/erofs/erofs_module_tests.cpp)
    set_target_properties(erofs_module_tests PROPERTIES AUTOMOC ON)
    target_include_directories(erofs_module_tests PRIVATE src ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP)
    target_link_libraries(erofs_module_tests PRIVATE pocketzip_panel Qt6::Test)
    target_compile_definitions(erofs_module_tests PRIVATE
        "POCKETZIP_EROFS_MODULE=\"$<TARGET_FILE:pocketzip_erofs>\""
        "POCKETZIP_EROFS_RUNTIME=\"${POCKETZIP_CODEC_RUNTIME_DIR}\""
        "POCKETZIP_EROFS_FIXTURES=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/erofs\"")
    if(WIN32)
        target_link_libraries(erofs_module_tests PRIVATE oleaut32)
    endif()
    add_dependencies(erofs_module_tests pocketzip_erofs_runtime)
    add_test(NAME erofs_module COMMAND erofs_module_tests -silent)
    set_tests_properties(erofs_module PROPERTIES TIMEOUT 60)
endif()
