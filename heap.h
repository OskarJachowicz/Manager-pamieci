#ifndef MY_MALLOC_HEAP_H
#define MY_MALLOC_HEAP_H

#include <unistd.h>
#include <stdint.h>
#include "custom_unistd.h"

enum pointer_type_t
{
    pointer_null,
    pointer_heap_corrupted,
    pointer_control_block,
    pointer_inside_fences,
    pointer_inside_data_block,
    pointer_unallocated,
    pointer_valid
};

typedef struct mem_block {
    size_t size;              // Rozmiar danych użytkownika
    unsigned int is_free;     // Status bloku: 1 - wolny, 0 - zajęty
    struct mem_block* next;   // Wskaźnik do następnego bloku
    struct mem_block* prev;   // Wskaźnik do poprzedniego bloku
    size_t padding; //padding
    size_t control_sum; //suma kontrolna
} mem_block_t;

int heap_setup(void);
void heap_clean(void);

void* heap_malloc(size_t size);
void* heap_calloc(size_t number, size_t size);
void* heap_realloc(void* memblock, size_t count);
void  heap_free(void* memblock);

size_t heap_get_largest_used_block_size(void);
enum pointer_type_t get_pointer_type(const void* const pointer);

int heap_validate(void);
#endif //MY_MALLOC_HEAP_H
