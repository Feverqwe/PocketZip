# The application and window scenarios consume one production composition.
# Object owners retain their Qt/moc settings; this archive carries their objects
# and required libraries without compiling the implementation in each test.
add_library(pocketzip_window STATIC)
set_target_properties(pocketzip_window PROPERTIES AUTOMOC OFF AUTOUIC OFF)
target_compile_features(pocketzip_window PUBLIC cxx_std_23)
target_link_libraries(pocketzip_window
    PUBLIC Qt6::Widgets pocketzip_location pocketzip_folder_loader
    PRIVATE
        pocketzip_main_window pocketzip_native_menu_presentation pocketzip_panel_context_menu
        pocketzip_compression_ui
        pocketzip_panel_selection pocketzip_file_transfer pocketzip_filesystem_scan)

# Register the build-only group after all test consumers have been declared.
function(pocketzip_add_window_test_target)
    if(BUILD_TESTING)
        add_custom_target(pocketzip_window_tests)
        get_property(pocketzip_window_consumers DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
        foreach(consumer IN LISTS pocketzip_window_consumers)
            get_target_property(consumer_type ${consumer} TYPE)
            get_target_property(consumer_libraries ${consumer} LINK_LIBRARIES)
            if(consumer_type STREQUAL "EXECUTABLE" AND "pocketzip_window" IN_LIST consumer_libraries)
                add_dependencies(pocketzip_window_tests ${consumer})
            endif()
        endforeach()
    endif()
endfunction()
