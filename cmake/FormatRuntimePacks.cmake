# Group the existing archive handlers by license for the deployed runtime.
# The native engine with its unRAR-bearing decoder remains independent.
function(pocketzip_add_format_pack pack)
    set(sources)
    set(includes)
    set(libraries)
    set(definitions)
    foreach(owner IN LISTS ARGN)
        set(target pocketzip_${owner})
        get_target_property(owner_sources ${target} SOURCES)
        get_target_property(owner_includes ${target} INCLUDE_DIRECTORIES)
        get_target_property(owner_libraries ${target} LINK_LIBRARIES)
        get_target_property(owner_definitions ${target} COMPILE_DEFINITIONS)
        list(APPEND sources ${owner_sources})
        if(owner_includes)
            list(APPEND includes ${owner_includes})
        endif()
        if(owner_libraries)
            list(APPEND libraries ${owner_libraries})
        endif()
        if(owner_definitions)
            list(APPEND definitions ${owner_definitions})
        endif()
    endforeach()
    list(FILTER sources EXCLUDE REGEX "(moduleexports|brotlimodule)\\.(cpp|def)$")
    list(REMOVE_DUPLICATES sources)
    list(REMOVE_DUPLICATES includes)
    list(REMOVE_DUPLICATES libraries)
    list(REMOVE_DUPLICATES definitions)

    set(target pocketzip_format_${pack})
    add_library(${target} MODULE EXCLUDE_FROM_ALL ${sources} src/formats/common/moduleexports.cpp)
    target_include_directories(${target} PRIVATE ${includes})
    target_link_libraries(${target} PRIVATE ${libraries})
    target_compile_definitions(${target} PRIVATE ${definitions})
    set_target_properties(${target} PROPERTIES AUTOMOC OFF AUTOUIC OFF PREFIX ""
        OUTPUT_NAME pocketzip-format-${pack} C_STANDARD 11 C_STANDARD_REQUIRED ON)
    if(WIN32)
        target_sources(${target} PRIVATE src/formats/common/moduleexports.def)
    elseif(NOT APPLE)
        target_link_options(${target} PRIVATE "-Wl,-Bsymbolic")
    endif()
    if(NOT BUILD_TESTING)
        foreach(owner IN LISTS ARGN)
            set_target_properties(pocketzip_${owner} PROPERTIES EXCLUDE_FROM_ALL ON)
            get_target_property(old_name pocketzip_${owner} OUTPUT_NAME)
            set_property(GLOBAL APPEND PROPERTY POCKETZIP_REPLACED_FORMAT_FILES
                "${POCKETZIP_CODEC_RUNTIME_DIR}/Formats/${old_name}${CMAKE_SHARED_MODULE_SUFFIX}")
        endforeach()
    endif()
endfunction()

pocketzip_add_format_pack(gpl2 exfat fat ext squashfs ntfs hfs iso udf mbr erofs btrfs
    linux_frames brotli lz4_frame lzip encrypted_dmg)
pocketzip_add_format_pack(gpl3 f2fs xfs)

function(pocketzip_deploy_format_packs)
    add_dependencies(pocketzip pocketzip_format_gpl2 pocketzip_format_gpl3)
    if(BUILD_TESTING)
        return()
    endif()
    set(formats "${POCKETZIP_CODEC_RUNTIME_DIR}/Formats")
    get_property(old_files GLOBAL PROPERTY POCKETZIP_REPLACED_FORMAT_FILES)
    add_custom_target(pocketzip_packed_formats_runtime ALL
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${formats}"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "$<TARGET_FILE:pocketzip_format_gpl2>" "$<TARGET_FILE:pocketzip_format_gpl3>" "${formats}"
        COMMAND "${CMAKE_COMMAND}" -E rm -f ${old_files}
        DEPENDS pocketzip_format_gpl2 pocketzip_format_gpl3 VERBATIM)
    add_dependencies(pocketzip pocketzip_packed_formats_runtime)
endfunction()

function(pocketzip_install_format_packs)
    install(TARGETS pocketzip_format_gpl2 pocketzip_format_gpl3
        LIBRARY DESTINATION "${runtime_destination}/Formats"
        RUNTIME DESTINATION "${runtime_destination}/Formats")
    if(NOT BUILD_TESTING)
        set(runtime "${POCKETZIP_CODEC_RUNTIME_DIR}")
        if(WIN32)
            set(runtime "${POCKETZIP_WINDOWS_RUNTIME}")
        endif()
        install(FILES "${runtime}/Formats/pocketzip-format-extra${CMAKE_SHARED_MODULE_SUFFIX}"
            "${runtime}/Formats/pocketzip-format-rar${CMAKE_SHARED_MODULE_SUFFIX}"
            DESTINATION "${runtime_destination}/Formats")
    endif()
endfunction()
