# Install an explicit runtime payload; never copy the checkout or build tree.
if(APPLE)
    set(runtime_destination "PocketZip.app/Contents/Resources/runtime")
    set(notices_destination "PocketZip.app/Contents/Resources/Notices")
    install(TARGETS pocketzip BUNDLE DESTINATION .)
else()
    set(runtime_destination bin)
    set(notices_destination share/licenses/pocketzip)
    install(TARGETS pocketzip RUNTIME DESTINATION bin)
    install(PROGRAMS "$<TARGET_FILE_DIR:pocketzip>/pocketzip-gui" DESTINATION bin)
endif()
if(APPLE)
    install(TARGETS pocketzip_smb_server pocketzip_native_mount
        RUNTIME DESTINATION "PocketZip.app/Contents/MacOS")
    install(TARGETS smb2 LIBRARY DESTINATION "PocketZip.app/Contents/Frameworks")
else()
    install(TARGETS pocketzip_smb_server pocketzip_native_mount RUNTIME DESTINATION bin)
    install(TARGETS smb2 LIBRARY DESTINATION lib)
endif()
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/libsmb2/COPYING"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/libsmb2/LICENCE-LGPL-2.1.txt"
    DESTINATION "${notices_destination}/libsmb2")
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/zlib/LICENSE"
    DESTINATION "${notices_destination}/zlib")
install(PROGRAMS "${POCKETZIP_CODEC_RUNTIME_DIR}/pocketzip-cli"
    DESTINATION "${runtime_destination}")
install(FILES "${POCKETZIP_CODEC_RUNTIME_DIR}/pocketzip-codecs.so"
    DESTINATION "${runtime_destination}")
