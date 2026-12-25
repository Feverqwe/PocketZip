configure_file("${CMAKE_CURRENT_SOURCE_DIR}/resources/macos-bundle.plist.in"
    "${CMAKE_CURRENT_BINARY_DIR}/macos-bundle.plist.in" @ONLY)
set(pocketzip_bundle_icon "${PROJECT_SOURCE_DIR}/resources/PocketZip.icns")
set_source_files_properties("${pocketzip_bundle_icon}" PROPERTIES
    MACOSX_PACKAGE_LOCATION Resources)
target_sources(pocketzip PRIVATE "${pocketzip_bundle_icon}")
set_target_properties(pocketzip PROPERTIES
    OUTPUT_NAME "PocketZip"
    MACOSX_BUNDLE_ICON_FILE PocketZip.icns
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_BINARY_DIR}/macos-bundle.plist.in"
    MACOSX_BUNDLE_GUI_IDENTIFIER "org.pocketzip"
    MACOSX_BUNDLE_BUNDLE_NAME "PocketZip"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
    MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}")

add_dependencies(pocketzip pocketzip_device_reader)
set_property(TARGET pocketzip APPEND PROPERTY LINK_DEPENDS
    "$<TARGET_FILE:pocketzip_device_reader>")
add_custom_command(TARGET pocketzip POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:pocketzip_device_reader>
        "$<TARGET_FILE_DIR:pocketzip>/PocketZipDeviceReader"
    VERBATIM)
