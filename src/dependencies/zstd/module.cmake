# Official libzstd closure shared by encoders and block-decoder consumers.
file(GLOB zstd_sources CONFIGURE_DEPENDS
    "${POCKETZIP_DEPENDENCY_DIR}/zstd/lib/common/*.c"
    "${POCKETZIP_DEPENDENCY_DIR}/zstd/lib/compress/*.c"
    "${POCKETZIP_DEPENDENCY_DIR}/zstd/lib/decompress/*.c")
add_library(pocketzip_zstd STATIC ${zstd_sources})
target_compile_definitions(pocketzip_zstd PRIVATE ZSTD_MULTITHREAD)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux"
   AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|amd64|AMD64)$"
   AND CMAKE_C_COMPILER_ID MATCHES "^(GNU|Clang)$")
    enable_language(ASM)
    target_sources(pocketzip_zstd PRIVATE
        "${POCKETZIP_DEPENDENCY_DIR}/zstd/lib/decompress/huf_decompress_amd64.S")
elseif(MSVC AND CMAKE_C_COMPILER_ARCHITECTURE_ID STREQUAL "x64")
    enable_language(ASM_MASM)
    target_sources(pocketzip_zstd PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src/dependencies/zstd/huf_decompress_amd64_msvc.asm")
    target_compile_definitions(pocketzip_zstd PRIVATE
        $<$<COMPILE_LANGUAGE:C>:DYNAMIC_BMI2=1>
        $<$<COMPILE_LANGUAGE:C>:POCKETZIP_ZSTD_EXTERNAL_ASM>)
else()
    target_compile_definitions(pocketzip_zstd PRIVATE ZSTD_DISABLE_ASM)
endif()
target_link_libraries(pocketzip_zstd PRIVATE Threads::Threads)
set_target_properties(pocketzip_zstd PROPERTIES AUTOMOC OFF AUTOUIC OFF
    POSITION_INDEPENDENT_CODE ON C_STANDARD 11 C_STANDARD_REQUIRED ON)
set_source_files_properties(src/codecs/zstd/ZstdDec.c PROPERTIES
    INCLUDE_DIRECTORIES "${POCKETZIP_7ZIP_SOURCE_DIR}/C")
set_source_files_properties(src/checksums/xxhash/Xxh64.c PROPERTIES
    INCLUDE_DIRECTORIES "${POCKETZIP_7ZIP_SOURCE_DIR}/C")
