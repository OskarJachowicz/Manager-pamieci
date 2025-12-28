#include <stdlib.h>
#include <unistd.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "custom_unistd.h"
#include "heap.h"
#include "tested_declarations.h"
#include "rdebug.h"

/*typedef struct mem_block {
    size_t size;                 // Rozmiar danych użytkownika
    bool is_free;                // Status bloku: 1 - wolny, 0 - zajęty
    struct memory_block* next;   // Wskaźnik do następnego bloku
    struct memory_block* prev;   // Wskaźnik do poprzedniego bloku
    size_t padding;              // padding za drugim plotkiem
} mem_block_t;
*/

#define PAGE_SIZE 4096
#define FENCE_SIZE 8
#define FENCE_PATTERN 0xFF
#define ALIGNED 8
void* heap_start = NULL;
void* heap_end = NULL;
mem_block_t* first_block = NULL;

int align_size(int size){
    return (size + ALIGNED - 1) & ~(ALIGNED - 1);
}

int heap_setup(void){
    if(heap_start != NULL) return -1;

    void* page = custom_sbrk(0);
    if(page == (void*)-1) return -1;

    heap_start = page;
    heap_end = (char *)page + 0;

    return 0;
}

void heap_clean(void){
    if(heap_start == NULL || heap_end == NULL) return;

    intptr_t heap_size = (char*)heap_end - (char*)heap_start;

    void* res = custom_sbrk(-heap_size);
    if(res == (void*)-1)
        return;

    heap_start = NULL;
    heap_end = NULL;
    first_block = NULL;
}

void* user_ptr(mem_block_t* block){
    return (void*)((char*)block + sizeof(mem_block_t) + FENCE_SIZE);
}
void* get_first_fence(mem_block_t* block){
    return (void*)((char*)block + sizeof(mem_block_t));
}
void* get_last_fence(mem_block_t* block){
    return (void*)((char*)block + sizeof(mem_block_t) + FENCE_SIZE + block->size);
}
void set_fence_pattern(void* fence_location){
    memset(fence_location, FENCE_PATTERN, FENCE_SIZE);
}

size_t count_contol_sum(mem_block_t* block){
    if(block == NULL) return 0;

    uint8_t* start = (uint8_t*)block;
    uint8_t* end = (uint8_t*) &block->control_sum;

    size_t sum = 0;
    for(uint8_t* ptr = start; ptr < end; ptr++){
        sum += *ptr;
    }

    return sum;
}

int is_next_block_aligned(mem_block_t* current, mem_block_t* next){
    uint8_t* expected_next_addr = (uint8_t*)current + sizeof(mem_block_t) + FENCE_SIZE + current->size + current->padding + FENCE_SIZE;

    if ((void*)next == (void*)expected_next_addr) return 1;
    else{
        printf("\nBLOKI ZLE USTAWIONE!!\n");
        return 0;
    }
}

void czy_nachodzi(mem_block_t* current, mem_block_t* next) {
    uint8_t* end_of_current = (uint8_t*)current + sizeof(mem_block_t) + FENCE_SIZE + current->size + current->padding + FENCE_SIZE;
    if ((uint8_t*)next < end_of_current) {
        printf("\nBLOKI NA SIEBIE NACHODZĄ!!!!\n");
    }
}

