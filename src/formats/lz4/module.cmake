add_library(pocketzip_lz4_frame MODULE
    src/formats/lz4/Lz4FrameHandler.cpp src/formats/lz4/lz4framestream.cpp
    src/formats/lz4/lz4indexedstream.cpp src/formats/common/moduleexports.cpp
    src/formats/common/framedarchive.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive/ArchiveExports.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive/Common/DummyOutStream.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/ProgressUtils.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/StreamUtils.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/PropId.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Windows/PropVariant.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/MyWindows.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/MyString.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/IntToString.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/StringConvert.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/UTFConvert.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Alloc.c)
target_include_directories(pocketzip_lz4_frame PRIVATE src ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP
    ${POCKETZIP_DEPENDENCY_DIR}/lz4/lib)
set_target_properties(pocketzip_lz4_frame PROPERTIES AUTOMOC OFF AUTOUIC OFF PREFIX "" OUTPUT_NAME pocketzip-format-lz4-frame
    C_STANDARD 99 C_STANDARD_REQUIRED ON)
if(UNIX AND NOT APPLE)
    target_link_options(pocketzip_lz4_frame PRIVATE "-Wl,-Bsymbolic")
endif()
if(WIN32)
    target_sources(pocketzip_lz4_frame PRIVATE src/formats/common/moduleexports.def)
    target_link_libraries(pocketzip_lz4_frame PRIVATE oleaut32)
endif()

function(pocketzip_deploy_lz4_frame)
    add_custom_target(pocketzip_lz4_frame_runtime ALL
        COMMAND "${CMAKE_COMMAND}" -E make_directory
            "${POCKETZIP_CODEC_RUNTIME_DIR}/Formats"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:pocketzip_lz4_frame>"
            "${POCKETZIP_CODEC_RUNTIME_DIR}/Formats/$<TARGET_FILE_NAME:pocketzip_lz4_frame>"
        DEPENDS pocketzip_lz4_frame VERBATIM)
    add_dependencies(pocketzip pocketzip_lz4_frame_runtime)
endfunction()

if(BUILD_TESTING)
    qt_add_executable(lz4_frame_tests tests/formats/lz4/lz4_frame_tests.cpp
        src/formats/lz4/lz4framestream.cpp src/formats/lz4/lz4indexedstream.cpp)
    set_target_properties(lz4_frame_tests PROPERTIES AUTOMOC ON)
    target_include_directories(lz4_frame_tests PRIVATE src ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP ${POCKETZIP_DEPENDENCY_DIR}/lz4/lib)
    target_link_libraries(lz4_frame_tests PRIVATE pocketzip_panel Qt6::Test)
    target_compile_definitions(lz4_frame_tests PRIVATE
        "POCKETZIP_LZ4_MODULE=\"$<TARGET_FILE:pocketzip_lz4_frame>\""
        "POCKETZIP_LZ4_LEGACY_MODULE=\"$<TARGET_FILE:pocketzip_linux_frames>\""
        "POCKETZIP_LZ4_RUNTIME=\"${POCKETZIP_CODEC_RUNTIME_DIR}\"")
    add_dependencies(lz4_frame_tests pocketzip_lz4_frame_runtime pocketzip_linux_frames_runtime)
    add_test(NAME lz4_frame COMMAND lz4_frame_tests -silent)
    set_tests_properties(lz4_frame PROPERTIES TIMEOUT 60)
endif()
