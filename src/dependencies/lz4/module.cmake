# One official raw decoder for Frame, legacy LZ4 and filesystem consumers.
add_library(pocketzip_lz4 STATIC ${POCKETZIP_DEPENDENCY_DIR}/lz4/lib/lz4.c)
target_include_directories(pocketzip_lz4 PUBLIC ${POCKETZIP_DEPENDENCY_DIR}/lz4/lib)
set_target_properties(pocketzip_lz4 PROPERTIES AUTOMOC OFF AUTOUIC OFF
    POSITION_INDEPENDENT_CODE ON C_STANDARD 99 C_STANDARD_REQUIRED ON)

add_library(pocketzip_lz4_frame_core STATIC
    src/formats/lz4/lz4frameio.c
    ${POCKETZIP_DEPENDENCY_DIR}/lz4/lib/lz4hc.c ${POCKETZIP_DEPENDENCY_DIR}/lz4/lib/lz4frame.c)
target_include_directories(pocketzip_lz4_frame_core PRIVATE ${POCKETZIP_DEPENDENCY_DIR}/zstd/lib/common)
target_link_libraries(pocketzip_lz4_frame_core PUBLIC pocketzip_lz4 pocketzip_zstd)
set_target_properties(pocketzip_lz4_frame_core PROPERTIES AUTOMOC OFF AUTOUIC OFF
    POSITION_INDEPENDENT_CODE ON C_STANDARD 99 C_STANDARD_REQUIRED ON)
