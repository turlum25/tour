#ifndef PAGING_H
#define PAGING_H

/* Low 128 MiB is reserved for supervisor identity mappings. */
#define TOUR_USER_BASE 0x00800000u
#define TOUR_USER_END  0xC0000000u

int paging_user_range(unsigned int addr, unsigned int size, int write);
int paging_user_string(unsigned int addr, unsigned int limit);
int paging_user_mapped(unsigned int dir_phys, unsigned int addr);

void paging_init(unsigned int extra_region_addr, unsigned int extra_region_size);
int paging_map_region(unsigned int phys_addr, unsigned int size);
unsigned int paging_get_kernel_directory(void);
unsigned int paging_create_user_directory(void);
void paging_free_user_directory(unsigned int dir_phys);
int paging_handle_page_fault(unsigned int fault_addr, unsigned int error_code);
void *paging_map_user_page(unsigned int dir_phys, unsigned int vaddr);


#endif