pocketzip_install_format_packs()
install(FILES "${POCKETZIP_CODEC_RUNTIME_DIR}/LICENSE.txt"
    DESTINATION "${notices_destination}/archive-engine")
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/grub/COPYING"
    "${POCKETZIP_7ZIP_SOURCE_DIR}/DOC/copying.txt"
    DESTINATION "${notices_destination}/format-xfs")
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/linux/LICENSES/preferred/GPL-2.0"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/linux/LICENSES/preferred/LGPL-2.0"
    "${POCKETZIP_7ZIP_SOURCE_DIR}/DOC/copying.txt"
    DESTINATION "${notices_destination}/format-udf")
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/linux/LICENSES/preferred/GPL-2.0"
    "${POCKETZIP_7ZIP_SOURCE_DIR}/DOC/copying.txt"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/linux/Unicode-LICENSE.txt"
    DESTINATION "${notices_destination}/format-iso")
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/zlib/LICENSE"
    DESTINATION "${notices_destination}/format-iso" RENAME zlib-LICENSE.txt)
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/linux/zlib-LICENSE.txt"
    DESTINATION "${notices_destination}/format-iso" RENAME kernel-zlib-LICENSE.txt)
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/linux/LICENSES/exceptions/Linux-syscall-note"
    DESTINATION "${notices_destination}/format-iso")
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/linux/LICENSES/preferred/GPL-2.0"
    "${POCKETZIP_7ZIP_SOURCE_DIR}/DOC/copying.txt"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/lzfse/LICENSE"
    DESTINATION "${notices_destination}/format-hfs")
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/linux/LICENSES/preferred/GPL-2.0"
    "${POCKETZIP_7ZIP_SOURCE_DIR}/DOC/copying.txt"
    DESTINATION "${notices_destination}/format-ntfs")
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/linux/LICENSES/preferred/GPL-2.0"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/linux/LICENSES/preferred/BSD-2-Clause"
    "${POCKETZIP_7ZIP_SOURCE_DIR}/DOC/copying.txt"
    DESTINATION "${notices_destination}/format-squashfs")
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/zlib/LICENSE"
    DESTINATION "${notices_destination}/format-squashfs" RENAME zlib-LICENSE.txt)
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/linux/LICENSES/preferred/GPL-2.0"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/linux/LICENSES/preferred/LGPL-2.0"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/linux/LICENSES/preferred/BSD-2-Clause"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/linux/LICENSES/preferred/BSD-3-Clause"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/linux/crypto/asymmetric-NOTICES.txt"
    "${POCKETZIP_7ZIP_SOURCE_DIR}/DOC/copying.txt"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/linux/LICENSES/exceptions/Linux-syscall-note"
    DESTINATION "${notices_destination}/format-ext")
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/linux/LICENSES/preferred/GPL-2.0"
    DESTINATION "${notices_destination}/format-fat")
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/linux/LICENSES/exceptions/Linux-syscall-note"
    DESTINATION "${notices_destination}/format-fat")
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/grub/COPYING"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/grub/f2fs-tools-COPYING"
    "${POCKETZIP_7ZIP_SOURCE_DIR}/DOC/copying.txt"
    DESTINATION "${notices_destination}/format-f2fs")
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/linux/LICENSES/preferred/GPL-2.0"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/linux/LICENSES/exceptions/Linux-syscall-note"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/linux/zlib-LICENSE.txt"
    "${POCKETZIP_7ZIP_SOURCE_DIR}/DOC/copying.txt"
    DESTINATION "${notices_destination}/format-btrfs")
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/brotli/7zip-zstd-LICENSE.txt"
    DESTINATION "${notices_destination}/format-btrfs" RENAME upstream-zstd-LICENSE.txt)
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/linux/LICENSES/preferred/GPL-2.0"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/linux/LICENSES/preferred/BSD-2-Clause"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/linux/zlib-LICENSE.txt"
    "${POCKETZIP_7ZIP_SOURCE_DIR}/DOC/copying.txt"
    DESTINATION "${notices_destination}/format-linux-frames")
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/brotli/7zip-zstd-LICENSE.txt"
    DESTINATION "${notices_destination}/format-linux-frames" RENAME upstream-zstd-LICENSE.txt)
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/linux/LICENSES/preferred/GPL-2.0"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/linux/LICENSES/preferred/BSD-2-Clause"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/linux/LICENSES/deprecated/0BSD"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/linux/LICENSES/exceptions/Linux-syscall-note"
    "${POCKETZIP_7ZIP_SOURCE_DIR}/DOC/copying.txt"
    DESTINATION "${notices_destination}/format-erofs")
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/zlib/LICENSE"
    DESTINATION "${notices_destination}/format-erofs" RENAME zlib-LICENSE.txt)
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/xz/COPYING.0BSD"
    DESTINATION "${notices_destination}/format-erofs" RENAME liblzma-COPYING.0BSD)
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/xz/COPYING.0BSD"
    DESTINATION "${notices_destination}" RENAME liblzma-COPYING.0BSD)
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/apfs-fuse/LICENSE"
    DESTINATION "${notices_destination}/apfs-fuse")
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/sparsebundlefs/LICENSE"
    DESTINATION "${notices_destination}/sparsebundlefs")
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/lzlib/COPYING"
    DESTINATION "${notices_destination}/lzlib")
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/lz4/lib/LICENSE"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/linux/LICENSES/preferred/GPL-2.0"
    DESTINATION "${notices_destination}/lz4")
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/brotli/7zip-zstd-LICENSE.txt"
    DESTINATION "${notices_destination}/lz4" RENAME upstream-zstd-LICENSE.txt)
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/brotli/LICENSE"
    DESTINATION "${notices_destination}/brotli")
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/brotli/7zip-zstd-LICENSE.txt"
    DESTINATION "${notices_destination}/brotli" RENAME upstream-zstd-LICENSE.txt)
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/zstd/LICENSE"
    DESTINATION "${notices_destination}/zstd-encoder")
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/zstd/7zip-zstd-LICENSE.txt"
    DESTINATION "${notices_destination}/zstd-encoder" RENAME upstream-zstd-LICENSE.txt)
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/linux/LICENSES/preferred/GPL-2.0"
    DESTINATION "${notices_destination}/format-exfat")
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE"
    DESTINATION "${notices_destination}/pocketzip")
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/lucide/LICENSE"
    DESTINATION "${notices_destination}/lucide")
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/qemu/LICENSE"
    DESTINATION "${notices_destination}/qemu")
get_target_property(pocketzip_qt_core_type Qt6::Core TYPE)
# Static Qt embeds its libraries and plugins; Qt's runtime deployment API only
# supports shared builds. The native payload above is installed in either case.
if(NOT pocketzip_qt_core_type STREQUAL "STATIC_LIBRARY")
    if(APPLE)
        qt_generate_deploy_app_script(TARGET pocketzip OUTPUT_SCRIPT unix_deploy_script
            NO_TRANSLATIONS DEPLOY_TOOL_OPTIONS
            "-executable=PocketZip.app/Contents/MacOS/PocketZipDeviceReader"
            "-executable=PocketZip.app/Contents/MacOS/PocketZipSmb"
            "-executable=PocketZip.app/Contents/MacOS/PocketZipMount")
    else()
        qt_generate_deploy_app_script(TARGET pocketzip OUTPUT_SCRIPT unix_deploy_script
            NO_TRANSLATIONS)
    endif()
    install(SCRIPT "${unix_deploy_script}")
endif()
