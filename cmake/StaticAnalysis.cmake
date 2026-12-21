include_guard(GLOBAL)

set(POCKETZIP_CLANG_TIDY_CONFIG "${CMAKE_CURRENT_LIST_DIR}/../.clang-tidy")
set(POCKETZIP_CLANG_TIDY_LAUNCHER "${CMAKE_CURRENT_LIST_DIR}/../scripts/lib/clang_tidy_launcher.py")
option(POCKETZIP_ENABLE_CLANG_TIDY "Run clang-tidy while compiling C++" OFF)
if(POCKETZIP_ENABLE_CLANG_TIDY)
    set(pocketzip_clang_tidy_names clang-tidy)
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        string(REGEX MATCH "^[0-9]+" pocketzip_clang_major "${CMAKE_CXX_COMPILER_VERSION}")
        list(PREPEND pocketzip_clang_tidy_names "clang-tidy-${pocketzip_clang_major}")
    endif()
    find_program(POCKETZIP_CLANG_TIDY_EXECUTABLE
        NAMES ${pocketzip_clang_tidy_names} REQUIRED)
    find_package(Python3 3.9 REQUIRED COMPONENTS Interpreter)
    set(CMAKE_CXX_CLANG_TIDY
        "${Python3_EXECUTABLE};${POCKETZIP_CLANG_TIDY_LAUNCHER};${POCKETZIP_CLANG_TIDY_EXECUTABLE};--config-file=${POCKETZIP_CLANG_TIDY_CONFIG}")
    execute_process(COMMAND "${POCKETZIP_CLANG_TIDY_EXECUTABLE}" --version
        OUTPUT_VARIABLE pocketzip_clang_tidy_version OUTPUT_STRIP_TRAILING_WHITESPACE
        COMMAND_ERROR_IS_FATAL ANY)
    string(REGEX MATCH "LLVM version ([0-9]+\\.[0-9]+\\.[0-9]+)"
        pocketzip_clang_tidy_release_match "${pocketzip_clang_tidy_version}")
    set(pocketzip_clang_tidy_release "${CMAKE_MATCH_1}")
    if(pocketzip_clang_tidy_version MATCHES "LLVM version ([0-9]+)" AND CMAKE_MATCH_1 GREATER_EQUAL 23)
        list(APPEND CMAKE_CXX_CLANG_TIDY --extra-arg=-Wlifetime-safety-permissive)
    endif()
endif()

# Register after targets exist. Analysis runs before the compiler-cache lookup,
# so changed diagnostics are checked even when unchanged object bytes are cached.
function(pocketzip_track_analysis_inputs)
    if(NOT POCKETZIP_ENABLE_CLANG_TIDY)
        return()
    endif()
    get_property(pocketzip_analysis_targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
    set(pocketzip_analysis_sources)
    foreach(pocketzip_target IN LISTS pocketzip_analysis_targets)
        get_target_property(pocketzip_sources ${pocketzip_target} SOURCES)
        get_target_property(pocketzip_module_sets ${pocketzip_target} CXX_MODULE_SETS)
        if(pocketzip_module_sets)
            if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
                message(FATAL_ERROR
                    "Clang-Tidy cannot read ${CMAKE_CXX_COMPILER_ID} module BMIs. "
                    "Use a separate Clang build with matching Clang-Tidy; "
                    "MSVC IFC and GCC GCM are not Clang module formats.")
            endif()
            if(NOT pocketzip_clang_tidy_release VERSION_EQUAL CMAKE_CXX_COMPILER_VERSION)
                message(FATAL_ERROR
                    "Module analysis requires Clang-Tidy ${CMAKE_CXX_COMPILER_VERSION} "
                    "to match the Clang compiler; selected "
                    "${POCKETZIP_CLANG_TIDY_EXECUTABLE} reports ${pocketzip_clang_tidy_release}.")
            endif()
        endif()
        foreach(pocketzip_set IN LISTS pocketzip_module_sets)
            if(pocketzip_set STREQUAL "CXX_MODULES")
                get_target_property(pocketzip_modules ${pocketzip_target} CXX_MODULE_SET)
            else()
                get_target_property(pocketzip_modules ${pocketzip_target} CXX_MODULE_SET_${pocketzip_set})
            endif()
            if(pocketzip_modules)
                list(APPEND pocketzip_sources ${pocketzip_modules})
            endif()
        endforeach()
        foreach(pocketzip_source IN LISTS pocketzip_sources)
            if(NOT pocketzip_source MATCHES "^\\$<"
                    AND pocketzip_source MATCHES "\\.(cpp|cxx|cc|cppm|ixx)$")
                list(APPEND pocketzip_analysis_sources "${pocketzip_source}")
            endif()
        endforeach()
    endforeach()
    if(pocketzip_analysis_sources)
        list(REMOVE_DUPLICATES pocketzip_analysis_sources)
        set_property(SOURCE ${pocketzip_analysis_sources} APPEND PROPERTY
            OBJECT_DEPENDS "${POCKETZIP_CLANG_TIDY_CONFIG};${POCKETZIP_CLANG_TIDY_LAUNCHER}")
    endif()
endfunction()
