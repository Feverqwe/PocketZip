cmake_minimum_required(VERSION 3.28)
project(pocketzip_native_dependencies LANGUAGES CXX)

include("${CMAKE_CURRENT_SOURCE_DIR}/../CxxStandard.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/../ModuleToolchain.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/../StaticAnalysis.cmake")
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/toolchain.json"
    CONTENT "{\"compiler\":\"${CMAKE_CXX_COMPILER_ID}\",\"version\":\"${CMAKE_CXX_COMPILER_VERSION}\",\"modules\":$<IF:$<BOOL:${POCKETZIP_ENABLE_DEPENDENCY_MODULES}>,true,false>}\n")

if(NOT POCKETZIP_RUNTIME_SOURCE_DIR)
    message(FATAL_ERROR "POCKETZIP_RUNTIME_SOURCE_DIR must select the prepared native source tree")
endif()

if(POCKETZIP_ENABLE_DEPENDENCY_MODULES)
    add_library(pocketzip_qemu_facade STATIC)
    target_sources(pocketzip_qemu_facade PUBLIC FILE_SET CXX_MODULES
        BASE_DIRS "${POCKETZIP_RUNTIME_SOURCE_DIR}/dependencies"
        FILES "${POCKETZIP_RUNTIME_SOURCE_DIR}/dependencies/qemu.cppm")
    set_target_properties(pocketzip_qemu_facade PROPERTIES POSITION_INDEPENDENT_CODE ON)
    if(MSVC)
        set_property(TARGET pocketzip_qemu_facade PROPERTY MSVC_RUNTIME_LIBRARY MultiThreaded)
        # Match the native NMake build, which keeps assertions enabled.
        string(REGEX REPLACE "(^|[ \t])[/-]D[ \t]*NDEBUG([ \t]|$)" " "
            CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE}")
        target_compile_options(pocketzip_qemu_facade PRIVATE
            /GR- /W4 /permissive- /Zc:__cplusplus)
        if(NOT "$ENV{VSCMD_ARG_TGT_ARCH}" MATCHES "^(arm|arm64)$")
            target_compile_options(pocketzip_qemu_facade PRIVATE /Gr)
        endif()
    else()
        target_compile_options(pocketzip_qemu_facade PRIVATE -Wall -Wextra -Wpedantic)
        target_compile_definitions(pocketzip_qemu_facade PRIVATE
            _REENTRANT _FILE_OFFSET_BITS=64 _LARGEFILE_SOURCE
            _GLIBCXX_ASSERTIONS=1 _LIBCPP_ENABLE_HARDENING=1
            _LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_EXTENSIVE)
    endif()
    pocketzip_configure_module_cache(pocketzip_qemu_facade)
    install(TARGETS pocketzip_qemu_facade ARCHIVE DESTINATION lib
        CXX_MODULES_BMI DESTINATION bmi)
    file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/facade-library.txt"
        CONTENT "$<TARGET_FILE:pocketzip_qemu_facade>\n")
endif()
pocketzip_track_analysis_inputs()
