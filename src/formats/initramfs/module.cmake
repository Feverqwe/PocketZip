# Linux C framing/decoders stay in an isolated GPL module.
add_library(pocketzip_linux_frames_core STATIC
    src/codecs/frames/decompress_unlz4.c src/codecs/frames/decompress_unlzo.c
    src/codecs/lzo/lzo1x_decompress_safe.c
    src/checksums/linux/crc32-main.c)
target_include_directories(pocketzip_linux_frames_core PRIVATE src ${POCKETZIP_DEPENDENCY_DIR}/linux/include)
target_link_libraries(pocketzip_linux_frames_core PUBLIC pocketzip_lz4 pocketzip_zisofs_zlib
    pocketzip_liblzma_crc pocketzip_crc32c)
set_target_properties(pocketzip_linux_frames_core PROPERTIES AUTOMOC OFF AUTOUIC OFF
    POSITION_INDEPENDENT_CODE ON C_STANDARD 11 C_STANDARD_REQUIRED ON)
add_library(pocketzip_linux_frames MODULE
    src/formats/initramfs/LinuxFrameHandler.cpp src/formats/initramfs/linuxframestream.cpp src/formats/common/moduleexports.cpp
    src/formats/cpio/CpioHandler.cpp
    src/formats/gzip/GzHandler.cpp src/formats/lzma/LzmaHandler.cpp
    src/formats/initramfs/initramfsdecoders.cpp src/formats/initramfs/initramfsreader.cpp src/formats/initramfs/initramfscache.cpp
    src/archive/streams/LimitedStreams.cpp
    src/codecs/lzma/LzmaDecoder.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Compress/BZip2Decoder.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Compress/BZip2Crc.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Compress/CopyCoder.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Compress/DeflateDecoder.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Compress/BitlDecoder.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Compress/LzOutWindow.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive/Common/OutStreamWithCRC.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive/Common/ItemNameUtils.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/CWrappers.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/InBuffer.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/OutBuffer.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Windows/TimeUtils.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/CRC.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/XzCrc64Init.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/MyVector.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/StringToInt.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/7zCrc.c ${POCKETZIP_7ZIP_SOURCE_DIR}/C/7zCrcOpt.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/CpuArch.c ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Alloc.c ${POCKETZIP_7ZIP_SOURCE_DIR}/C/LzmaDec.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Lzma2Dec.c ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Xz.c src/codecs/xz/XzDec.c
    src/checksums/crc64/XzCrc64.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Sha256.c ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Sha256Opt.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Bra.c ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Bra86.c ${POCKETZIP_7ZIP_SOURCE_DIR}/C/BraIA64.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Delta.c src/codecs/zstd/ZstdDec.c src/checksums/xxhash/Xxh64.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive/ArchiveExports.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive/Common/DummyOutStream.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive/Common/FindSignature.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/ProgressUtils.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/StreamUtils.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/PropId.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Windows/PropVariant.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/MyWindows.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/MyString.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/IntToString.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/StringConvert.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/UTFConvert.cpp)
target_include_directories(pocketzip_linux_frames PRIVATE src ${POCKETZIP_NATIVE_INCLUDE_DIR}/C ${POCKETZIP_7ZIP_SOURCE_DIR}/C ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive)
target_compile_definitions(pocketzip_linux_frames PRIVATE Z7_ST)
set_source_files_properties(src/formats/gzip/GzHandler.cpp
    src/formats/lzma/LzmaHandler.cpp PROPERTIES
    COMPILE_DEFINITIONS POCKETZIP_INITRAMFS_FRAME_ONLY)
target_link_libraries(pocketzip_linux_frames PRIVATE pocketzip_linux_frames_core pocketzip_zstd
    pocketzip_liblzma_crc)
set_target_properties(pocketzip_linux_frames PROPERTIES AUTOMOC OFF AUTOUIC OFF PREFIX "" OUTPUT_NAME pocketzip-format-linux-frames)
if(UNIX AND NOT APPLE)
    target_link_options(pocketzip_linux_frames PRIVATE "-Wl,-Bsymbolic")
endif()
if(WIN32)
    target_sources(pocketzip_linux_frames PRIVATE src/formats/common/moduleexports.def)
    target_link_libraries(pocketzip_linux_frames PRIVATE oleaut32)
endif()
function(pocketzip_deploy_linux_frames)
    add_custom_target(pocketzip_linux_frames_runtime ALL
        COMMAND "${CMAKE_COMMAND}" -E make_directory
            "${POCKETZIP_CODEC_RUNTIME_DIR}/Formats"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:pocketzip_linux_frames>"
            "${POCKETZIP_CODEC_RUNTIME_DIR}/Formats/$<TARGET_FILE_NAME:pocketzip_linux_frames>"
        DEPENDS pocketzip_linux_frames VERBATIM)
    add_dependencies(pocketzip pocketzip_linux_frames_runtime)
endfunction()

# The GPL reader sources use their own upstream-shaped include root.
target_include_directories(pocketzip_linux_frames BEFORE PRIVATE ${POCKETZIP_NATIVE_INCLUDE_DIR}/CPP ${POCKETZIP_NATIVE_INCLUDE_DIR}/CPP ${POCKETZIP_7ZIP_SOURCE_DIR})
