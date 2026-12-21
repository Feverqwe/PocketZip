# Official libzstd closure shared by encoders and block-decoder consumers.
file(GLOB zstd_sources CONFIGURE_DEPENDS
    "${POCKETZIP_DEPENDENCY_DIR}/zstd/lib/common/*.c"
    "${POCKETZIP_DEPENDENCY_DIR}/zstd/lib/compress/*.c"
    "${POCKETZIP_DEPENDENCY_DIR}/zstd/lib/decompress/*.c")
add_library(pocketzip_zstd STATIC ${zstd_sources})
target_compile_definitions(pocketzip_zstd PRIVATE ZSTD_DISABLE_ASM)
set_target_properties(pocketzip_zstd PROPERTIES AUTOMOC OFF AUTOUIC OFF
    POSITION_INDEPENDENT_CODE ON C_STANDARD 11 C_STANDARD_REQUIRED ON)
set_source_files_properties(src/codecs/zstd/ZstdDec.c PROPERTIES
    INCLUDE_DIRECTORIES "${POCKETZIP_7ZIP_SOURCE_DIR}/C")
set_source_files_properties(src/checksums/xxhash/Xxh64.c PROPERTIES
    INCLUDE_DIRECTORIES "${POCKETZIP_7ZIP_SOURCE_DIR}/C")
