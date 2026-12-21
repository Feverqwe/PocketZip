# Official zlib decoder API; unchanged C sources, shared by the GPL readers.
add_library(pocketzip_zisofs_zlib STATIC
    ${POCKETZIP_DEPENDENCY_DIR}/zlib/adler32.c ${POCKETZIP_DEPENDENCY_DIR}/zlib/inflate.c
    ${POCKETZIP_DEPENDENCY_DIR}/zlib/inffast.c ${POCKETZIP_DEPENDENCY_DIR}/zlib/inftrees.c ${POCKETZIP_DEPENDENCY_DIR}/zlib/zutil.c)
target_include_directories(pocketzip_zisofs_zlib PUBLIC ${POCKETZIP_DEPENDENCY_DIR}/zlib)
target_compile_definitions(pocketzip_zisofs_zlib PUBLIC Z_PREFIX)
target_compile_definitions(pocketzip_zisofs_zlib PRIVATE NO_GZIP)
set_target_properties(pocketzip_zisofs_zlib PROPERTIES AUTOMOC OFF AUTOUIC OFF
    POSITION_INDEPENDENT_CODE ON C_STANDARD 99 C_STANDARD_REQUIRED ON
    C_VISIBILITY_PRESET hidden)
if(MSVC)
    target_compile_definitions(pocketzip_zisofs_zlib PRIVATE _CRT_SECURE_NO_DEPRECATE)
endif()

# Linux Rock Ridge stays in an isolated archive-only GPL module.
add_library(pocketzip_iso MODULE
    src/formats/iso/IsoIn.cpp src/formats/iso/IsoHandler.cpp
    src/formats/iso/IsoRegister.cpp src/formats/iso/IsoLinux.cpp
    src/formats/iso/IsoZisofs.cpp
    src/archive/compression/MethodProps.cpp ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/StringToInt.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive/Iso/IsoHeader.cpp
    src/formats/iso/rock.c src/formats/iso/inode.c src/formats/iso/util.c src/compat/linux/time/time.c src/formats/common/moduleexports.cpp
    src/formats/iso/compress.c
    src/formats/iso/dir.c src/formats/iso/joliet.c src/text/nls/nls_base.c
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
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/IntToString.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/StringConvert.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/UTFConvert.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/CpuArch.c ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Alloc.c)
target_include_directories(pocketzip_iso PRIVATE src ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP
    ${POCKETZIP_NATIVE_INCLUDE_DIR}/CPP/7zip/Archive/Iso ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive/Iso ${POCKETZIP_DEPENDENCY_DIR}/linux/fs/isofs
    src/compat/linux/include ${POCKETZIP_DEPENDENCY_DIR}/linux/include)
target_compile_definitions(pocketzip_iso PRIVATE CONFIG_ZISOFS Z7_ST)
target_link_libraries(pocketzip_iso PRIVATE Threads::Threads pocketzip_zisofs_zlib pocketzip_nls_system)
set_target_properties(pocketzip_iso PROPERTIES AUTOMOC OFF AUTOUIC OFF PREFIX "" OUTPUT_NAME pocketzip-format-iso
    C_STANDARD 11 C_STANDARD_REQUIRED ON)
if(UNIX AND NOT APPLE)
    target_link_options(pocketzip_iso PRIVATE "-Wl,-Bsymbolic")
endif()
if(WIN32)
    target_sources(pocketzip_iso PRIVATE src/formats/common/moduleexports.def)
    target_link_libraries(pocketzip_iso PRIVATE oleaut32)
endif()
function(pocketzip_deploy_iso)
    add_custom_target(pocketzip_iso_runtime ALL
        COMMAND "${CMAKE_COMMAND}" -E make_directory
            "${POCKETZIP_CODEC_RUNTIME_DIR}/Formats"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:pocketzip_iso>"
            "${POCKETZIP_CODEC_RUNTIME_DIR}/Formats/$<TARGET_FILE_NAME:pocketzip_iso>"
        DEPENDS pocketzip_iso VERBATIM)
    add_dependencies(pocketzip pocketzip_iso_runtime)
endfunction()

# The GPL reader sources use their own upstream-shaped include root.
target_include_directories(pocketzip_iso BEFORE PRIVATE ${POCKETZIP_NATIVE_INCLUDE_DIR}/CPP
    ${POCKETZIP_NATIVE_INCLUDE_DIR}/CPP/7zip/Archive/Iso ${POCKETZIP_NATIVE_INCLUDE_DIR}/CPP ${POCKETZIP_7ZIP_SOURCE_DIR})