void* heap_malloc(size_t size){
    if(heap_start == NULL || heap_end == NULL || size < 1) return NULL;

    if(heap_validate() != 0)
        return NULL;

    size_t aligned_size = align_size(size);
    size_t padding_size = aligned_size - size;

    mem_block_t *block_ptr = first_block;
    while(block_ptr != NULL){
        if(block_ptr->is_free == 1 && block_ptr->size + block_ptr->padding >= size){
            intptr_t total_block_size = sizeof(mem_block_t) + (2 * FENCE_SIZE) + block_ptr->size + block_ptr->padding;
            intptr_t alloced_block_size = sizeof(mem_block_t) + (2 * FENCE_SIZE) + size + padding_size;
            intptr_t remaining_size = total_block_size - alloced_block_size;
            intptr_t min_split_size = sizeof(mem_block_t) + (2 * FENCE_SIZE) + ALIGNED;

            if(remaining_size >= min_split_size){
                block_ptr->size = size;
                block_ptr->padding = padding_size;
                block_ptr->is_free = 0;
                block_ptr->control_sum = count_contol_sum(block_ptr);

                set_fence_pattern(get_first_fence(block_ptr));
                set_fence_pattern(get_last_fence(block_ptr));

                void* second_block_addr = (char*)block_ptr + FENCE_SIZE + sizeof(mem_block_t) + block_ptr->size + FENCE_SIZE + block_ptr->padding;
                mem_block_t* second_block = (mem_block_t*)second_block_addr;

                second_block->size = remaining_size - sizeof(mem_block_t) - (2 * FENCE_SIZE);
                second_block->padding = 0;
                second_block->is_free = 1;
                block_ptr->control_sum = 0;
                second_block->prev = block_ptr;
                second_block->next = block_ptr->next;

                if(block_ptr->next != NULL){
                    block_ptr->next->prev = second_block;
                    block_ptr->next->control_sum = count_contol_sum(block_ptr->next);
                }
                block_ptr->next = second_block;

                set_fence_pattern(get_first_fence(second_block));
                set_fence_pattern(get_last_fence(second_block));

                block_ptr->control_sum = count_contol_sum(block_ptr);
                second_block->control_sum = count_contol_sum(second_block);

                return user_ptr(block_ptr);
            }
            else{
                block_ptr->is_free = 0;
                size_t new_padding = block_ptr->size + block_ptr->padding - size;
                block_ptr->size = size;
                block_ptr->padding = new_padding;

                set_fence_pattern(get_first_fence(block_ptr));
                set_fence_pattern(get_last_fence(block_ptr));

                block_ptr->control_sum = count_contol_sum(block_ptr);

                return user_ptr(block_ptr);
            }
        }
        block_ptr = block_ptr->next;
    }

    intptr_t needed_block_size = sizeof(mem_block_t) + (2 * FENCE_SIZE) + size + padding_size; //potrzebne miejsce na nowy blok
    void* new_memory = custom_sbrk(needed_block_size);
    if(new_memory == (void*)-1) return NULL;
    heap_end = custom_sbrk(0);

    mem_block_t* new_block = (mem_block_t*)new_memory;
    new_block->size = size;
    new_block->next = NULL;
    new_block->prev = NULL;
    new_block->control_sum = 0;
    new_block->is_free = 0;
    new_block->padding = padding_size;

    set_fence_pattern(get_first_fence(new_block));
    set_fence_pattern(get_last_fence(new_block));

    if(first_block == NULL){
        first_block = new_block;
    } else{
        mem_block_t* last = first_block;
        while(last->next != NULL){
            last = last->next;
        }
        last->next = new_block;
        new_block->prev = last;
        new_block->prev->control_sum = count_contol_sum(new_block->prev);
    }

    new_block->control_sum = count_contol_sum(new_block);
    return user_ptr(new_block);
}
void* heap_calloc(size_t number, size_t size){
    if(number < 1 || size < 1) return NULL;

    size_t total_size = number * size;
    void* user_block_ptr = heap_malloc(total_size);
    if(user_block_ptr == NULL) return NULL;

    memset(user_block_ptr, 0, total_size);

    return user_block_ptr;
}
void heap_free(void* memblock) {
    if(memblock == NULL || heap_validate() != 0) return;

    if(get_pointer_type(memblock) != pointer_valid) return;

    mem_block_t* curr_block_ptr = (mem_block_t*)((char*)memblock - FENCE_SIZE - sizeof(mem_block_t));

    if(curr_block_ptr->is_free == 1) return;

    curr_block_ptr->is_free = 1;
    curr_block_ptr->control_sum = count_contol_sum(curr_block_ptr);

    if(curr_block_ptr->next != NULL && curr_block_ptr->next->is_free == 1) {
        curr_block_ptr->size += sizeof(mem_block_t) + 2 * FENCE_SIZE + curr_block_ptr->padding + curr_block_ptr->next->size + curr_block_ptr->next->padding;
        curr_block_ptr->padding = 0;

        mem_block_t* next_next = curr_block_ptr->next->next;
        curr_block_ptr->next = next_next;
        if(next_next != NULL) {
            next_next->prev = curr_block_ptr;
            next_next->control_sum = count_contol_sum(next_next);
        }

        set_fence_pattern(get_first_fence(curr_block_ptr));
        set_fence_pattern(get_last_fence(curr_block_ptr));

        curr_block_ptr->control_sum = count_contol_sum(curr_block_ptr);
    }

    if(curr_block_ptr->prev != NULL && curr_block_ptr->prev->is_free == 1) {
        mem_block_t* prev_block = curr_block_ptr->prev;

        prev_block->size += sizeof(mem_block_t) + 2 * FENCE_SIZE + prev_block->padding + curr_block_ptr->size + curr_block_ptr->padding; // size liczony poprawnie
        prev_block->padding = 0;

        prev_block->next = curr_block_ptr->next;
        if(curr_block_ptr->next != NULL) {
            curr_block_ptr->next->prev = prev_block;
            curr_block_ptr->next->control_sum = count_contol_sum(curr_block_ptr->next);
        }

        set_fence_pattern(get_first_fence(prev_block));
        set_fence_pattern(get_last_fence(prev_block));

        prev_block->control_sum = count_contol_sum(prev_block);
    }
}

