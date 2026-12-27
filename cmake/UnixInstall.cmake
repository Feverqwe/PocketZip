# Install an explicit runtime payload; never copy the checkout or build tree.
if(APPLE)
    set(runtime_destination "PocketZip.app/Contents/Resources/runtime")
    set(notices_destination "PocketZip.app/Contents/Resources/Notices")
    install(TARGETS pocketzip BUNDLE DESTINATION .)
    install(TARGETS pocketzip-updater RUNTIME DESTINATION "PocketZip.app/Contents/MacOS")
else()
    set(runtime_destination bin)
    set(notices_destination share/licenses/pocketzip)
    install(TARGETS pocketzip pocketzip-updater RUNTIME DESTINATION bin)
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
include(cmake/InstallNotices.cmake)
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
