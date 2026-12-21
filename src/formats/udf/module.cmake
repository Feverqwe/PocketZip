# Linux UDF allocation readers stay in an isolated GPL format module.
add_library(pocketzip_udf MODULE
    src/formats/udf/UdfIn.cpp src/formats/udf/UdfHandler.cpp
    src/formats/udf/UdfLinux.cpp src/formats/udf/UdfDiscovery.cpp src/formats/common/moduleexports.cpp
    src/formats/udf/inode.c src/formats/udf/directory.c src/formats/udf/reader.c src/formats/udf/dir.c
    src/formats/udf/misc.c src/checksums/linux/crc-itu-t.c
    src/formats/udf/partition.c src/formats/udf/super.c src/formats/udf/vat.c src/formats/udf/metadata.c
    src/formats/udf/discovery.c src/formats/udf/lowlevel.c src/formats/udf/unicode.c src/formats/udf/symlink.c
    src/text/nls/nls_base.c
    src/formats/udf/udftime.c src/compat/linux/time/time.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive/ArchiveExports.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive/Common/FindSignature.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive/Common/ItemNameUtils.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/StreamUtils.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/StreamObjects.cpp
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
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/MyMap.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/IntToString.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/StringConvert.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/UTFConvert.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/CpuArch.c ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Alloc.c)

target_include_directories(pocketzip_udf PRIVATE src ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP
    ${POCKETZIP_NATIVE_INCLUDE_DIR}/CPP/7zip/Archive/Udf ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive/Udf)
set_source_files_properties(src/formats/udf/inode.c src/formats/udf/directory.c src/formats/udf/reader.c
    src/formats/udf/dir.c
    src/formats/udf/misc.c src/checksums/linux/crc-itu-t.c
    src/formats/udf/partition.c src/formats/udf/super.c src/formats/udf/vat.c src/formats/udf/metadata.c
    src/formats/udf/discovery.c src/formats/udf/lowlevel.c src/formats/udf/unicode.c src/formats/udf/symlink.c src/formats/udf/udftime.c
    PROPERTIES INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/src/formats/udf/include")
target_compile_definitions(pocketzip_udf PRIVATE Z7_ST)
target_link_libraries(pocketzip_udf PRIVATE Threads::Threads)
set_target_properties(pocketzip_udf PROPERTIES AUTOMOC OFF AUTOUIC OFF PREFIX "" OUTPUT_NAME pocketzip-format-udf
    C_STANDARD 11 C_STANDARD_REQUIRED ON)
if(UNIX AND NOT APPLE)
    target_link_options(pocketzip_udf PRIVATE "-Wl,-Bsymbolic")
endif()
if(WIN32)
    target_sources(pocketzip_udf PRIVATE src/formats/common/moduleexports.def)
    target_link_libraries(pocketzip_udf PRIVATE oleaut32)
endif()
function(pocketzip_deploy_udf)
    add_custom_target(pocketzip_udf_runtime ALL
        COMMAND "${CMAKE_COMMAND}" -E make_directory
            "${POCKETZIP_CODEC_RUNTIME_DIR}/Formats"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:pocketzip_udf>"
            "${POCKETZIP_CODEC_RUNTIME_DIR}/Formats/$<TARGET_FILE_NAME:pocketzip_udf>"
        DEPENDS pocketzip_udf VERBATIM)
    add_dependencies(pocketzip pocketzip_udf_runtime)
endfunction()

# The GPL reader sources use their own upstream-shaped include root.
target_include_directories(pocketzip_udf BEFORE PRIVATE ${POCKETZIP_NATIVE_INCLUDE_DIR}/CPP
    ${POCKETZIP_NATIVE_INCLUDE_DIR}/CPP/7zip/Archive/Udf ${POCKETZIP_NATIVE_INCLUDE_DIR}/CPP ${POCKETZIP_7ZIP_SOURCE_DIR})
