#include "wimlzx.h"

#include "wimlib/compressor_ops.h"
#include "wimlib/util.h"

#include <stdlib.h>

void *wimlib_malloc(size_t size)
{
    return malloc(size);
}

void wimlib_free_memory(void *ptr)
{
    free(ptr);
}

void *pocketzip_wim_lzx_create(size_t chunk_size)
{
    void *compressor = NULL;
    if (lzx_compressor_ops.create_compressor(chunk_size, 50, false, &compressor) != 0)
        return NULL;
    return compressor;
}

void pocketzip_wim_lzx_destroy(void *compressor)
{
    if (compressor)
        lzx_compressor_ops.free_compressor(compressor);
}

size_t pocketzip_wim_lzx_compress(void *compressor, const void *input,
    size_t input_size, void *output, size_t output_capacity)
{
    return lzx_compressor_ops.compress(input, input_size, output, output_capacity, compressor);
}
