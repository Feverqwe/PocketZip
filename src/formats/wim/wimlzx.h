#ifndef POCKETZIP_WIM_LZX_H
#define POCKETZIP_WIM_LZX_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifdef _MSC_VER
#define POCKETZIP_WIM_CALL __cdecl
#else
#define POCKETZIP_WIM_CALL
#endif

void *POCKETZIP_WIM_CALL pocketzip_wim_lzx_create(size_t chunk_size);
void POCKETZIP_WIM_CALL pocketzip_wim_lzx_destroy(void *compressor);
size_t POCKETZIP_WIM_CALL pocketzip_wim_lzx_compress(void *compressor, const void *input,
    size_t input_size, void *output, size_t output_capacity);

#undef POCKETZIP_WIM_CALL
#ifdef __cplusplus
}
#endif

#endif
