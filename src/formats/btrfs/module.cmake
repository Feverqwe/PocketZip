# Linux read-side sources retain C linkage and their original source language.
add_library(pocketzip_btrfs_core STATIC
    src/formats/btrfs/btrfsreader.c
    src/formats/btrfs/btrfsfilereader.c
    src/formats/btrfs/ctree.c
    src/formats/btrfs/compression.c
    src/formats/btrfs/zlib.c
    src/formats/btrfs/lzo.c
    src/formats/btrfs/zstd.c
    src/formats/btrfs/disk-io.c
    src/formats/btrfs/inode.c
    src/formats/btrfs/file-item.c
    src/formats/btrfs/fs.c
    src/formats/btrfs/root-tree.c
    src/formats/btrfs/xattr.c
    src/formats/btrfs/tree-checker.c
    src/formats/btrfs/volumes.c
    src/compat/linux/core/rbtree.c
    src/checksums/linux/crc32-main.c
    src/crypto/primitives/blake2b.c
    src/codecs/lzo/lzo1x_decompress_safe.c
    src/codecs/zstd/ZstdDec.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Alloc.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Sha256.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Sha256Opt.c
    src/checksums/xxhash/Xxh64.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/CpuArch.c)
target_include_directories(pocketzip_btrfs_core PRIVATE src src/compat/linux/include
    ${POCKETZIP_DEPENDENCY_DIR}/linux/include)
target_link_libraries(pocketzip_btrfs_core PUBLIC pocketzip_zstd pocketzip_zisofs_zlib
    pocketzip_liblzma_crc pocketzip_crc32c)
set_target_properties(pocketzip_btrfs_core PROPERTIES
    AUTOMOC OFF AUTOUIC OFF POSITION_INDEPENDENT_CODE ON
    C_STANDARD 11 C_STANDARD_REQUIRED ON)

add_library(pocketzip_btrfs MODULE
    src/formats/btrfs/btrfshandler.cpp src/formats/btrfs/btrfsarchivereader.cpp
    src/formats/btrfs/btrfsarchiveproperties.cpp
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
target_include_directories(pocketzip_btrfs PRIVATE src ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive)
target_link_libraries(pocketzip_btrfs PRIVATE pocketzip_btrfs_core Threads::Threads)
set_target_properties(pocketzip_btrfs PROPERTIES AUTOMOC OFF AUTOUIC OFF PREFIX "" OUTPUT_NAME pocketzip-format-btrfs)
if(UNIX AND NOT APPLE)
    target_link_options(pocketzip_btrfs PRIVATE "-Wl,-Bsymbolic")
endif()
if(WIN32)
    target_sources(pocketzip_btrfs PRIVATE src/formats/common/moduleexports.def)
    target_link_libraries(pocketzip_btrfs PRIVATE oleaut32)
endif()

function(pocketzip_deploy_btrfs)
    add_custom_target(pocketzip_btrfs_runtime ALL
        COMMAND "${CMAKE_COMMAND}" -E make_directory
            "${POCKETZIP_CODEC_RUNTIME_DIR}/Formats"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:pocketzip_btrfs>"
            "${POCKETZIP_CODEC_RUNTIME_DIR}/Formats/$<TARGET_FILE_NAME:pocketzip_btrfs>"
        DEPENDS pocketzip_btrfs VERBATIM)
    add_dependencies(pocketzip pocketzip_btrfs_runtime)
endfunction()

if(BUILD_TESTING)
    qt_add_executable(btrfs_reader_tests tests/formats/btrfs/btrfs_reader_tests.cpp)
    set_target_properties(btrfs_reader_tests PROPERTIES AUTOMOC ON)
    target_include_directories(btrfs_reader_tests PRIVATE src tests)
    target_link_libraries(btrfs_reader_tests PRIVATE pocketzip_btrfs_core Qt6::Test)
    target_compile_definitions(btrfs_reader_tests PRIVATE
        "POCKETZIP_BTRFS_FIXTURES=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/btrfs\"")
    add_test(NAME btrfs_reader COMMAND btrfs_reader_tests -v1)
    set_tests_properties(btrfs_reader PROPERTIES TIMEOUT 90)
    qt_add_executable(btrfs_module_tests tests/formats/btrfs/btrfs_module_tests.cpp
        src/archive/backend/archivebackend.cpp src/archive/backend/archivebackend_validation.cpp src/archive/backend/archivebackend.h)
    set_target_properties(btrfs_module_tests PROPERTIES AUTOMOC ON)
    target_include_directories(btrfs_module_tests PRIVATE src tests ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP)
    target_link_libraries(btrfs_module_tests PRIVATE pocketzip_panel pocketzip_btrfs_core Qt6::Test)
    target_compile_definitions(btrfs_module_tests PRIVATE
        "POCKETZIP_BTRFS_MODULE=\"$<TARGET_FILE:pocketzip_btrfs>\""
        "POCKETZIP_BTRFS_PACK=\"$<TARGET_FILE_NAME:pocketzip_format_gpl2>\""
        "POCKETZIP_MBR_MODULE=\"$<TARGET_FILE:pocketzip_mbr>\""
        "POCKETZIP_BTRFS_RUNTIME=\"${POCKETZIP_CODEC_RUNTIME_DIR}\""
        "POCKETZIP_BTRFS_FIXTURES=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/btrfs\"")
    if(WIN32)
        target_link_libraries(btrfs_module_tests PRIVATE oleaut32)
    endif()
    add_dependencies(btrfs_module_tests pocketzip_btrfs_runtime pocketzip_mbr_runtime)
    add_test(NAME btrfs_module COMMAND btrfs_module_tests -silent)
    set_tests_properties(btrfs_module PROPERTIES TIMEOUT 90)
    qt_add_executable(btrfs_multidevice_tests tests/formats/btrfs/btrfs_multidevice_tests.cpp)
    set_target_properties(btrfs_multidevice_tests PROPERTIES AUTOMOC ON)
    target_include_directories(btrfs_multidevice_tests PRIVATE src tests ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP)
    target_link_libraries(btrfs_multidevice_tests PRIVATE pocketzip_panel pocketzip_btrfs_core Qt6::Test)
    target_compile_definitions(btrfs_multidevice_tests PRIVATE
        "POCKETZIP_BTRFS_MODULE=\"$<TARGET_FILE:pocketzip_btrfs>\""
        "POCKETZIP_BTRFS_PACK=\"$<TARGET_FILE_NAME:pocketzip_format_gpl2>\""
        "POCKETZIP_BTRFS_FIXTURES=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/btrfs\"")
    if(WIN32)
        target_link_libraries(btrfs_multidevice_tests PRIVATE oleaut32)
    endif()
    add_dependencies(btrfs_multidevice_tests pocketzip_btrfs_runtime)
    add_test(NAME btrfs_multidevice COMMAND btrfs_multidevice_tests -silent)
    set_tests_properties(btrfs_multidevice PROPERTIES TIMEOUT 90)
endif()
