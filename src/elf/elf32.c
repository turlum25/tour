#include "elf32.h"
#include "../system/task.h"
#include "../mm/paging.h"
#include "../kernel.h"

#define EI_NIDENT 16

typedef struct {
    unsigned char  e_ident[EI_NIDENT];
    unsigned short e_type;
    unsigned short e_machine;
    unsigned int   e_version;
    unsigned int   e_entry;
    unsigned int   e_phoff;
    unsigned int   e_shoff;
    unsigned int   e_flags;
    unsigned short e_ehsize;
    unsigned short e_phentsize;
    unsigned short e_phnum;
    unsigned short e_shentsize;
    unsigned short e_shnum;
    unsigned short e_shstrndx;
} __attribute__((packed)) elf32_ehdr_t;

typedef struct {
    unsigned int p_type;
    unsigned int p_offset;
    unsigned int p_vaddr;
    unsigned int p_paddr;
    unsigned int p_filesz;
    unsigned int p_memsz;
    unsigned int p_flags;
    unsigned int p_align;
} __attribute__((packed)) elf32_phdr_t;

#define ELFCLASS32  1
#define ELFDATA2LSB 1
#define ET_EXEC     2
#define ET_DYN      3
#define EM_386      3
#define PT_LOAD     1

static const elf32_ehdr_t* elf32_validate(const unsigned char* image, unsigned int image_size)
{
    if (image == (const unsigned char*)0) return 0;
    if (image_size < sizeof(elf32_ehdr_t)) {
        print_text("ELF err: too small\n");
        return 0;
    }

    const elf32_ehdr_t* eh = (const elf32_ehdr_t*)image;

    if (eh->e_ident[0] != 0x7F || eh->e_ident[1] != 'E' ||
        eh->e_ident[2] != 'L'  || eh->e_ident[3] != 'F') {
        print_text("ELF err: bad magic\n");
        return 0;
    }
    if (eh->e_ident[4] != ELFCLASS32) {
        print_text("ELF err: not 32-bit\n");
        return 0;
    }
    if (eh->e_ident[5] != ELFDATA2LSB) {
        print_text("ELF err: not little-endian\n");
        return 0;
    }
    if (eh->e_type != ET_EXEC && eh->e_type != ET_DYN) {
        print_text("ELF err: e_type="); print_uint(eh->e_type); print_text("\n");
        return 0;
    }
    if (eh->e_machine != EM_386) {
        print_text("ELF err: e_machine="); print_uint(eh->e_machine); print_text("\n");
        return 0;
    }
    if (eh->e_phentsize != sizeof(elf32_phdr_t) || eh->e_phnum == 0) {
        print_text("ELF err: phnum=0\n");
        return 0;
    }

    unsigned int phtable_size = (unsigned int)eh->e_phentsize * eh->e_phnum;
    if (eh->e_phoff > image_size || phtable_size > image_size - eh->e_phoff) {
        print_text("ELF err: phtable bounds\n");
        return 0;
    }

    return eh;
}

#define ELF_DEBUG 0

