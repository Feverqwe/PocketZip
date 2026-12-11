# Build metadata projection of the exact source association STRINGTABLE100.
# The runtime functional parser remains CCodecIcons::LoadIcons.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${codec_icon_resource}")
file(READ "${codec_icon_resource}" association_resource)
string(REGEX MATCH "100[ \t]+\"([^\"]+)\"" association_line "${association_resource}")
if(NOT association_line)
    message(FATAL_ERROR "Source association STRINGTABLE100 is missing")
endif()
set(association_pairs "${CMAKE_MATCH_1}")
string(REPLACE " " ";" association_pairs "${association_pairs}")
set(SEVENZIP_ASSOCIATION_EXTENSION_TAGS "")
foreach(pair IN LISTS association_pairs)
    if(NOT pair MATCHES "^([a-z0-9]+):[0-9]+$")
        message(FATAL_ERROR "Unsupported source association resource pair: ${pair}")
    endif()
    string(APPEND SEVENZIP_ASSOCIATION_EXTENSION_TAGS "            <string>${CMAKE_MATCH_1}</string>\n")
endforeach()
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
    MACOSX_BUNDLE_GUI_IDENTIFIER "org.sevenzip-desktop"
    MACOSX_BUNDLE_BUNDLE_NAME "PocketZip"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
    MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}")

add_dependencies(pocketzip sevenzip_device_reader)
set_property(TARGET pocketzip APPEND PROPERTY LINK_DEPENDS
    "$<TARGET_FILE:sevenzip_device_reader>")
add_custom_command(TARGET pocketzip POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:sevenzip_device_reader>
        "$<TARGET_FILE_DIR:pocketzip>/SevenzipDeviceReader"
    VERBATIM)