void* heap_realloc(void* memblock, size_t count) {
    if(heap_start == NULL || heap_end == NULL || heap_validate() != 0) return NULL;

    if(count == 0){
        heap_free(memblock);
        return NULL;
    }

    if(memblock == NULL)
        return heap_malloc(count);

    enum pointer_type_t ptr_type = get_pointer_type(memblock);
    if(ptr_type != pointer_valid && ptr_type != pointer_null)
        return NULL;

    mem_block_t* block_ptr = (mem_block_t*)((uint8_t*)memblock - FENCE_SIZE - sizeof(mem_block_t));
    size_t aligned_count = align_size(count);
    size_t padding_size = aligned_count - count;

    if(block_ptr->size == count) {
        return memblock;
    }
    else if(block_ptr->size + block_ptr->padding > count) {
        intptr_t total_block_size = sizeof(mem_block_t) + (2 * FENCE_SIZE) + block_ptr->size + block_ptr->padding;
        intptr_t alloced_block_size = sizeof(mem_block_t) + (2 * FENCE_SIZE) + count + padding_size;
        intptr_t remaining_size = total_block_size - alloced_block_size;
        intptr_t min_split_size = sizeof(mem_block_t) + (2 * FENCE_SIZE) + ALIGNED;

        if(remaining_size >= min_split_size) {
            block_ptr->size = count;
            block_ptr->padding = padding_size;
            block_ptr->is_free = 0;
            block_ptr->control_sum = count_contol_sum(block_ptr);

            set_fence_pattern(get_first_fence(block_ptr));
            set_fence_pattern(get_last_fence(block_ptr));

            void* second_block_addr = (char*)block_ptr + sizeof(mem_block_t) + FENCE_SIZE + block_ptr->size + FENCE_SIZE + block_ptr->padding;
            mem_block_t* second_block = (mem_block_t*)second_block_addr;

            second_block->size = remaining_size - sizeof(mem_block_t) - (2 * FENCE_SIZE);
            second_block->padding = 0;
            second_block->is_free = 1;
            second_block->control_sum = 0;
            second_block->prev = block_ptr;
            second_block->next = block_ptr->next;

            if(block_ptr->next != NULL) {
                block_ptr->next->prev = second_block;
                block_ptr->next->control_sum = count_contol_sum(block_ptr->next);
            }
            block_ptr->next = second_block;

            set_fence_pattern(get_first_fence(second_block));
            set_fence_pattern(get_last_fence(second_block));

            block_ptr->control_sum = count_contol_sum(block_ptr);
            second_block->control_sum = count_contol_sum(second_block);

            return memblock;
        }
        else {
            block_ptr->is_free = 0;
            size_t new_padding = block_ptr->size + block_ptr->padding - count;
            block_ptr->size = count;
            block_ptr->padding =  new_padding;

            set_fence_pattern(get_first_fence(block_ptr));
            set_fence_pattern(get_last_fence(block_ptr));

            block_ptr->control_sum = count_contol_sum(block_ptr);

            return memblock;
        }
    }
    else {
        if(block_ptr->next != NULL && block_ptr->next->is_free && (block_ptr->size + block_ptr->padding + sizeof(mem_block_t) + (2 * FENCE_SIZE) + block_ptr->next->size + block_ptr->next->padding >= count)) {

            intptr_t total_available = sizeof(mem_block_t) + (2 * FENCE_SIZE) + block_ptr->size + block_ptr->padding + sizeof(mem_block_t) + (2 * FENCE_SIZE) + block_ptr->next->size + block_ptr->next->padding;
            intptr_t total_alloc_size = sizeof(mem_block_t) + (2 * FENCE_SIZE) + count + padding_size;
            intptr_t min_size = sizeof(mem_block_t) + (2 * FENCE_SIZE) + ALIGNED;
            intptr_t remaining_size = total_available - total_alloc_size;
            intptr_t max_available_size = block_ptr->size + block_ptr->padding + sizeof(mem_block_t) + (2 * FENCE_SIZE) + block_ptr->next->size + block_ptr->next->padding;

            if(remaining_size >= min_size){
                block_ptr->size = max_available_size;
                block_ptr->padding = max_available_size - (align_size(block_ptr->size) + padding_size);

                mem_block_t* free_block = block_ptr->next;

                block_ptr->next = block_ptr->next->next;
                if(block_ptr->next != NULL){
                    block_ptr->next->prev = block_ptr;
                    block_ptr->next->control_sum = count_contol_sum(block_ptr->next);
                }

                free_block->size = 0;
                free_block->padding = 0;
                free_block->is_free = 0;
                free_block->control_sum = 0;
                free_block->prev = NULL;
                free_block->next = NULL;

                set_fence_pattern(get_first_fence(block_ptr));
                set_fence_pattern(get_last_fence(block_ptr));
                block_ptr->control_sum = count_contol_sum(block_ptr);


                intptr_t total_block_size = sizeof(mem_block_t) + (2 * FENCE_SIZE) + count + padding_size;
                intptr_t new_free_size = total_block_size - (sizeof(mem_block_t) + (2 * FENCE_SIZE) +  count + padding_size);
                if(new_free_size >= min_size){
                    block_ptr->size = count;
                    block_ptr->padding = padding_size;
                    block_ptr->is_free = 0;
                    block_ptr->control_sum = count_contol_sum(block_ptr);

                    set_fence_pattern(get_first_fence(block_ptr));
                    set_fence_pattern(get_last_fence(block_ptr));

                    void* second_block_addr = (uint8_t*)block_ptr + FENCE_SIZE + sizeof(mem_block_t) + block_ptr->size + FENCE_SIZE + block_ptr->padding;
                    mem_block_t* second_block = (mem_block_t*)second_block_addr;

                    second_block->size = new_free_size - sizeof(mem_block_t) - (2 * FENCE_SIZE);
                    second_block->padding = align_size(second_block->size) - second_block->size;
                    second_block->is_free = 1;
                    second_block->control_sum = 0;
                    second_block->prev = block_ptr;
                    second_block->next = block_ptr->next;

                    if(block_ptr->next != NULL){
                        block_ptr->next->prev = second_block;
                        block_ptr->next->control_sum = count_contol_sum(block_ptr->next);
                    }
                    block_ptr->next = second_block;

                    set_fence_pattern(get_first_fence(second_block));
                    set_fence_pattern(get_last_fence(second_block));
                }
                else{
                    block_ptr->size = count;
                    size_t new_padding = remaining_size + padding_size;
                    block_ptr->padding = new_padding;
                    block_ptr->is_free = 0;

                    set_fence_pattern(get_first_fence(block_ptr));
                    set_fence_pattern(get_last_fence(block_ptr));

                    block_ptr->control_sum = count_contol_sum(block_ptr);
                }
                return memblock;
            }
            else if(total_available == total_alloc_size){
                block_ptr->size = count;
                block_ptr->padding = 0;
                block_ptr->is_free = 0;

                mem_block_t* next_next = block_ptr->next->next;
                block_ptr->next = next_next;
                if(next_next != NULL){
                    next_next->prev = block_ptr;
                    next_next->control_sum = count_contol_sum(next_next);
                }

                set_fence_pattern(get_first_fence(block_ptr));
                set_fence_pattern(get_last_fence(block_ptr));

                block_ptr->control_sum = count_contol_sum(block_ptr);

                return memblock;
            }
            else{
                block_ptr->size = count;
                size_t new_padding = remaining_size + padding_size;
                block_ptr->padding = new_padding;
                block_ptr->is_free = 0;

                mem_block_t* next_next = block_ptr->next->next;
                block_ptr->next = next_next;
                if(next_next != NULL){
                    next_next->prev = block_ptr;
                    next_next->control_sum = count_contol_sum(next_next);
                }

                set_fence_pattern(get_first_fence(block_ptr));
                set_fence_pattern(get_last_fence(block_ptr));

                block_ptr->control_sum = count_contol_sum(block_ptr);

                return memblock;
            }
        }
        else if(block_ptr->next == NULL && ((void*)((uint8_t*)block_ptr + sizeof(mem_block_t) + (2 * FENCE_SIZE) + count + padding_size) >= heap_end)) { // blok jest na koncu sterty musi poprosic o dodatkowa pamiec SO
            size_t needed_extra = (count + padding_size) - (block_ptr->size + block_ptr->padding);

            void* new_memory = custom_sbrk(needed_extra);
            if(new_memory == (void*)-1) {
                void* new_ptr = heap_malloc(count);
                if(new_ptr == NULL) return NULL;

                if(new_ptr != memblock) memcpy(new_ptr, memblock, count < block_ptr->size ? count : block_ptr->size);

                if(new_ptr != memblock) heap_free(memblock);

                return new_ptr;
            }

            heap_end = custom_sbrk(0);
            block_ptr->size = count;
            block_ptr->padding = padding_size;

            set_fence_pattern(get_first_fence(block_ptr));
            set_fence_pattern(get_last_fence(block_ptr));

            block_ptr->control_sum = count_contol_sum(block_ptr);

            return memblock;
        }
        else {
            void* new_ptr = heap_malloc(count);
            if(new_ptr == NULL) return NULL;

            memcpy(new_ptr, memblock, count < block_ptr->size ? count : block_ptr->size);
            heap_free(memblock);

            return new_ptr;
        }
    }
}