int elf32_load_dir(unsigned int target_cr3, const unsigned char* image, unsigned int image_size, unsigned int* out_entry)
{
    if (out_entry == (unsigned int*)0) return 0;
    const elf32_ehdr_t* eh = elf32_validate(image, image_size);
    if (!eh) return 0;

    if (eh->e_type != ET_EXEC || eh->e_entry < TOUR_USER_BASE || eh->e_entry >= 0xBFFEC000u) {
        print_text("ELF: rebuild executable for TOUR address 0x10000000\n");
        return 0;
    }
    int executable_entry = 0;
    for (unsigned short i = 0; i < eh->e_phnum; i++) {
        const elf32_phdr_t* ph = (const elf32_phdr_t*)(image + eh->e_phoff + (unsigned int)i * eh->e_phentsize);

        if (ph->p_type != PT_LOAD) {
            continue;
        }
        if (ph->p_memsz == 0) {
            continue;
        }
        if (ph->p_offset > image_size || ph->p_filesz > image_size - ph->p_offset) {
            if (ELF_DEBUG == 1) {
                print_text("ELF err: seg bounds off="); print_uint(ph->p_offset);
                print_text(" filesz="); print_uint(ph->p_filesz);
                print_text(" img="); print_uint(image_size); print_text("\n");
            }
            return 0;
        }
        if (ph->p_memsz < ph->p_filesz) {
            if (ELF_DEBUG == 1) {
                print_text("ELF err: memsz < filesz\n");
            }
            return 0;
        }

        if (ph->p_vaddr < TOUR_USER_BASE || ph->p_vaddr >= 0xBFFEC000u ||
            ph->p_memsz > 0xBFFEC000u - ph->p_vaddr) return 0;
        if ((ph->p_flags & 1u) && eh->e_entry >= ph->p_vaddr &&
            eh->e_entry - ph->p_vaddr < ph->p_filesz) executable_entry = 1;
        unsigned int start_page = ph->p_vaddr & ~0xFFFu;
        unsigned int end_page   = (ph->p_vaddr + ph->p_memsz + 0xFFFu) & ~0xFFFu;
        for (unsigned int page = start_page; page < end_page; page += 0x1000u) {
            if (!paging_map_user_page(target_cr3, page)) {
                if (ELF_DEBUG == 1) {
                    print_text("ELF err: map failed at "); print_hex(page); print_text("\n");
                }
                return 0;
            }
        }

        const unsigned char* src = image + ph->p_offset;
        unsigned int cached_vpage = 0xFFFFFFFFu;
        unsigned char* cached_phys = (unsigned char*)0;

        for (unsigned int b = 0; b < ph->p_filesz; b++) {
            unsigned int vaddr = ph->p_vaddr + b;
            unsigned int vpage = vaddr & ~0xFFFu;
            if (vpage != cached_vpage) {
                cached_vpage = vpage;
                cached_phys = (unsigned char*)paging_map_user_page(target_cr3, vpage);
            }
            if (!cached_phys) return 0;
            cached_phys[vaddr & 0xFFFu] = src[b];
        }
    }

    if (!executable_entry || !paging_user_mapped(target_cr3, eh->e_entry)) return 0;
    *out_entry = eh->e_entry;
    if (ELF_DEBUG == 1) {
        unsigned char *check = (unsigned char *)paging_map_user_page(target_cr3, eh->e_entry & ~0xFFFu);
        print_text("entry bytes: ");
        for (int k = 0; k < 8; k++) {
            print_hex(check[(eh->e_entry & 0xFFFu) + k]);
            print_text(" ");
        }
        print_text("\n");
    }
    
    return 1;
}

int elf32_load(const unsigned char* image, unsigned int image_size, unsigned int* out_entry)
{
    if (out_entry == (unsigned int*)0) return 0;
    const elf32_ehdr_t* eh = elf32_validate(image, image_size);
    if (!eh) return 0;

    for (unsigned short i = 0; i < eh->e_phnum; i++) {
        const elf32_phdr_t* ph = (const elf32_phdr_t*)(image + eh->e_phoff + (unsigned int)i * eh->e_phentsize);

        if (ph->p_type != PT_LOAD || ph->p_memsz == 0) {
            continue;
        }
        if (ph->p_offset > image_size || ph->p_filesz > image_size - ph->p_offset) {
            return 0;
        }
        if (ph->p_memsz < ph->p_filesz) {
            return 0;
        }

        unsigned char* dest = (unsigned char*)ph->p_vaddr;
        const unsigned char* src = image + ph->p_offset;

        for (unsigned int b = 0; b < ph->p_filesz; b++) {
            dest[b] = src[b];
        }
        for (unsigned int b = ph->p_filesz; b < ph->p_memsz; b++) {
            dest[b] = 0;
        }
    }

    *out_entry = eh->e_entry;
    return 1;
}

extern void asm_enter_ring3(unsigned int entry, unsigned int user_stack);

void elf32_run(unsigned int entry)
{
    asm_enter_ring3(entry, 0xBFFF0000);
}

int elf32_load_and_run(const unsigned char* image, unsigned int image_size)
{
    return task_spawn_elf(image, image_size, 3, 1) >= 0;
}

void ring0_elf32_run(unsigned int entry)
{
    void (*entry_fn)(void) = (void (*)(void))entry;
    entry_fn();
}

int ring0_elf32_load_and_run(const unsigned char* image, unsigned int image_size)
{
    return task_spawn_elf(image, image_size, 0, 0) >= 0;
}
