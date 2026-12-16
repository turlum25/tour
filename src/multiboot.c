#include <stdint.h>
#include "fb.h"
#include "headers/screen.h"
#include "mm/pmm.h"

#define MULTIBOOT2_BOOTLOADER_MAGIC 0x36D76289u
#define MULTIBOOT2_TAG_END          0u
#define MULTIBOOT2_TAG_MMAP         6u
#define MULTIBOOT2_TAG_FRAMEBUFFER  8u
#define MULTIBOOT2_MEMORY_AVAILABLE 1u
#define RAM_TOTAL_HANDOFF           ((volatile uint32_t *)0x7E00u)

typedef struct {
    uint32_t total_size;
    uint32_t reserved;
} __attribute__((packed)) mb2_info_t;

typedef struct {
    uint32_t type;
    uint32_t size;
} __attribute__((packed)) mb2_tag_t;

typedef struct {
    uint32_t type;
    uint32_t size;
    uint32_t entry_size;
    uint32_t entry_version;
} __attribute__((packed)) mb2_tag_mmap_t;

typedef struct {
    uint64_t address;
    uint64_t length;
    uint32_t type;
    uint32_t reserved;
} __attribute__((packed)) mb2_mmap_entry_t;

typedef struct {
    uint32_t type;
    uint32_t size;
    uint64_t framebuffer_addr;
    uint32_t framebuffer_pitch;
    uint32_t framebuffer_width;
    uint32_t framebuffer_height;
    uint8_t framebuffer_bpp;
    uint8_t framebuffer_type;
    uint16_t reserved;
} __attribute__((packed)) mb2_tag_framebuffer_t;

void multiboot_capture_ram(uint32_t magic, uint32_t info_address)
{
    if (magic != MULTIBOOT2_BOOTLOADER_MAGIC || info_address == 0) {
        return;
    }

    const mb2_info_t *info =
        (const mb2_info_t *)(uintptr_t)info_address;

    if (info->total_size < 16u) {
        return;
    }

    uint32_t offset = 8u;
    uint32_t total_kilobytes = 0;
    uint32_t mmap_address = 0;

    while (offset <= info->total_size - 8u) {
        const mb2_tag_t *tag =
            (const mb2_tag_t *)(uintptr_t)(info_address + offset);

        if (tag->size < 8u ||
            tag->size > info->total_size - offset) {
            break;
        }

        if (tag->type == MULTIBOOT2_TAG_MMAP) {
            const mb2_tag_mmap_t *mmap =
                (const mb2_tag_mmap_t *)tag;

            if (mmap->size >= 16u &&
                mmap->entry_size >= sizeof(mb2_mmap_entry_t)) {

                mmap_address = (uint32_t)(uintptr_t)mmap;

                uint32_t entry_offset = 16u;

                while (entry_offset <= mmap->size - 16u &&
                       mmap->entry_size <= mmap->size - entry_offset) {

                    const mb2_mmap_entry_t *entry =
                        (const mb2_mmap_entry_t *)
                        ((const uint8_t *)mmap + entry_offset);

                    if (entry->type == MULTIBOOT2_MEMORY_AVAILABLE) {
                        total_kilobytes +=
                            (uint32_t)(entry->length >> 10);
                    }

                    entry_offset += mmap->entry_size;
                }
            }
        }

        if (tag->type == MULTIBOOT2_TAG_FRAMEBUFFER &&
            tag->size >= sizeof(mb2_tag_framebuffer_t)) {

            const mb2_tag_framebuffer_t *fb =
                (const mb2_tag_framebuffer_t *)tag;

            if (fb->framebuffer_type == 1) {
                screen_init(
                    fb->framebuffer_addr,
                    fb->framebuffer_pitch,
                    fb->framebuffer_width,
                    fb->framebuffer_height,
                    fb->framebuffer_bpp
                );
            }
        }

        if (tag->type == MULTIBOOT2_TAG_END) {
            break;
        }

        offset = (offset + tag->size + 7u) & ~7u;
    }

    *RAM_TOTAL_HANDOFF = total_kilobytes;

    if (mmap_address != 0) {
        pmm_init(mmap_address);
    }
}
