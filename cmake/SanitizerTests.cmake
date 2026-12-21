# Apply after every test has received its ordinary deadline and environment.
if(NOT POCKETZIP_ENABLE_SANITIZERS OR
        NOT CMAKE_BUILD_TYPE MATCHES "^(Debug|RelWithDebInfo)$")
    return()
endif()

if(MSVC)
    get_filename_component(pocketzip_msvc_runtime_dir "${CMAKE_CXX_COMPILER}" DIRECTORY)
    function(pocketzip_find_test_runtime_files output)
        set(CMAKE_INSTALL_DEBUG_LIBRARIES TRUE)
        set(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS_SKIP TRUE)
        include(InstallRequiredSystemLibraries)
        file(GLOB asan_runtime "${pocketzip_msvc_runtime_dir}/clang_rt.asan_dynamic-*.dll")
        if(NOT asan_runtime)
            message(FATAL_ERROR "The selected MSVC toolchain is missing its ASan runtime DLL")
        endif()
        set(${output} "${CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS};${asan_runtime}" PARENT_SCOPE)
    endfunction()
    pocketzip_find_test_runtime_files(pocketzip_msvc_runtime_files)
    string(JOIN "|" pocketzip_test_runtime_libraries ${pocketzip_msvc_runtime_files})
    # The official console restricts DLL search to application/system folders.
    # Keep the instrumented deployment self-contained instead of weakening it.
    add_custom_target(pocketzip_sanitizer_runtime ALL
        COMMAND ${CMAKE_COMMAND} -E make_directory
            "${POCKETZIP_CODEC_RUNTIME_DIR}"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${pocketzip_msvc_runtime_files}
            "${POCKETZIP_CODEC_RUNTIME_DIR}"
        VERBATIM)
    get_property(pocketzip_runtime_targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
    foreach(runtime_target IN LISTS pocketzip_runtime_targets)
        if(runtime_target MATCHES "_runtime$" AND
                NOT runtime_target STREQUAL "pocketzip_sanitizer_runtime")
            add_dependencies(${runtime_target} pocketzip_sanitizer_runtime)
        endif()
    endforeach()
endif()
get_directory_property(pocketzip_instrumented_tests TESTS)
foreach(pocketzip_test IN LISTS pocketzip_instrumented_tests)
    set_property(TEST ${pocketzip_test} APPEND PROPERTY ENVIRONMENT "POCKETZIP_TEST_SANITIZERS=1")
    get_property(pocketzip_test_timeout TEST ${pocketzip_test} PROPERTY TIMEOUT)
    if(pocketzip_test_timeout)
        math(EXPR pocketzip_test_timeout "${pocketzip_test_timeout} * 3")
        set_property(TEST ${pocketzip_test} PROPERTY TIMEOUT ${pocketzip_test_timeout})
    endif()
    # Reserve two scheduler slots for the larger instrumented codec images.
    get_property(pocketzip_test_processors TEST ${pocketzip_test} PROPERTY PROCESSORS)
    if(NOT pocketzip_test_processors OR pocketzip_test_processors LESS 2)
        set_property(TEST ${pocketzip_test} PROPERTY PROCESSORS 2)
    endif()
    if(MSVC)
        set_property(TEST ${pocketzip_test} APPEND PROPERTY ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:${pocketzip_msvc_runtime_dir}")
        set_property(TEST ${pocketzip_test} APPEND PROPERTY ENVIRONMENT
            "POCKETZIP_TEST_RUNTIME_LIBRARIES=${pocketzip_test_runtime_libraries}")
    endif()
endforeach()
