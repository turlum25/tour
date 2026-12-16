#include "paging.h"
#include "pmm.h"

#define PAGE_SIZE          4096
#define ENTRIES_PER_TABLE  1024
#define TABLE_SPAN         (ENTRIES_PER_TABLE * PAGE_SIZE) // 4MB per table
#define IDENTITY_MAP_MB    128   // MUST match pmm.c's MAX_MANAGED_MEMORY
#define TABLES_NEEDED      (IDENTITY_MAP_MB / 4) // each table covers 4MB

// extra page tables reserved for mapping in anything outside the low
// 128MB: the framebuffer (mapped once at boot by paging_init) and,
// later, whatever MMIO BARs drivers discover via PCI and map on demand
// via paging_map_region (XHCI etc). 8 tables = up to 32MB, which
// comfortably covers a 1080p 32bpp framebuffer (~8MB, worst case 2
// tables if badly misaligned) with plenty left over for a handful of
// controller BARs, which are typically well under 1MB each.
#define EXTRA_TABLES 8

#define PAGE_PRESENT 0x1
#define PAGE_RW      0x2
#define USERSPACE    0x4

static unsigned int page_directory[ENTRIES_PER_TABLE] __attribute__((aligned(4096)));
static unsigned int page_tables[TABLES_NEEDED][ENTRIES_PER_TABLE] __attribute__((aligned(4096)));
static unsigned int extra_page_tables[EXTRA_TABLES][ENTRIES_PER_TABLE] __attribute__((aligned(4096)));

// how many of extra_page_tables[] have been handed out so far. MUST
// persist across calls - paging_init()'s framebuffer mapping and any
// later paging_map_region() calls share this one pool, and if this
// reset to 0 on every call, a second call would silently reuse (and
// corrupt) a table an earlier call is still using.
static unsigned int next_extra_table = 0;

static void enable_paging(unsigned int page_directory_phys)
{
    asm volatile("mov %0, %%cr3" :: "r"(page_directory_phys) : "memory");

    unsigned int cr0;
    asm volatile("mov %%cr0, %0" : "=r"(cr0));
    cr0 |= 0x80010000; /* paging + supervisor write protection */
    asm volatile("mov %0, %%cr0" :: "r"(cr0) : "memory");
}

// identity-maps every 4MB-aligned directory slot needed to cover
// [region_addr, region_addr + region_size), using the extra_page_tables
// pool. Slots already mapped - either by the low-128MB loop, or by an
// earlier call to this function - are left alone, which is what makes
// it safe to call more than once (including with overlapping ranges)
// without one call's mapping getting clobbered by another's.
//
// note: we only ever ADD new PRESENT entries here, never change an
// existing one, so there's no stale-translation risk that would need
// an invlpg/TLB flush - a CPU can't have cached a valid translation
// for an address that was never present before.
//
// returns 1 if the whole region ended up mapped, 0 if we ran out of
// spare tables (or directory space) partway through - callers should
// treat that as a hard failure, not something to retry.
static int map_extra_region(unsigned int region_addr, unsigned int region_size)
{
    if (region_size == 0) {
        return 1;
    }

    unsigned int last_addr = region_addr + region_size - 1;

    if (last_addr < region_addr) {
        return 0;
    }

    unsigned int start = region_addr & ~(TABLE_SPAN - 1);
    unsigned int end = last_addr & ~(TABLE_SPAN - 1);

    int ok = 1;

    for (unsigned int addr = start;; addr += TABLE_SPAN) {
        unsigned int dir_index = addr / TABLE_SPAN;

        if (dir_index < TABLES_NEEDED) {
            if (addr == end) break;
            continue;
        }

        if (dir_index >= ENTRIES_PER_TABLE) {
            ok = 0;
            if (addr == end) break;
            continue;
        }

        if (page_directory[dir_index] & PAGE_PRESENT) {
            if (addr == end) break;
            continue;
        }

        if (next_extra_table >= EXTRA_TABLES) {
            ok = 0;
            if (addr == end) break;
            continue;
        }

        unsigned int* table = extra_page_tables[next_extra_table++];

        for (unsigned int entry = 0; entry < ENTRIES_PER_TABLE; entry++) {
            unsigned int phys = addr + entry * PAGE_SIZE;
            table[entry] = phys | PAGE_PRESENT | PAGE_RW;
        }

        page_directory[dir_index] = ((unsigned int)table) | PAGE_PRESENT | PAGE_RW;

        if (addr == end) break;
    }

    return ok;
}

