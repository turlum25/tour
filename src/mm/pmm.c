#include "pmm.h"
#include "multiboot2.h"

#define PAGE_SHIFT 12               // 4096 = 2^12 - using shifts, not
#define PAGE_SIZE  (1u << PAGE_SHIFT) // division, avoids pulling in any
                                       // 64-bit libgcc division helpers
#define MAX_MANAGED_MEMORY (128u * 1024 * 1024) // only manage the first 128MB
#define MAX_PAGES  (MAX_MANAGED_MEMORY >> PAGE_SHIFT) // 32768
#define BITMAP_SIZE (MAX_PAGES / 8)                    // 4096 bytes

static unsigned char bitmap[BITMAP_SIZE];
static unsigned char allocated_bitmap[BITMAP_SIZE];
static unsigned int free_pages_count = 0;

// provided by linker.ld - the address right after the kernel's own
// image (code+data+bss). We only care about its ADDRESS, not its value.
extern unsigned char _kernel_end;

static inline void bitmap_set(unsigned int page)   { bitmap[page / 8] |= (unsigned char)(1 << (page % 8)); }
static inline void bitmap_clear(unsigned int page) { bitmap[page / 8] &= (unsigned char)~(1 << (page % 8)); }
static inline int  bitmap_test(unsigned int page)  { return bitmap[page / 8] & (1 << (page % 8)); }

static inline void allocated_set(unsigned int page)   { allocated_bitmap[page / 8] |= (unsigned char)(1 << (page % 8)); }
static inline void allocated_clear(unsigned int page) { allocated_bitmap[page / 8] &= (unsigned char)~(1 << (page % 8)); }
static inline int  allocated_test(unsigned int page)  { return allocated_bitmap[page / 8] & (1 << (page % 8)); }

static void reserve_page(unsigned int page)
{
    if (page < MAX_PAGES && !bitmap_test(page)) {
        bitmap_set(page);
        free_pages_count--;
    }

    if (page < MAX_PAGES) {
        allocated_clear(page);
    }
}

// mmap_tag_addr is a pointer to the multiboot2 MB2_TAG_MMAP tag itself
// (found by main.c walking the tag list), or 0 if none was present.
void pmm_init(unsigned int mmap_tag_addr)
{
    for (unsigned int i = 0; i < MAX_PAGES; i++) {
        bitmap_set(i);
        allocated_clear(i);
    }
    free_pages_count = 0;

    if (mmap_tag_addr != 0) {
        mb2_tag_mmap_t* mmap_tag = (mb2_tag_mmap_t*)mmap_tag_addr;

        if (mmap_tag->size < 16 || mmap_tag->entry_size < sizeof(mb2_mmap_entry_t)) {
            mmap_tag_addr = 0;
        } else {
            unsigned char* ptr = (unsigned char*)mmap_tag_addr + 16;
            unsigned char* end = (unsigned char*)mmap_tag_addr + mmap_tag->size;

            while (ptr <= end &&
                   (unsigned int)(end - ptr) >= sizeof(mb2_mmap_entry_t)) {
                mb2_mmap_entry_t* entry = (mb2_mmap_entry_t*)ptr;

                if (entry->type == 1 && entry->length != 0) {
                    unsigned long long region_end = entry->base_addr + entry->length;

                    if (region_end < entry->base_addr) {
                        region_end = ~0ULL;
                    }

                    if (region_end > MAX_MANAGED_MEMORY) {
                        region_end = MAX_MANAGED_MEMORY;
                    }

                    unsigned long long first =
                        (entry->base_addr + PAGE_SIZE - 1) >> PAGE_SHIFT;
                    unsigned long long last = region_end >> PAGE_SHIFT;

                    if (first < MAX_PAGES) {
                        for (unsigned int p = (unsigned int)first;
                             p < last && p < MAX_PAGES; p++) {
                            if (bitmap_test(p)) {
                                bitmap_clear(p);
                                free_pages_count++;
                            }
                        }
                    }
                }

                ptr += mmap_tag->entry_size;
            }
        }
    }

    // regardless of what the map reported free, ALWAYS reserve the
    // low 1MB (BIOS area, VGA memory, etc.) and everything our own
    // kernel image occupies - never hand these out as free pages
    for (unsigned int p = 0; p < 256 && p < MAX_PAGES; p++) {
        reserve_page(p);
    }

    unsigned int kernel_end_page =
        ((unsigned int)&_kernel_end + PAGE_SIZE - 1) >> PAGE_SHIFT;

    for (unsigned int p = 256; p < kernel_end_page && p < MAX_PAGES; p++) {
        reserve_page(p);
    }
}

void* pmm_alloc_page(void)
{
    for (unsigned int i = 0; i < MAX_PAGES; i++) {
        if (!bitmap_test(i)) {
            bitmap_set(i);
            allocated_set(i);
            free_pages_count--;
            return (void*)(i << PAGE_SHIFT);
        }
    }
    return (void*)0;
}

void pmm_free_page(void* addr)
{
    unsigned int address = (unsigned int)addr;

    if ((address & (PAGE_SIZE - 1)) != 0) return;

    unsigned int page = address >> PAGE_SHIFT;

    if (page < MAX_PAGES && allocated_test(page)) {
        allocated_clear(page);
        bitmap_clear(page);
        free_pages_count++;
    }
}

unsigned int pmm_get_free_page_count(void)  { return free_pages_count; }
unsigned int pmm_get_total_page_count(void) { return MAX_PAGES; }
