include(src/dependencies/apfscrypto/module.cmake)
add_library(pocketzip_dmg_crypto STATIC
    src/formats/encrypted-dmg/dmgcrypto.cpp
    src/crypto/hmac/HmacSha1.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Crypto/Pbkdf2HmacSha1.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Aes.c ${POCKETZIP_7ZIP_SOURCE_DIR}/C/AesOpt.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Sha1.c ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Sha1Opt.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/CpuArch.c)
target_include_directories(pocketzip_dmg_crypto PUBLIC src ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP)
set_target_properties(pocketzip_dmg_crypto PROPERTIES AUTOMOC OFF AUTOUIC OFF
    POSITION_INDEPENDENT_CODE ON)
add_library(pocketzip_encrypted_dmg MODULE
    src/formats/encrypted-dmg/encrypteddmghandler.cpp
    src/formats/encrypted-dmg/dmgdecryptstream.cpp
    src/formats/common/passwordguid.cpp
    src/formats/common/moduleexports.cpp src/formats/common/HandlerCont.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive/ArchiveExports.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/StreamUtils.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/StreamObjects.cpp
    src/archive/streams/LimitedStreams.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/ProgressUtils.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/PropId.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Compress/CopyCoder.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Windows/PropVariant.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/MyWindows.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/MyString.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/MyVector.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/IntToString.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/MyXml.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/StringToInt.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/StringConvert.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/UTFConvert.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Alloc.c)
target_include_directories(pocketzip_encrypted_dmg PRIVATE src ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP)
target_compile_definitions(pocketzip_encrypted_dmg PRIVATE POCKETZIP_CONTAINER_ONLY)
target_link_libraries(pocketzip_encrypted_dmg PRIVATE pocketzip_dmg_crypto pocketzip_des_core)
set_target_properties(pocketzip_encrypted_dmg PROPERTIES AUTOMOC OFF AUTOUIC OFF PREFIX "" OUTPUT_NAME pocketzip-format-encrypted-dmg)
if(UNIX AND NOT APPLE)
    target_link_options(pocketzip_encrypted_dmg PRIVATE "-Wl,-Bsymbolic")
endif()
if(WIN32)
    target_sources(pocketzip_encrypted_dmg PRIVATE src/formats/common/moduleexports.def)
    target_link_libraries(pocketzip_encrypted_dmg PRIVATE oleaut32)
endif()
function(pocketzip_deploy_encrypted_dmg)
    add_custom_target(pocketzip_encrypted_dmg_runtime ALL
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${POCKETZIP_CODEC_RUNTIME_DIR}/Formats"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:pocketzip_encrypted_dmg>"
            "${POCKETZIP_CODEC_RUNTIME_DIR}/Formats/$<TARGET_FILE_NAME:pocketzip_encrypted_dmg>"
        DEPENDS pocketzip_encrypted_dmg VERBATIM)
    add_dependencies(pocketzip pocketzip_encrypted_dmg_runtime)
endfunction()

if(BUILD_TESTING)
    qt_add_executable(encrypted_dmg_tests
        tests/formats/encrypted-dmg/encrypted_dmg_tests.cpp
        tests/formats/encrypted-dmg/dmgfixtures.cpp
        tests/formats/exfat/support/exfat_fixture.cpp
        src/formats/encrypted-dmg/dmgdecryptstream.cpp)
    set_target_properties(encrypted_dmg_tests PROPERTIES AUTOMOC ON)
    target_include_directories(encrypted_dmg_tests PRIVATE src tests ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP)
    target_link_libraries(encrypted_dmg_tests PRIVATE pocketzip_panel Qt6::Test
        pocketzip_dmg_crypto pocketzip_des_core)
    target_compile_definitions(encrypted_dmg_tests PRIVATE
        "POCKETZIP_DMG_MODULE=\"$<TARGET_FILE:pocketzip_encrypted_dmg>\""
        "POCKETZIP_DMG_HFS_MODULE=\"$<TARGET_FILE:pocketzip_hfs>\""
        "POCKETZIP_DMG_EXFAT_MODULE=\"$<TARGET_FILE:pocketzip_exfat>\""
        "POCKETZIP_DMG_RUNTIME=\"${POCKETZIP_CODEC_RUNTIME_DIR}\""
        "POCKETZIP_DMG_FIXTURES=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/encrypted-dmg\"")
    add_dependencies(encrypted_dmg_tests pocketzip_encrypted_dmg_runtime pocketzip_hfs_runtime pocketzip_exfat_runtime)
    add_test(NAME encrypted_dmg COMMAND encrypted_dmg_tests -silent)
    set_tests_properties(encrypted_dmg PROPERTIES TIMEOUT 120)
    qt_add_executable(encrypted_dmg_ui_tests tests/formats/encrypted-dmg/encrypted_dmg_ui_tests.cpp)
    set_target_properties(encrypted_dmg_ui_tests PROPERTIES AUTOMOC ON)
    target_link_libraries(encrypted_dmg_ui_tests PRIVATE pocketzip_window pocketzip_widget_dialog_fixtures Qt6::Test)
    target_include_directories(encrypted_dmg_ui_tests PRIVATE src tests)
    get_target_property(dmg_test_definitions encrypted_dmg_tests COMPILE_DEFINITIONS)
    target_compile_definitions(encrypted_dmg_ui_tests PRIVATE ${dmg_test_definitions})
    add_dependencies(encrypted_dmg_ui_tests pocketzip_encrypted_dmg_runtime pocketzip_hfs_runtime pocketzip_exfat_runtime)
    add_dependencies(encrypted_dmg_ui_tests pocketzip_smb_server)
    add_test(NAME encrypted_dmg_ui COMMAND encrypted_dmg_ui_tests -silent)
    set_tests_properties(encrypted_dmg_ui PROPERTIES TIMEOUT 60
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    if(APPLE)
        set_tests_properties(encrypted_dmg_ui PROPERTIES RESOURCE_LOCK pocketzip_native_ui
            ENVIRONMENT "QT_QPA_PLATFORM=cocoa")
        qt_add_executable(encrypted_dmg_network_tests tests/formats/encrypted-dmg/encrypted_dmg_network_tests.cpp)
        set_target_properties(encrypted_dmg_network_tests PROPERTIES AUTOMOC ON)
        target_include_directories(encrypted_dmg_network_tests PRIVATE src tests)
        target_compile_definitions(encrypted_dmg_network_tests PRIVATE ${dmg_test_definitions})
        target_link_libraries(encrypted_dmg_network_tests PRIVATE pocketzip_location Qt6::Test)
        add_dependencies(encrypted_dmg_network_tests pocketzip_smb_server pocketzip_native_mount pocketzip_encrypted_dmg_runtime pocketzip_exfat_runtime)
        add_test(NAME encrypted_dmg_network COMMAND encrypted_dmg_network_tests -silent)
        set_tests_properties(encrypted_dmg_network PROPERTIES TIMEOUT 180)
    endif()
endif()

include(src/formats/sparse-image/module.cmake)