static void framebuffer_wc(unsigned int addr, unsigned int size)
{
    unsigned int a, b, c, d, oldflags, newflags, cr0, lo, hi;
    if (!size || addr < 0x80000000u || (addr & 4095u) ||
        size - 1 > 0xffffffffu - addr) return;

    asm volatile("pushfl; popl %0" : "=r"(oldflags));
    newflags = oldflags ^ (1u << 21);
    asm volatile("pushl %0; popfl; pushfl; popl %0" : "+r"(newflags) :: "cc");
    asm volatile("pushl %0; popfl" :: "r"(oldflags) : "cc");
    if (!((newflags ^ oldflags) & (1u << 21))) return;

    a = 1;
    asm volatile("cpuid" : "+a"(a), "=b"(b), "=c"(c), "=d"(d));
    if ((d & ((1u << 16) | (1u << 5))) != ((1u << 16) | (1u << 5))) return;

    asm volatile("rdmsr" : "=a"(lo), "=d"(hi) : "c"(0x277u));
    if (lo != 0x00070406u || (hi != 0x00070406u && hi != 0x01070406u)) return;

    if (hi != 0x01070406u) {
        asm volatile("mov %%cr0, %0" : "=r"(cr0));
        unsigned int disabled = (cr0 | (1u << 30)) & ~(1u << 29);
        asm volatile("mov %0, %%cr0; wbinvd" :: "r"(disabled) : "memory");
        asm volatile("wrmsr" :: "a"(lo), "d"(0x01070406u), "c"(0x277u) : "memory");
        asm volatile("wbinvd; mov %0, %%cr0" :: "r"(cr0) : "memory");
    }

    unsigned int aligned_size = (size + 4095u) & ~4095u;
    for (unsigned int off = 0; off < aligned_size; off += 4096u) {
        unsigned int va = addr + off;
        unsigned int pde = page_directory[va >> 22];
        if (!(pde & PAGE_PRESENT)) continue;
        unsigned int *pt = (unsigned int *)(pde & ~4095u);
        pt[(va >> 12) & 1023u] |= 0x98u;
    }
}


void paging_init(unsigned int extra_region_addr, unsigned int extra_region_size)
{
    for (unsigned int table = 0; table < TABLES_NEEDED; table++) {
        unsigned int flags = PAGE_PRESENT | PAGE_RW;

        for (unsigned int entry = 0; entry < ENTRIES_PER_TABLE; entry++) {
            unsigned int phys = (table * ENTRIES_PER_TABLE + entry) * PAGE_SIZE;
            page_tables[table][entry] = phys | flags;
        }

        page_directory[table] = ((unsigned int)&page_tables[table][0]) | flags;
    }

    for (unsigned int table = TABLES_NEEDED; table < ENTRIES_PER_TABLE; table++) {
        page_directory[table] = 0;
    }

    if (map_extra_region(extra_region_addr, extra_region_size)) {
        framebuffer_wc(extra_region_addr, extra_region_size);
    }

    enable_paging((unsigned int)&page_directory[0]);
}


int paging_map_region(unsigned int phys_addr, unsigned int size)
{
    if (size) {
        unsigned int end = phys_addr + size - 1;
        if (end < phys_addr) return 0;
        if (phys_addr < 0x80000000u && end >= TOUR_USER_BASE) return 0;
        if (phys_addr < 0xC0000000u && end >= 0xBFF00000u) return 0;
    }
    return map_extra_region(phys_addr, size);
}


unsigned int paging_create_user_directory(void)
{
    unsigned int *dir = (unsigned int *)pmm_alloc_page();
    if (!dir) return 0;

    // Never replace low physical heap, DMA or kernel stack mappings.
    // User pages live in a distinct VA region; kernel PDEs stay supervisor-only.
    for (unsigned int i = 0; i < ENTRIES_PER_TABLE; i++) dir[i] = page_directory[i];

    return (unsigned int)dir;
}

unsigned int paging_get_kernel_directory(void)
{
    return (unsigned int)&page_directory[0];
}

