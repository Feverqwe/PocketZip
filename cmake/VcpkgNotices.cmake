# Static dependencies have no runtime library file for deployment tools to scan.
if(VCPKG_MANIFEST_MODE)
    if(APPLE)
        set(pocketzip_vcpkg_notices_destination "PocketZip.app/Contents/Resources/Notices/vcpkg")
    else()
        set(pocketzip_vcpkg_notices_destination share/licenses/pocketzip/vcpkg)
    endif()
    file(GLOB pocketzip_vcpkg_notices CONFIGURE_DEPENDS
        "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/share/*/copyright")
    foreach(pocketzip_notice IN LISTS pocketzip_vcpkg_notices)
        get_filename_component(pocketzip_notice_directory "${pocketzip_notice}" DIRECTORY)
        get_filename_component(pocketzip_notice_port "${pocketzip_notice_directory}" NAME)
        install(FILES "${pocketzip_notice}"
            DESTINATION "${pocketzip_vcpkg_notices_destination}/${pocketzip_notice_port}")
    endforeach()
endif()
