#include "syscall.h"
#include "../mm/heap.h"
#include "../kernel.h"
#include "../keyboard.h"
#include "../fb.h"
#include "../drivers/sleep/sleep.h"
#include "../system/task.h"

extern unsigned char kbd_raw_pop(void);
extern void sleep(unsigned int seconds);
extern void elf32_exit_to_kernel(void);
extern char SeeData[1024];
extern int strsee(unsigned int sector_num);
extern int strwrite(unsigned int sector_num, const char *data);
extern int nvmesee(unsigned int sector_num);
extern int nvmewrite(unsigned int sector_num, const char *data);
extern int sys_fs_read(const char *path, char *out_buf, unsigned int max_len);
extern int sys_fs_write(const char *path, const void *data, unsigned int len, int append);
extern int sys_fs_mkdir(const char *path);
extern int sys_fs_rm(const char *path);
extern int sys_fs_readdir(const char *path, unsigned int index, char *out_name, int *out_is_dir);
extern int sys_fs_stat(const char *path, unsigned int *out_size, int *out_is_dir);
extern unsigned int sys_rtc_unix_time(void);
extern void inputasm(char *buffer);
extern int sys_fs_read_at(const char *path, char *out_buf, size_t max_len, size_t offset);





static unsigned int current_drive = 0; // 0 = NVMe, 1 = SATA

static void sys_panic(void)
{
    print_text("\n*** KERNEL PANIC (syscall 0x10) ***\n");

    asm volatile("cli");
    while (1) {
        asm volatile("hlt");
    }
}

#define SYSCALL_TEST_ALLOC_SIZE 128

// deliberately does NOT kfree() what it allocates - the point is to
// let you watch meminfo's used-byte count actually move and stay
// moved, proving kmalloc really handed out real, persistent memory
// (not just returning a pointer that gets silently reclaimed).
static void sys_request_ram(void)
{
    void* ptr = kmalloc(SYSCALL_TEST_ALLOC_SIZE);

    if (ptr == (void*)0) {
        print_text("sys_request_ram: kmalloc failed - out of heap memory.\n");
        return;
    }

    print_text("sys_request_ram: allocated ");
    print_uint(SYSCALL_TEST_ALLOC_SIZE);
    print_text(" bytes at ");
    print_hex((unsigned int)ptr);
    print_text("\nheap now: ");
    print_uint(heap_get_free_bytes());
    print_text(" bytes free, ");
    print_uint(heap_get_used_bytes());
    print_text(" bytes used\n");
}

void syscall_dispatch(unsigned int num)
{
    switch (num) {
        case SYS_READ:
            print_text("sys_read: not implemented yet (no VFS-backed reads).\n");
            break;

        case SYS_WRITE:
            print_text("sys_write: not implemented yet (no VFS-backed writes).\n");
            break;

        case SYS_REQUEST_RAM:
            sys_request_ram();
            break;

        case SYS_UNKNOWN_03:
            print_text("syscall 0x03: reserved, not defined yet.\n");
            break;

        case SYS_KERNEL_PANIC:
            sys_panic();
            break;

        default:
            print_text("Unknown syscall number: ");
            print_uint(num);
            print_text("\n");
            break;
    }
}