size_t heap_get_largest_used_block_size(void){
    if(heap_start == NULL || heap_end == NULL || first_block == NULL || heap_validate() != 0) return 0;

    size_t max_size = 0;
    mem_block_t* curr_block_ptr = first_block;

    while(curr_block_ptr){
        if(curr_block_ptr->size > max_size && curr_block_ptr->is_free == 0) max_size = curr_block_ptr->size;

        curr_block_ptr = curr_block_ptr->next;
    }

    return max_size;
}

enum pointer_type_t get_pointer_type(const void* const pointer){
    if(pointer == NULL) return pointer_null;
    if(heap_start == NULL || heap_end == NULL) return pointer_unallocated;
    if(heap_validate() != 0) return pointer_heap_corrupted;
    if(pointer < heap_start || pointer >= heap_end) return pointer_unallocated;

    mem_block_t* curr_block_ptr = first_block;
    while(curr_block_ptr){
        void* control = (void*)curr_block_ptr;
        void* first_fence = get_first_fence(curr_block_ptr);
        void* user_block = user_ptr(curr_block_ptr);
        void* second_fence = get_last_fence(curr_block_ptr);
        void* block_end = (char*)second_fence + FENCE_SIZE;

        if(pointer < control || pointer >= block_end){
            curr_block_ptr = curr_block_ptr->next;
            continue;
        }

        if(pointer >= control && pointer < block_end && curr_block_ptr->is_free == 1)
            return pointer_unallocated;

        if(pointer >= control && pointer < first_fence)
            return pointer_control_block;

        if((pointer >= first_fence && pointer < user_block) || (pointer >= second_fence && pointer < block_end))
            return pointer_inside_fences;

        if(pointer == user_block && curr_block_ptr->is_free == 0)
            return pointer_valid;

        if(pointer == user_block && curr_block_ptr->is_free == 1)
            return pointer_unallocated;

        if(pointer > user_block && pointer < second_fence && curr_block_ptr->is_free == 0)
            return pointer_inside_data_block;

        if(pointer > user_block && pointer < second_fence && curr_block_ptr->is_free == 1)
            return pointer_unallocated;
    }

