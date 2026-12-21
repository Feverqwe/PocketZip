include_guard(GLOBAL)

function(pocketzip_configure_module_cache target)
    if(NOT MSVC)
        return()
    endif()
    get_target_property(pocketzip_launcher ${target} CXX_COMPILER_LAUNCHER)
    if(NOT pocketzip_launcher)
        return()
    endif()
    list(GET pocketzip_launcher 0 pocketzip_cache_executable)
    get_filename_component(pocketzip_cache_name "${pocketzip_cache_executable}" NAME_WE)
    if(pocketzip_cache_name STREQUAL "ccache")
        find_package(Python3 3.9 REQUIRED COMPONENTS Interpreter)
        set_property(TARGET ${target} PROPERTY CXX_COMPILER_LAUNCHER
            "${Python3_EXECUTABLE};${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../scripts/lib/module_cache_launcher.py;${pocketzip_launcher}")
    endif()
endfunction()

set(pocketzip_modules_supported OFF)
if(MSVC AND CMAKE_CXX_COMPILER_VERSION VERSION_GREATER_EQUAL 19.34)
    set(pocketzip_modules_supported ON)
elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU"
        AND CMAKE_CXX_COMPILER_VERSION VERSION_GREATER_EQUAL 16)
    set(pocketzip_modules_supported ON)
elseif(CMAKE_CXX_COMPILER_ID STREQUAL "Clang"
        AND CMAKE_CXX_COMPILER_VERSION VERSION_GREATER_EQUAL 16)
    get_filename_component(pocketzip_compiler_dir "${CMAKE_CXX_COMPILER}" DIRECTORY)
    string(REGEX MATCH "^[0-9]+" pocketzip_clang_major "${CMAKE_CXX_COMPILER_VERSION}")
    find_program(pocketzip_clang_scan_deps NAMES "clang-scan-deps-${pocketzip_clang_major}" clang-scan-deps
        HINTS "${pocketzip_compiler_dir}")
    if(CMAKE_CXX_COMPILER_CLANG_SCAN_DEPS OR pocketzip_clang_scan_deps)
        set(pocketzip_modules_supported ON)
    endif()
endif()

option(POCKETZIP_ENABLE_DEPENDENCY_MODULES "Import named modules for dependency facades"
    ${pocketzip_modules_supported})
if(POCKETZIP_ENABLE_DEPENDENCY_MODULES AND NOT pocketzip_modules_supported)
    message(FATAL_ERROR "Dependency modules require MSVC 19.34+, GCC 16+, or Clang 16+ with clang-scan-deps; GCC 14 fails to serialize this facade with sanitizers")
endif()