void *paging_map_user_page(unsigned int dir_phys, unsigned int vaddr)
{
    if (!dir_phys || dir_phys == paging_get_kernel_directory() ||
        vaddr < TOUR_USER_BASE || vaddr >= TOUR_USER_END) {
        return (void *)0;
    }

    unsigned int *dir = (unsigned int *)dir_phys;

    unsigned int dir_idx = vaddr >> 22;
    unsigned int tbl_idx = (vaddr >> 12) & 0x3FFu;
    unsigned int uflags = PAGE_PRESENT | PAGE_RW | USERSPACE;

    unsigned int *pt;

    if (!(dir[dir_idx] & PAGE_PRESENT)) {
        pt = (unsigned int *)pmm_alloc_page();
        if (!pt) return (void *)0;

        for (unsigned int i = 0; i < ENTRIES_PER_TABLE; i++) {
            pt[i] = 0;
        }

        dir[dir_idx] = ((unsigned int)pt) | uflags;
    } else {
        if (!(dir[dir_idx] & USERSPACE)) {
            return (void *)0;
        }

        pt = (unsigned int *)(dir[dir_idx] & ~0xFFFu);
    }

    if (pt[tbl_idx] & PAGE_PRESENT) {
        if (!(pt[tbl_idx] & USERSPACE)) {
            return (void *)0;
        }

        return (void *)(pt[tbl_idx] & ~0xFFFu);
    }

    void *frame = pmm_alloc_page();
    if (!frame) return (void *)0;

    unsigned char *p = (unsigned char *)frame;

    for (unsigned int i = 0; i < PAGE_SIZE; i++) {
        p[i] = 0;
    }

    pt[tbl_idx] = ((unsigned int)frame) | uflags;

    return frame;
}

void paging_free_user_directory(unsigned int dir_phys)
{
    if (!dir_phys || dir_phys == (unsigned int)&page_directory[0]) return;

    unsigned int *dir = (unsigned int *)dir_phys;

    for (unsigned int i = 0; i < ENTRIES_PER_TABLE; i++) {
        unsigned int pde = dir[i];

        if ((pde & PAGE_PRESENT) && (pde & USERSPACE)) {
            unsigned int *pt = (unsigned int *)(pde & ~0xFFFu);

            for (unsigned int j = 0; j < ENTRIES_PER_TABLE; j++) {
                if ((pt[j] & PAGE_PRESENT) && (pt[j] & USERSPACE)) {
                    unsigned int phys = pt[j] & ~0xFFFu;
                    pmm_free_page((void *)phys);
                }
            }

            pmm_free_page(pt);
        }
    }

    pmm_free_page(dir);
}

int paging_handle_page_fault(unsigned int fault_addr, unsigned int error_code)
{
    if ((error_code & 0x1u) != 0u) return 0; 
    if (fault_addr < TOUR_USER_BASE || fault_addr >= TOUR_USER_END) return 0;

    if ((error_code & 0x1u) != 0u) return 0;
    if (fault_addr < 0x00380000u) return 0;

    unsigned int cr3;
    asm volatile("mov %%cr3, %0" : "=r"(cr3));
    unsigned int kernel_cr3 = (unsigned int)&page_directory[0];
    if (cr3 == kernel_cr3) return 0;

    asm volatile("mov %0, %%cr3" :: "r"(kernel_cr3) : "memory");
    void *mapped = paging_map_user_page(cr3, fault_addr & ~0xFFFu);
    asm volatile("mov %0, %%cr3" :: "r"(cr3) : "memory");

    if (!mapped) return 0;
    asm volatile("invlpg (%0)" :: "r"(fault_addr) : "memory");
    return 1;
}

int paging_user_mapped(unsigned int dir_phys, unsigned int addr)
{
    if (!dir_phys || dir_phys == paging_get_kernel_directory() ||
        addr < TOUR_USER_BASE || addr >= TOUR_USER_END) return 0;
    unsigned int pde = ((unsigned int *)dir_phys)[addr >> 22];
    if ((pde & 5u) != 5u) return 0;
    unsigned int pte = ((unsigned int *)(pde & ~0xfffu))[(addr >> 12) & 1023u];
    return (pte & 5u) == 5u;
}
int paging_user_range(unsigned int addr, unsigned int size, int write)
{
    if (!size) return 1;
    if (addr < TOUR_USER_BASE || addr >= TOUR_USER_END || size > TOUR_USER_END - addr) return 0;
    unsigned int cr3;
    asm volatile("mov %%cr3, %0" : "=r"(cr3));
    if (cr3 == paging_get_kernel_directory()) return 0;
    unsigned int *dir = (unsigned int *)cr3;
    unsigned int end = (addr + size - 1u) & ~0xfffu;
    unsigned int required = write ? 7u : 5u;
    for (unsigned int page = addr & ~0xfffu;; page += 4096u) {
        unsigned int pde = dir[page >> 22];
        if ((pde & required) != required) return 0;
        unsigned int pte = ((unsigned int *)(pde & ~0xfffu))[(page >> 12) & 1023u];
        if ((pte & required) != required) return 0;
        if (page == end) return 1;
    }
}
int paging_user_string(unsigned int addr, unsigned int limit)
{
    for (unsigned int i = 0; i < limit; ++i) {
        if (!paging_user_range(addr+i,1,0)) return 0;
        if (!*(const char *)(addr+i)) return 1;
    }
    return 0;
}
