#pragma once
#include <stddef.h>
#define MALLOC_CAP_SPIRAM 1
#define MALLOC_CAP_8BIT 2
void *heap_caps_malloc(size_t,int);void heap_caps_free(void *);

size_t heap_caps_get_free_size(unsigned caps);
#define MALLOC_CAP_DMA (1u<<3)
#define MALLOC_CAP_INTERNAL (1u<<11)