unsigned int linux_syscall_dispatch(
    unsigned int num,
    unsigned int ebx,
    unsigned int ecx,
    unsigned int edx
) {	asm volatile("sti");
    switch (num) {
        case 1:
            print((const char *)ebx);
            break;

        case 2:
            inputasm((char *)ebx);
            break;

        case 3:
            run((const char *)ebx);
            break;
        case 4:
            sleep(ebx);
            break;
        case 5:
            task_exit((int)ebx);
            break;


        case 6: {
            int ok = (current_drive == 0) ? nvmesee(ebx) : strsee(ebx);
            if (!ok) return 0;
            char *dst = (char *)ecx;
            if (dst) {
                unsigned int i = 0;
                while (i < 1023 && SeeData[i] != '\0') {
                    dst[i] = SeeData[i];
                    i++;
                }
                dst[i] = '\0';
            }
            return 1;
        }

        case 7:
            if (current_drive == 0) {
                return (unsigned int)nvmewrite(ebx, (const char *)ecx);
            } else {
                return (unsigned int)strwrite(ebx, (const char *)ecx);
            }

        case 8:
            current_drive = (ebx == 1) ? 1 : 0;
            return current_drive;
                case 9:
            return (unsigned int)sys_fs_read((const char *)ebx, (char *)ecx, edx);

        case 10:
            return (unsigned int)sys_fs_write((const char *)ebx, (const void *)ecx, edx, 0);

        case 11:
            return (unsigned int)sys_fs_mkdir((const char *)ebx);

        case 12:
            return (unsigned int)sys_fs_rm((const char *)ebx);
            
        case 13: {
            typedef struct { char name[256]; int is_dir; } k_dirent_t;
            k_dirent_t *ent = (k_dirent_t *)edx;
            if (!ent) return (unsigned int)-1;
            return (unsigned int)sys_fs_readdir((const char *)ebx, ecx, ent->name, &ent->is_dir);
        }

        case 14: {
            typedef struct { unsigned int size; int is_dir; } k_stat_t;
            k_stat_t *st = (k_stat_t *)ecx;
            if (!st) return (unsigned int)-1;
            return (unsigned int)sys_fs_stat((const char *)ebx, &st->size, &st->is_dir);
        }

        case 15:
            return sys_rtc_unix_time();

        case 16:
            msleep(ebx);
            return 0;
        case 17:
            timer_init(ebx);
            return 0;

        case 18:
            return (unsigned int)get_ticks();

        case 19: {
            const uint32_t *buf = (const uint32_t *)ebx;
            unsigned int w = ecx;
            unsigned int h = edx;
            if (!fb_addr || !buf || fb_bpp != 32 || w == 0 || h == 0) return 0;

            if (!fb_back_ptr || !fb_front_ptr) {
                fb_attach_backbuffer();
            }

            unsigned int dst_w = fb_width;
            unsigned int dst_h = (h * fb_width) / w;
            if (dst_h > fb_height) {
                dst_h = fb_height;
                dst_w = (w * fb_height) / h;
            }

            unsigned int ox = (fb_width - dst_w) / 2;
            unsigned int oy = (fb_height - dst_h) / 2;

            uint32_t step_x = (w << 16) / dst_w;
            uint32_t step_y = (h << 16) / dst_h;
            uint32_t cur_y = 0;

            if (fb_back_ptr && fb_front_ptr && fb_height * fb_pitch <= fb_back_size) {
                for (unsigned int y = 0; y < dst_h; y++) {
                    unsigned int row_off = (oy + y) * fb_pitch;
                    uint32_t *dst = (uint32_t *)(fb_addr + row_off) + ox;
                    uint32_t *back = (uint32_t *)(fb_back_ptr + row_off) + ox;
                    uint32_t *front = (uint32_t *)(fb_front_ptr + row_off) + ox;
                    const uint32_t *src = buf + (cur_y >> 16) * w;
                    uint32_t cur_x = 0;

                    for (unsigned int x = 0; x < dst_w; x++) {
                        uint32_t px = src[cur_x >> 16];
                        back[x] = px;
                        if (px != front[x]) {
                            front[x] = px;
                            dst[x] = px;
                        }
                        cur_x += step_x;
                    }
                    cur_y += step_y;
                }
            } else {
                for (unsigned int y = 0; y < dst_h; y++) {
                    uint32_t *dst = (uint32_t *)(fb_addr + (oy + y) * fb_pitch) + ox;
                    const uint32_t *src = buf + (cur_y >> 16) * w;
                    uint32_t cur_x = 0;
                    for (unsigned int x = 0; x < dst_w; x++) {
                        dst[x] = src[cur_x >> 16];
                        cur_x += step_x;
                    }
                    cur_y += step_y;
                }
            }
            return 0;
        }




        case 20:
            return (unsigned int)kbd_raw_pop();

        case 21: {
            typedef struct {
                const char *path;
                void *buf;
                unsigned int len;
                unsigned int offset;
            } k_pread_t;
            k_pread_t *req = (k_pread_t *)ebx;
            if (!req) return (unsigned int)-1;
            return (unsigned int)sys_fs_read_at(req->path, (char *)req->buf, req->len, req->offset);
        }




        default:
            print_text("Unknown syscall: ");
            print_uint(num);
            print_text("\n");
            break;
    }

    return 0;
}