    return pointer_unallocated;
}

int heap_validate(void){
    if(heap_start == NULL || heap_end == NULL)
        return 2;

    if(first_block != NULL && ((void*)first_block >= heap_end || (void*)first_block < heap_start))
        return 3;

    mem_block_t* curr_block_ptr = first_block;
    while(curr_block_ptr){

        if((void*)curr_block_ptr >= heap_end || (void*)curr_block_ptr < heap_start)
            return 3;

        if(curr_block_ptr->next != NULL && ((void*)curr_block_ptr->next >= heap_end || (void*)curr_block_ptr->next < heap_start))
            return 3;

        if(curr_block_ptr->prev != NULL && ((void*)curr_block_ptr->prev >= heap_end || (void*)curr_block_ptr->prev < heap_start))
            return 3;

        size_t check_control_sum = count_contol_sum(curr_block_ptr);
        if(check_control_sum != curr_block_ptr->control_sum)
            return 3;

        if(curr_block_ptr->is_free == 0){

            void* first_fence = get_first_fence(curr_block_ptr);
            if(first_fence < heap_start || first_fence >= heap_end) return 3;

            void* second_fence = get_last_fence(curr_block_ptr);
            if(second_fence < heap_start || second_fence >= heap_end) return 3;

            for(int i = 0; i < FENCE_SIZE; i++){
                if(*((unsigned char*)first_fence + i) != FENCE_PATTERN || *((unsigned char*)second_fence + i) != FENCE_PATTERN){
                    return 1;
                }
            }
        }

        curr_block_ptr = curr_block_ptr->next;
    }
    return 0;
}

