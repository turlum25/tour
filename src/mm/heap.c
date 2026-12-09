#include "heap.h"
#include "pmm.h"

#define PAGE_SIZE          4096
#define HEAP_INITIAL_PAGES 2048
#define MIN_SPLIT_SIZE     16
#define ALIGNMENT          8
#define HEAP_MAGIC         0x48454150u

typedef struct heap_block {
    unsigned int size;
    unsigned int magic;
    int free;
    struct heap_block* next;
    struct heap_block* prev;
    unsigned int pad;
} heap_block_t;

static heap_block_t* heap_head = (heap_block_t*)0;
static unsigned int used_bytes = 0;
static unsigned int free_bytes = 0;

static unsigned int align_up(unsigned int n, unsigned int align)
{
    return (n + align - 1) & ~(align - 1);
}

static void try_merge(heap_block_t* block, heap_block_t* neighbor, int neighbor_is_next);

static heap_block_t* heap_extend(unsigned int min_pages) {
    unsigned int pages = (min_pages < 256) ? 256 : min_pages;

    void* rejected[64];
    int rejected_count = 0;
    void* first = (void*)0;
    unsigned int got = 0;

    while (1) {
        first = pmm_alloc_page();
        if (!first) break;

        got = 1;
        unsigned char* expected_next = (unsigned char*)first + PAGE_SIZE;

        while (got < pages) {
            void* page = pmm_alloc_page();
            if (!page) break;
            if ((unsigned char*)page != expected_next) {
                pmm_free_page(page);
                break;
            }
            expected_next += PAGE_SIZE;
            got++;
        }

        if (got >= min_pages || rejected_count >= 64) {
            break;
        }

        for (unsigned int i = 0; i < got; i++) {
            if (rejected_count < 64) {
                rejected[rejected_count++] = (unsigned char*)first + i * PAGE_SIZE;
            } else {
                pmm_free_page((unsigned char*)first + i * PAGE_SIZE);
            }
        }
        first = (void*)0;
    }

    for (int i = 0; i < rejected_count; i++) {
        pmm_free_page(rejected[i]);
    }

    if (!first) return (heap_block_t*)0;

    heap_block_t* block = (heap_block_t*)first;
    block->size = got * PAGE_SIZE - sizeof(heap_block_t);
    block->magic = HEAP_MAGIC;
    block->free = 1;
    block->next = (heap_block_t*)0;
    block->prev = (heap_block_t*)0;
    block->pad = 0;
    free_bytes += block->size;

    if (!heap_head) {
        heap_head = block;
    } else {
        heap_block_t* cur = heap_head;
        while (cur->next && cur->next->magic == HEAP_MAGIC) cur = cur->next;
        if ((unsigned char*)cur + sizeof(heap_block_t) + cur->size == (unsigned char*)block && cur->free) {
            cur->size += sizeof(heap_block_t) + block->size;
            free_bytes += sizeof(heap_block_t);
        } else {
            block->prev = cur;
            cur->next = block;
        }
    }

    return block;
}

void heap_init(void)
{
    heap_head = (heap_block_t*)0;
    used_bytes = 0;
    free_bytes = 0;

    heap_extend(HEAP_INITIAL_PAGES);
}

void* kmalloc(unsigned int size)
{
    if (size == 0) {
        return (void*)0;
    }

    size = align_up(size + 16, ALIGNMENT);

    heap_block_t* block = heap_head;
    while (block != (heap_block_t*)0) {
        if (block->magic != HEAP_MAGIC) {
            break;
        }
        if (block->free && block->size >= size) {
            break;
        }
        block = block->next;
    }

    if (block == (heap_block_t*)0 || block->magic != HEAP_MAGIC) {
        unsigned int need_pages = (size + sizeof(heap_block_t) + PAGE_SIZE - 1) / PAGE_SIZE;
        if (need_pages < 1) {
            need_pages = 1;
        }

        block = heap_extend(need_pages);
        if (block == (heap_block_t*)0 || block->size < size) {
            return (void*)0;
        }
    }

    if (block->size >= size + sizeof(heap_block_t) + MIN_SPLIT_SIZE) {
        heap_block_t* remainder = (heap_block_t*)((unsigned char*)block + sizeof(heap_block_t) + size);
        remainder->size = block->size - size - sizeof(heap_block_t);
        remainder->magic = HEAP_MAGIC;
        remainder->free = 1;
        remainder->next = block->next;
        remainder->prev = block;
        remainder->pad = 0;
        if (block->next != (heap_block_t*)0 && block->next->magic == HEAP_MAGIC) {
            block->next->prev = remainder;
        }
        block->next = remainder;
        block->size = size;
    }

    block->free = 0;
    free_bytes -= block->size;
    used_bytes += block->size;

    return (void*)((unsigned char*)block + sizeof(heap_block_t));
}

static void try_merge(heap_block_t* block, heap_block_t* neighbor, int neighbor_is_next)
{
    if (neighbor == (heap_block_t*)0 || neighbor->magic != HEAP_MAGIC || !neighbor->free) {
        return;
    }

    heap_block_t* lower  = neighbor_is_next ? block : neighbor;
    heap_block_t* higher = neighbor_is_next ? neighbor : block;

    unsigned char* lower_end = (unsigned char*)lower + sizeof(heap_block_t) + lower->size;
    if (lower_end != (unsigned char*)higher) {
        return;
    }

    lower->size += sizeof(heap_block_t) + higher->size;
    lower->next = higher->next;
    if (higher->next != (heap_block_t*)0 && higher->next->magic == HEAP_MAGIC) {
        higher->next->prev = lower;
    }
}

void kfree(void* ptr)
{
    if (ptr == (void*)0) {
        return;
    }

    heap_block_t* block = (heap_block_t*)((unsigned char*)ptr - sizeof(heap_block_t));
    if (block->magic != HEAP_MAGIC || block->free) {
        return;
    }

    block->free = 1;
    used_bytes -= block->size;
    free_bytes += block->size;

    try_merge(block, block->next, 1);
    try_merge(block, block->prev, 0);
}

unsigned int heap_get_free_bytes(void) { return free_bytes; }
unsigned int heap_get_used_bytes(void) { return used_bytes; }
