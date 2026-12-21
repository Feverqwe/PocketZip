# GPL metadata core is shared by the format module and its pure C API consumer.
add_library(pocketzip_squashfs_metadata STATIC
    src/formats/squashfs/squashfsmetadata.c src/formats/squashfs/squashfsio.c src/formats/squashfs/cache.c
    src/formats/squashfs/id.c src/formats/squashfs/fragment.c src/formats/squashfs/export.c
    src/formats/squashfs/xattr_id.c src/formats/squashfs/xattr.c
    src/formats/squashfs/block.c src/formats/squashfs/page_actor.c src/formats/squashfs/file.c)
target_include_directories(pocketzip_squashfs_metadata PRIVATE src)
set_target_properties(pocketzip_squashfs_metadata PROPERTIES AUTOMOC OFF AUTOUIC OFF
    POSITION_INDEPENDENT_CODE ON C_STANDARD 11 C_STANDARD_REQUIRED ON)

# Linux-derived C readers remain in a separate GPL format module.
add_library(pocketzip_squashfs MODULE
    src/formats/squashfs/SquashfsHandler.cpp src/formats/common/moduleexports.cpp src/archive/resources/archiveattributes.cpp
    src/formats/squashfs/squashfszlib.cpp
    src/formats/squashfs/squashfsdecoder.c src/formats/squashfs/decompressor.c
    src/formats/squashfs/decompressor_single.c
    src/formats/squashfs/lz4_wrapper.c src/formats/squashfs/lzo_wrapper.c src/formats/squashfs/xz_wrapper.c
    src/codecs/lzo/lzo1x_decompress_safe.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive/ArchiveExports.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/StreamUtils.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/CWrappers.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/StreamObjects.cpp
    src/archive/streams/LimitedStreams.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/InBuffer.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/OutBuffer.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/ProgressUtils.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/PropId.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Compress/CopyCoder.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Windows/PropVariant.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Windows/PropVariantUtils.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Windows/PropVariantConv.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Windows/TimeUtils.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/CRC.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/MyWindows.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/MyString.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/MyVector.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/IntToString.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/StringConvert.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/UTFConvert.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/7zCrc.c ${POCKETZIP_7ZIP_SOURCE_DIR}/C/7zCrcOpt.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/CpuArch.c ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Alloc.c ${POCKETZIP_7ZIP_SOURCE_DIR}/C/LzmaDec.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Lzma2Dec.c ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Xz.c src/codecs/xz/XzDec.c
    src/checksums/crc64/XzCrc64.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/XzCrc64Init.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Sha256.c ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Sha256Opt.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Bra.c ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Bra86.c ${POCKETZIP_7ZIP_SOURCE_DIR}/C/BraIA64.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Delta.c src/codecs/zstd/ZstdDec.c src/checksums/xxhash/Xxh64.c)
target_include_directories(pocketzip_squashfs PRIVATE src ${POCKETZIP_NATIVE_INCLUDE_DIR}/C ${POCKETZIP_7ZIP_SOURCE_DIR}/C ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive)
target_compile_definitions(pocketzip_squashfs PRIVATE Z7_ST)
target_link_libraries(pocketzip_squashfs PRIVATE pocketzip_squashfs_metadata Threads::Threads
    pocketzip_lz4 pocketzip_zstd pocketzip_zisofs_zlib pocketzip_liblzma_crc)
set_target_properties(pocketzip_squashfs PROPERTIES AUTOMOC OFF AUTOUIC OFF PREFIX "" OUTPUT_NAME pocketzip-format-squashfs
    C_STANDARD 11 C_STANDARD_REQUIRED ON)
if(UNIX AND NOT APPLE)
    target_link_options(pocketzip_squashfs PRIVATE "-Wl,-Bsymbolic")
endif()
if(WIN32)
    target_sources(pocketzip_squashfs PRIVATE src/formats/common/moduleexports.def)
    target_link_libraries(pocketzip_squashfs PRIVATE oleaut32)
endif()
function(pocketzip_deploy_squashfs)
    add_custom_target(pocketzip_squashfs_runtime ALL
        COMMAND "${CMAKE_COMMAND}" -E make_directory
            "${POCKETZIP_CODEC_RUNTIME_DIR}/Formats"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:pocketzip_squashfs>"
            "${POCKETZIP_CODEC_RUNTIME_DIR}/Formats/$<TARGET_FILE_NAME:pocketzip_squashfs>"
        DEPENDS pocketzip_squashfs VERBATIM)
    add_dependencies(pocketzip pocketzip_squashfs_runtime)
endfunction()

# The GPL reader sources use their own upstream-shaped include root.
target_include_directories(pocketzip_squashfs BEFORE PRIVATE ${POCKETZIP_NATIVE_INCLUDE_DIR}/CPP ${POCKETZIP_NATIVE_INCLUDE_DIR}/CPP ${POCKETZIP_7ZIP_SOURCE_DIR})
