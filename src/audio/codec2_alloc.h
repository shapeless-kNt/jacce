#ifndef JACCE_CODEC2_ALLOC_H
#define JACCE_CODEC2_ALLOC_H

#include <stddef.h>
#include <stdlib.h>

#ifdef __cplusplus
extern "C" {
#endif
void *jacce_codec2_malloc(size_t size);
void *jacce_codec2_calloc(size_t count, size_t size);
void jacce_codec2_free(void *pointer);
#ifdef __cplusplus
}
#endif

#define codec2_malloc jacce_codec2_malloc
#define codec2_calloc jacce_codec2_calloc
#define codec2_free jacce_codec2_free

#define malloc(size) jacce_codec2_malloc(size)
#define calloc(count, size) jacce_codec2_calloc(count, size)
#define free(pointer) jacce_codec2_free(pointer)

#endif
