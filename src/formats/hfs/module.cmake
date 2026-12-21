# Linux HFS+ readers stay in a separate GPL format module.
add_library(pocketzip_hfs MODULE
    src/formats/hfs/HfsDecmpfs.cpp
    src/formats/hfs/HfsDecmpfsStream.cpp
    src/formats/hfs/HfsHandler.cpp src/formats/common/moduleexports.cpp
    src/formats/hfs/hfsreader.c src/compat/linux/filesystem/namei.c src/formats/hfs/plus/unicode.c src/formats/hfs/plus/tables.c src/formats/hfs/plus/dir.c
    src/formats/hfs/plus/inode.c src/formats/hfs/plus/bfind.c src/formats/hfs/plus/xattr.c
    src/formats/hfs/plus/wrapper.c src/formats/hfs/plus/super.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive/ArchiveExports.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/StreamUtils.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/StreamObjects.cpp
    src/archive/streams/LimitedStreams.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/InBuffer.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/OutBuffer.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/PropId.cpp
    src/codecs/zlib/ZlibDecoder.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Compress/DeflateDecoder.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Compress/BitlDecoder.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Compress/LzOutWindow.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Compress/LzfseDecoder.cpp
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
target_include_directories(pocketzip_hfs PRIVATE src ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive)
target_compile_definitions(pocketzip_hfs PRIVATE Z7_ST)
target_link_libraries(pocketzip_hfs PRIVATE Threads::Threads pocketzip_zisofs_zlib)
target_include_directories(pocketzip_hfs PRIVATE third_party)
set_source_files_properties(src/codecs/zlib/ZlibDecoder.cpp PROPERTIES
    INCLUDE_DIRECTORIES "${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Compress")
set_target_properties(pocketzip_hfs PROPERTIES AUTOMOC OFF AUTOUIC OFF PREFIX "" OUTPUT_NAME pocketzip-format-hfs
    C_STANDARD 11 C_STANDARD_REQUIRED ON)
if(UNIX AND NOT APPLE)
    target_link_options(pocketzip_hfs PRIVATE "-Wl,-Bsymbolic")
endif()
if(WIN32)
    target_sources(pocketzip_hfs PRIVATE src/formats/common/moduleexports.def)
    target_link_libraries(pocketzip_hfs PRIVATE oleaut32)
endif()
function(pocketzip_deploy_hfs)
    add_custom_target(pocketzip_hfs_runtime ALL
        COMMAND "${CMAKE_COMMAND}" -E make_directory
            "${POCKETZIP_CODEC_RUNTIME_DIR}/Formats"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:pocketzip_hfs>"
            "${POCKETZIP_CODEC_RUNTIME_DIR}/Formats/$<TARGET_FILE_NAME:pocketzip_hfs>"
        DEPENDS pocketzip_hfs VERBATIM)
    add_dependencies(pocketzip pocketzip_hfs_runtime)
endfunction()

# The GPL reader sources use their own upstream-shaped include root.
target_include_directories(pocketzip_hfs BEFORE PRIVATE ${POCKETZIP_NATIVE_INCLUDE_DIR}/CPP ${POCKETZIP_NATIVE_INCLUDE_DIR}/CPP ${POCKETZIP_7ZIP_SOURCE_DIR})
