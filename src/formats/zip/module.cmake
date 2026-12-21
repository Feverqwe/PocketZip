# Source ZIP handler and its codec/crypto/stream dependency closure.
# Baseline: docs/upstream-baseline.json.
add_library(pocketzip_zip STATIC
    src/archive/codecs/archiveexternalcodecs.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/7zStream.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Aes.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/AesOpt.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Bra.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Bra86.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/BraIA64.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Delta.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/LzFind.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/LzFindMt.c
    src/codecs/lzma/LzFindOpt.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Lzma2Dec.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Lzma2DecMt.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Lzma2Enc.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/LzmaDec.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/LzmaEnc.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/MtCoder.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/MtDec.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Ppmd8.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Ppmd8Dec.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Ppmd8Enc.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/Xz.c
    src/codecs/xz/XzDec.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/C/XzEnc.c
    src/codecs/xz/XzIn.c
    src/codecs/zstd/ZstdDec.c
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive/Common/HandlerOut.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive/Common/InStreamWithCRC.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive/Common/OutStreamWithCRC.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive/Common/ParseProperties.cpp
    src/formats/zip/ZipAddCommon.cpp
    src/formats/zip/ZipHandler.cpp
    src/formats/zip/ZipHandlerOut.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive/Zip/ZipIn.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive/Zip/ZipItem.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive/Zip/ZipOut.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive/Zip/ZipUpdate.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/CWrappers.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/InBuffer.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/MemBlocks.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/MethodId.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/OffsetStream.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/OutBuffer.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/OutMemStream.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/ProgressMt.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Common/ProgressUtils.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Compress/BitlDecoder.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Compress/ImplodeDecoder.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Compress/LzOutWindow.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Compress/LzfseDecoder.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Compress/Lzma2Encoder.cpp
    src/codecs/lzma/LzmaDecoder.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Compress/LzmaEncoder.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Compress/PpmdZip.cpp
    src/codecs/shrink/ShrinkDecoder.cpp
    src/codecs/xz/XzDecoder.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Compress/XzEncoder.cpp
    src/codecs/zstd/ZstdDecoder.cpp
    src/codecs/zstd/ZstdEncoder.cpp
    src/crypto/hmac/HmacSha1.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Crypto/MyAes.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Crypto/Pbkdf2HmacSha1.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Crypto/RandGen.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Crypto/WzAes.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Crypto/ZipCrypto.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Crypto/ZipStrong.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/MyVector.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Common/NewHandler.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Windows/PropVariantUtils.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Windows/Synchronization.cpp
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/Windows/TimeUtils.cpp
)
set_target_properties(pocketzip_zip PROPERTIES AUTOMOC OFF AUTOUIC OFF)
set_source_files_properties(src/crypto/hmac/HmacSha1.cpp PROPERTIES
    INCLUDE_DIRECTORIES "${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Crypto")
target_include_directories(pocketzip_zip PUBLIC src ${POCKETZIP_NATIVE_INCLUDE_DIR}/C ${POCKETZIP_7ZIP_SOURCE_DIR}/C ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP
    ${POCKETZIP_NATIVE_INCLUDE_DIR}/CPP/7zip/Archive/Common ${POCKETZIP_NATIVE_INCLUDE_DIR}/CPP/7zip/Archive/Zip
    ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive/Zip ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Compress)
set_source_files_properties(src/codecs/lzma/LzmaDecoder.cpp PROPERTIES
    INCLUDE_DIRECTORIES "${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Compress")
set_source_files_properties(src/codecs/xz/XzDecoder.cpp PROPERTIES
    INCLUDE_DIRECTORIES "${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Compress")
set_source_files_properties(src/codecs/zstd/ZstdDecoder.cpp PROPERTIES
    INCLUDE_DIRECTORIES "${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Compress")
set_source_files_properties(src/codecs/xz/XzIn.c src/codecs/xz/XzDec.c PROPERTIES
    INCLUDE_DIRECTORIES "${POCKETZIP_7ZIP_SOURCE_DIR}/C")
target_link_libraries(pocketzip_zip PUBLIC pocketzip_common pocketzip_zstd)

set_source_files_properties(src/codecs/zstd/ZstdEncoder.cpp PROPERTIES
    INCLUDE_DIRECTORIES "${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Compress")
set_source_files_properties(src/formats/zip/ZipAddCommon.cpp PROPERTIES
    INCLUDE_DIRECTORIES "${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Archive/Zip")

if(BUILD_TESTING)
    foreach(primitive hash aes pbkdf2)
        add_executable(crypto_${primitive}_tests tests/crypto/crypto_${primitive}_tests.cpp)
        set_target_properties(crypto_${primitive}_tests PROPERTIES AUTOMOC OFF AUTOUIC OFF)
        target_link_libraries(crypto_${primitive}_tests PRIVATE pocketzip_zip)
        add_test(NAME crypto_${primitive} COMMAND crypto_${primitive}_tests)
        set_tests_properties(crypto_${primitive} PROPERTIES TIMEOUT 15)
    endforeach()
    qt_add_executable(crypto_zip_tests tests/formats/zip/crypto_zip_tests.cpp)
    set_target_properties(crypto_zip_tests PROPERTIES AUTOMOC ON AUTOUIC OFF)
    target_include_directories(crypto_zip_tests PRIVATE tests)
    target_link_libraries(crypto_zip_tests PRIVATE pocketzip_zip Qt6::Test)
    target_compile_definitions(crypto_zip_tests PRIVATE
        "POCKETZIP_CRYPTO_REFERENCE_7Z=\"${POCKETZIP_CODEC_RUNTIME_DIR}/pocketzip-cli${CMAKE_EXECUTABLE_SUFFIX}\"")
    add_test(NAME crypto_zip COMMAND crypto_zip_tests -silent)
    set_tests_properties(crypto_zip PROPERTIES TIMEOUT 45)
    qt_add_executable(shared_checksum_tests tests/archive/shared_checksum_tests.cpp src/compat/linux/core/xxhash.c
        src/codecs/zlib/ZlibDecoder.cpp
        ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Compress/DeflateDecoder.cpp
        ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Compress/BitlDecoder.cpp
        ${POCKETZIP_7ZIP_SOURCE_DIR}/CPP/7zip/Compress/LzOutWindow.cpp)
    target_include_directories(shared_checksum_tests PRIVATE third_party)
    target_link_libraries(shared_checksum_tests PRIVATE pocketzip_zip pocketzip_zisofs_zlib Qt6::Test)
    add_test(NAME shared_checksum COMMAND shared_checksum_tests -silent)
    set_tests_properties(shared_checksum PROPERTIES TIMEOUT 30)
endif()
