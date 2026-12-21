# Named modules wrap C++ integration APIs. Vendored implementations remain C.
include("${CMAKE_CURRENT_LIST_DIR}/ModuleToolchain.cmake")

function(pocketzip_add_dependency_facade dependency core)
    set(facade pocketzip_${dependency}_facade)
    if(POCKETZIP_ENABLE_DEPENDENCY_MODULES)
        string(TOUPPER "${dependency}" dependency_macro)
        add_library(${facade} STATIC)
        target_sources(${facade} PUBLIC FILE_SET CXX_MODULES
            FILES src/dependencies/${dependency}/${dependency}.cppm)
        target_link_libraries(${facade} PRIVATE ${core})
        target_compile_definitions(${facade} INTERFACE POCKETZIP_USE_${dependency_macro}_MODULE)
        set_target_properties(${facade} PROPERTIES
            AUTOMOC OFF AUTOUIC OFF POSITION_INDEPENDENT_CODE ON)
        pocketzip_configure_module_cache(${facade})
    else()
        add_library(${facade} INTERFACE)
        target_link_libraries(${facade} INTERFACE ${core})
    endif()
    target_include_directories(${facade} INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/src")
endfunction()

pocketzip_add_dependency_facade(zlib pocketzip_zisofs_zlib)
pocketzip_add_dependency_facade(brotli pocketzip_brotli_core)
pocketzip_add_dependency_facade(lz4 pocketzip_lz4_frame_core)
pocketzip_add_dependency_facade(lzlib pocketzip_lzlib_core)
pocketzip_add_dependency_facade(smb2 smb2)
pocketzip_add_dependency_facade(grub_xfs pocketzip_xfs_core)
pocketzip_add_dependency_facade(linux_erofs pocketzip_erofs_core)
if(POCKETZIP_ENABLE_DEPENDENCY_MODULES)
    if(MSVC)
        # Match the UTF-8 execution character set used by the Qt consumers.
        target_compile_options(pocketzip_smb2_facade PRIVATE /utf-8)
    endif()
    # Qt disables automatic scanning on qt_add_executable targets. This shared
    # source imports the facade in both the plugin and its Qt test executable.
    set_source_files_properties(src/formats/squashfs/squashfszlib.cpp
        src/codecs/brotli/BrotliDecoder.cpp src/formats/brotli/BrotliHandler.cpp
        src/formats/lz4/lz4framestream.cpp src/formats/lzip/lzipstream.cpp src/mount/smb/smbreadonlyserver.cpp src/formats/xfs/xfsarchivereader.cpp
        src/formats/erofs/erofsarchivereader.cpp src/formats/erofs/erofsarchiveattributes.cpp src/formats/erofs/erofshandler.cpp
        tests/formats/lz4/lz4_frame_tests.cpp tests/formats/lzip/lzip_tests.cpp tests/mount/smb_readonly_server_tests.cpp
        PROPERTIES CXX_SCAN_FOR_MODULES ON)
    pocketzip_configure_module_cache(pocketzip_squashfs)
    pocketzip_configure_module_cache(pocketzip_brotli)
    pocketzip_configure_module_cache(pocketzip_lz4_frame)
    pocketzip_configure_module_cache(pocketzip_lzip)
    pocketzip_configure_module_cache(pocketzip_smb)
    pocketzip_configure_module_cache(pocketzip_xfs)
    pocketzip_configure_module_cache(pocketzip_erofs)
    if(BUILD_TESTING)
        pocketzip_configure_module_cache(filesystem_zlib_tests)
        pocketzip_configure_module_cache(lz4_frame_tests)
        pocketzip_configure_module_cache(lzip_tests)
    endif()
endif()
target_link_libraries(pocketzip_squashfs PRIVATE pocketzip_zlib_facade)
target_link_libraries(pocketzip_brotli PRIVATE pocketzip_brotli_facade)
target_link_libraries(pocketzip_lz4_frame PRIVATE pocketzip_lz4_facade)
target_link_libraries(pocketzip_lzip PRIVATE pocketzip_lzlib_facade)
target_link_libraries(pocketzip_smb PRIVATE pocketzip_smb2_facade)
target_link_libraries(pocketzip_xfs PRIVATE pocketzip_grub_xfs_facade)
target_link_libraries(pocketzip_erofs PRIVATE pocketzip_linux_erofs_facade)
if(BUILD_TESTING)
    target_link_libraries(filesystem_zlib_tests PRIVATE pocketzip_zlib_facade)
    target_link_libraries(lz4_frame_tests PRIVATE pocketzip_lz4_facade)
    target_link_libraries(lzip_tests PRIVATE pocketzip_lzlib_facade)
endif()
