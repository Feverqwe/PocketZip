# The GPL Linux-derived reader is a separate 7-Zip format module.
add_library(pocketzip_exfat MODULE
    src/formats/exfat/exfathandler.cpp src/formats/exfat/exfatstream.cpp
    src/formats/common/moduleexports.cpp src/formats/exfat/exfatreader.c
    src/formats/exfat/dir.c src/formats/exfat/fatent.c src/formats/exfat/super.c
    src/formats/exfat/balloc.c src/formats/exfat/misc.c src/compat/linux/time/time.c src/compat/linux/core/hweight.c
    src/compat/linux/core/string.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive/ArchiveExports.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/StreamUtils.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/PropId.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Windows/PropVariant.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Windows/TimeUtils.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/MyWindows.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/MyString.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/IntToString.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/StringConvert.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/UTFConvert.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Alloc.c)
target_include_directories(pocketzip_exfat PRIVATE src ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP)
target_link_libraries(pocketzip_exfat PRIVATE Threads::Threads)
set_target_properties(pocketzip_exfat PROPERTIES AUTOMOC OFF AUTOUIC OFF PREFIX "" OUTPUT_NAME pocketzip-format-exfat
    C_STANDARD 11 C_STANDARD_REQUIRED ON)
if(UNIX AND NOT APPLE)
    target_link_options(pocketzip_exfat PRIVATE "-Wl,-Bsymbolic")
endif()
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    qt_add_executable(exfat_tests tests/formats/exfat/exfat_tests.cpp tests/formats/exfat/support/exfat_fixture.cpp
        ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/MyWindows.cpp
        ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Windows/PropVariant.cpp
        ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/MyString.cpp
        ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/IntToString.cpp
        ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/StringConvert.cpp
        ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/UTFConvert.cpp
        ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Alloc.c)
    target_include_directories(exfat_tests PRIVATE ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP)
    set_target_properties(exfat_tests PROPERTIES AUTOMOC ON)
    target_link_libraries(exfat_tests PRIVATE Qt6::Test)
    target_compile_definitions(exfat_tests PRIVATE
        "POCKETZIP_EXFAT_MODULE=\"$<TARGET_FILE:pocketzip_exfat>\""
        "POCKETZIP_EXFAT_RUNTIME=\"${POCKETZIP_CODEC_RUNTIME_DIR}\"")
    if(WIN32)
        target_link_libraries(exfat_tests PRIVATE oleaut32)
    endif()
    add_dependencies(exfat_tests pocketzip_exfat)
    add_test(NAME exfat COMMAND exfat_tests -silent)
    set_tests_properties(exfat PROPERTIES TIMEOUT 45)
    qt_add_executable(exfat_backend_tests tests/formats/exfat/exfat_backend_tests.cpp tests/formats/exfat/support/exfat_fixture.cpp)
    set_target_properties(exfat_backend_tests PROPERTIES AUTOMOC ON)
    target_include_directories(exfat_backend_tests PRIVATE src)
    target_link_libraries(exfat_backend_tests PRIVATE pocketzip_panel Qt6::Test)
    target_compile_definitions(exfat_backend_tests PRIVATE
        "POCKETZIP_EXFAT_MODULE=\"$<TARGET_FILE:pocketzip_exfat>\""
        "POCKETZIP_EXFAT_RUNTIME=\"${POCKETZIP_CODEC_RUNTIME_DIR}\"")
    add_dependencies(exfat_backend_tests pocketzip_exfat)
    add_test(NAME exfat_backend COMMAND exfat_backend_tests -silent)
    set_tests_properties(exfat_backend PROPERTIES TIMEOUT 45)
endif()
if(WIN32)
    target_sources(pocketzip_exfat PRIVATE src/formats/common/moduleexports.def)
    target_link_libraries(pocketzip_exfat PRIVATE oleaut32)
endif()

function(pocketzip_deploy_exfat)
    add_custom_target(pocketzip_exfat_runtime ALL
        COMMAND "${CMAKE_COMMAND}" -E make_directory
            "${POCKETZIP_CODEC_RUNTIME_DIR}/Formats"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:pocketzip_exfat>"
            "${POCKETZIP_CODEC_RUNTIME_DIR}/Formats/$<TARGET_FILE_NAME:pocketzip_exfat>"
        DEPENDS pocketzip_exfat VERBATIM)
    add_dependencies(pocketzip pocketzip_exfat_runtime)
endfunction()
