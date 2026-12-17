#pragma once
#include <stdint.h>
static const uint32_t MALLOC_CAP_INTERNAL = 1;
static const uint32_t MALLOC_CAP_8BIT = 2;
static unsigned int heapTestLibre = 80000;
static unsigned int heapTestBloc = 60000;
inline unsigned int heap_caps_get_free_size(uint32_t) { return heapTestLibre; }
inline unsigned int heap_caps_get_minimum_free_size(uint32_t) { return 70000; }
inline unsigned int heap_caps_get_largest_free_block(uint32_t) { return heapTestBloc; }
