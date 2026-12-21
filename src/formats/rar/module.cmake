# Original RAR5/RAR7 decoder and handler support. The handler itself remains
# the single original Rar5Handler.cpp in the forced hash/arc registration object.
# Baseline: docs/upstream-baseline.json.
add_library(pocketzip_rar STATIC
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive/Common/FindSignature.cpp
    src/formats/common/HandlerCont.cpp
    src/codecs/common/Rar5Decoder.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Crypto/Rar5Aes.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Crypto/HmacSha256.cpp)
set_target_properties(pocketzip_rar PROPERTIES AUTOMOC OFF AUTOUIC OFF)
target_include_directories(pocketzip_rar PUBLIC ${POCKETZIP_NATIVE_INCLUDE_DIR}/CPP src ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP)
target_include_directories(pocketzip_rar PRIVATE ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive)
set_source_files_properties(src/codecs/common/Rar5Decoder.cpp PROPERTIES
    INCLUDE_DIRECTORIES "${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Compress")
target_compile_definitions(pocketzip_rar PUBLIC Z7_EXTERNAL_CODECS)
target_link_libraries(pocketzip_rar PUBLIC pocketzip_zip)
target_link_libraries(pocketzip_common PUBLIC pocketzip_rar)

add_library(pocketzip_rar_codec_registry OBJECT
    src/codecs/common/RarCodecsRegister.cpp)
set_target_properties(pocketzip_rar_codec_registry PROPERTIES AUTOMOC OFF AUTOUIC OFF)
target_include_directories(pocketzip_rar_codec_registry PRIVATE ${POCKETZIP_NATIVE_INCLUDE_DIR}/CPP src ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP)
target_compile_definitions(pocketzip_rar_codec_registry PRIVATE Z7_EXTERNAL_CODECS)
target_link_libraries(pocketzip_common PUBLIC pocketzip_rar_codec_registry
    $<TARGET_OBJECTS:pocketzip_rar_codec_registry>)
