/*
main.c
By Turlum25 , Added YNB beta

Sometimes code needs to be written via hand

Oct 16 2026: I WILL FUCKING KILL YOU DLS()
             Re: I removed it. Peace at last

Note from dev: 





















            Gay.
*/

// Dear GOD, why is main.c so simple yet 1,000 lines?
// Re: I need to sort this up. 2000 lines 


#include "kernel.h"
#include "keyboard.h"

#include "system/detect.h"
#include "system/memory.h"
#include "system/time.h"
#include "system/control.h"
#include "system/version.h"
#include "system/task.h"

#define DISK_IMPLEMENTATION
#define SATA_IMPLEMENTATION

#include "drivers/disk/tmpfs.h"
#include "drivers/disk/sata.h"
#include "drivers/disk/nvme.h" // 0.07!
#include "drivers/disk/ext4/ext4.h" // 0.06!

#include "fb.h" // 0.06!
#include "headers/colors.h" // 0x06..

#include "mm/heap.h"
#include "mm/paging.h"
#include "elf/elf32.h"

#include "idt/idt.h"
#include "interrupts/pic.h"
#include "drivers/ps2.h"
#include "drivers/pci.h"
#include "drivers/usb.h"
#include "net/network.h"
#include "mm/pmm.h"

#include "shrek.h" // shrek.png

int ext4_mounted = 0;
#include "drivers/sleep/sleep.h"

uint8_t CurrentHour = 0;
uint8_t CurrentMinute = 0;
uint8_t CurrentSec = 0;

// Vowed myself to not add this. Had to add this though.
// Re: Removed regular libc entirely
#include <stdint.h>
#include <stddef.h>

char CPUFull[100];


char current_directory[256] = "/";

int atoi(const char *str) {
    int result = 0;
    int sign = 1;

    while (*str == ' ')
        str++;

    if (*str == '-') {
        sign = -1;
        str++;
    } else if (*str == '+') {
        str++;
    }

    while (*str >= '0' && *str <= '9') {
        result = result * 10 + (*str - '0');
        str++;
    }

    return result * sign;
}

void itoa(uint64_t num, char *str) {
    int i = 0;

    if (num == 0) {
        str[i++] = '0';
        str[i] = '\0';
        return;
    }

    while (num > 0) {
        str[i++] = (num % 10) + '0';
        num /= 10;
    }

    str[i] = '\0';

    for (int j = 0; j < i / 2; j++) {
        char temp = str[j];
        str[j] = str[i - j - 1];
        str[i - j - 1] = temp;
    }
}


// Dear forkers:
// Functions on top. Main cool stuff bottom. Don't leave early. Thanks

/*
#define VGA_COLOR_WHITE 0x0Fu
#define VGA_COLOR_RED   0x0Cu
#define VGA_COLOR_GREEN 0x0Au
#define VGA_COLOR_YELLOW 0x0Eu
*/

static uint8_t str_sector_buffer[SATA_SECTOR_SIZE];

// If debug = 1, then debug. Else, no debug. Fried eggs
static int debug = 0;
extern void bios_probe(void);
volatile uint16_t bios_probe_flags;
volatile uint16_t bios_probe_bx;


int VGA_COLOR_WHITE = 0x0F;


char User[1024] = "root"; // Username. Default NULL

char Host[1024] = "tour"; // PC hostname. Default NULL



int shell = 0;




// I SWEAR TO GOD I WILL SCREAM TOUR CAN PRINT ANY VARIABLE BUT THIS FOR SOME FUCKING REASON
// static const char VERSION[8] = "0.03"; // TOUR VERSION. Don't change variable naem. We don't gotta be dumbasses, yk
// I commented it. God i want some peace, and blame fucking God for making me rewrite.. printcol. MY BABY!! WAAAH
// New version below.

/* Nov 22 2026: Moved this to system/version.h.
int VERSION(int COLOR) { // This will never \n
    // Notes: This int just prints the version. Mod however you like, forkers 
    //        COLOR defines the color you wanna put. 
    printcol("0.06b2", COLOR);
}
*/


// Signifies whether disk is mounted or not.
// 0 = not mounted
// You can find it being used first in initproc().
static uint8_t mounted = 0;

uint32_t CurrentTime = 0;


char SeeData[1024]; // This is where strsee() returns its data to.


char buffclearer[1024];


#define str(str1, str2, output) (output = strings_match(str1, str2))

uint32_t parse_hex(const char *str) {
    uint32_t val = 0;
    if (str[0] == '0' && (str[1] == 'x' || str[1] == 'X')) {
        str += 2;
    }
    while (*str != '\0') {
        char c = *str++;
        val <<= 4;
        if (c >= '0' && c <= '9')      val += (c - '0');
        else if (c >= 'a' && c <= 'f') val += (c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') val += (c - 'A' + 10);
        else { val >>= 4; break; }
    }
    return val;
}



int strsee(uint32_t sector_num) {
    if (mounted == 0 && nvme_mounted == 0) { 
        printcol("Disk is not mounted.\n", VGA_COLOR_RED); 
        return 0; 
    }

    for (uint32_t i = 0; i < 1024; i++) {
        SeeData[i] = '\0';
    }

    uint8_t raw_buffer[SATA_SECTOR_SIZE];
    for (uint32_t i = 0; i < SATA_SECTOR_SIZE; i++) {
        raw_buffer[i] = '\0';
    }

    if (!sata_read_sector(&primary_sata_master, sector_num, raw_buffer)) {
        return 0;
    }

    uint8_t is_empty = 1;
    for (uint32_t i = 0; i < SATA_SECTOR_SIZE; i++) {
        if (raw_buffer[i] != '\0') {
            is_empty = 0;
            break;
        }
    }

    if (is_empty) {
        SeeData[0] = '\0'; 
        return 1;
    }

    uint32_t out_idx = 0;
    for (uint32_t i = 0; i < SATA_SECTOR_SIZE; i++) {
        char c = (char)raw_buffer[i];
        if (c >= 32 && c <= 126) {
            SeeData[out_idx++] = c;
        }
    }
    
    SeeData[out_idx] = '\0';
    return 1;
}





int strwrite(uint32_t sector_num, const char *data) {
    if (mounted == 0 && nvme_mounted == 0) { 
        printcol("Disk is not mounted.\n", VGA_COLOR_RED); 
        return 0; 
    }
    if (!data || *data == '\0') {
        return 0;
    }

    uint8_t sector_buff[SATA_SECTOR_SIZE];
    for (uint32_t i = 0; i < SATA_SECTOR_SIZE; i++) {
        sector_buff[i] = '\0';
    }

    uint32_t i = 0;
    while (data[i] != '\0' && i < (SATA_SECTOR_SIZE - 1)) {
        sector_buff[i] = (uint8_t)data[i];
        i++;
    }

    if (!sata_write_sector(&primary_sata_master, sector_num, sector_buff)) {
        return 0;
    }

    return strsee(sector_num);
}


int nvmesee(uint32_t sector_num) {
    if (nvme_is_ready() == 0) {
        printcol("NVMe is not mounted.\n", VGA_COLOR_RED);
        return 0;
    }

    for (uint32_t i = 0; i < 1024; i++) {
        SeeData[i] = '\0';
    }

    uint32_t block_size = nvme_get_block_size();
    if (block_size != SATA_SECTOR_SIZE) {
        return 0;
    }

    uint8_t raw_buffer[SATA_SECTOR_SIZE] = {0};

    if (nvme_read(sector_num, 1, raw_buffer) != 0) {
        return 0;
    }

    uint8_t is_empty = 1;

    for (uint32_t i = 0; i < SATA_SECTOR_SIZE; i++) {
        if (raw_buffer[i] != '\0') {
            is_empty = 0;
            break;
        }
    }

    if (is_empty) {
        SeeData[0] = '\0';
        return 1;
    }

    uint32_t out_idx = 0;

    for (uint32_t i = 0; i < SATA_SECTOR_SIZE && out_idx < 1023; i++) {
        char c = (char)raw_buffer[i];

        if (c >= 32 && c <= 126) {
            SeeData[out_idx++] = c;
        }
    }

    SeeData[out_idx] = '\0';
    return 1;
}


int nvmewrite(uint32_t sector_num, const char *data) {
    if (nvme_is_ready() == 0) {
        printcol("NVMe is not mounted.\n", VGA_COLOR_RED);
        return 0;
    }

    if (!data || *data == '\0') {
        return 0;
    }

    uint32_t block_size = nvme_get_block_size();
    if (block_size != SATA_SECTOR_SIZE) {
        return 0;
    }

    uint8_t sector_buff[SATA_SECTOR_SIZE] = {0};

    uint32_t i = 0;

    while (data[i] != '\0' && i < (SATA_SECTOR_SIZE - 1)) {
        sector_buff[i] = (uint8_t)data[i];
        i++;
    }

    if (nvme_write(sector_num, 1, sector_buff) != 0) {
        return 0;
    }

    return nvmesee(sector_num);
}


void charis(char *dest, const char *src) {
    while ((*dest++ = *src++));
}

static void resolve_fs_path(const char *path, char *out) {
    if (!path || path[0] == '\0') {
        strcpy(out, current_directory);
        return;
    }

    char temp[512];
    if (path[0] == '/') {
        strcpy(temp, path);
    } else {
        strcpy(temp, current_directory);
        size_t len = strlen(temp);
        if (len > 1 && temp[len - 1] != '/') {
            temp[len++] = '/';
            temp[len] = '\0';
        }
        strcpy(temp + len, path);
    }

    char *parts[32];
    int depth = 0;
    char *p = temp;
    while (*p) {
        while (*p == '/') *p++ = '\0';
        if (*p == '\0') break;
        char *seg = p;
        while (*p && *p != '/') p++;
        if (*p == '/') *p++ = '\0';

        if (strcmp(seg, ".") == 0) {
            continue;
        } else if (strcmp(seg, "..") == 0) {
            if (depth > 0) depth--;
        } else if (depth < 32) {
            parts[depth++] = seg;
        }
    }

    if (depth == 0) {
        strcpy(out, "/");
        return;
    }

    size_t pos = 0;
    for (int i = 0; i < depth && pos < 250; i++) {
        out[pos++] = '/';
        size_t slen = strlen(parts[i]);
        if (pos + slen >= 255) slen = 255 - pos;
        memcpy(out + pos, parts[i], slen);
        pos += slen;
    }
    out[pos] = '\0';
}

int sys_fs_read(const char *path, char *out_buf, size_t max_len) {
    char resolved[256];
    resolve_fs_path(path, resolved);
    size_t out_read = 0;
    if (!fs_read(resolved, out_buf, max_len, &out_read)) return -1;
    return (int)out_read;
}

int sys_fs_read_at(const char *path, char *out_buf, size_t max_len, size_t offset) {
    char resolved[256];
    resolve_fs_path(path, resolved);
    size_t out_read = 0;
    if (!fs_read_at(resolved, out_buf, max_len, offset, &out_read)) return -1;
    return (int)out_read;
}


int sys_fs_write(const char *path, const void *data, size_t len, int append) {
    return fs_write(path, data, len, append) ? (int)len : -1;
}

int sys_fs_mkdir(const char *path) {
    return fs_mkdir(path) ? 0 : -1;
}

int sys_fs_rm(const char *path) {
    return fs_rm(path) ? 0 : -1;
}

int sys_fs_readdir(const char *path, unsigned int index, char *out_name, int *out_is_dir) {
    if (!fs_path_valid(path) || !out_name) return -1;

    ext4_dir d;
    if (ext4_dir_open(&d, path) != EOK) return -1;

    const ext4_direntry *de = NULL;
    unsigned int cur = 0;
    while ((de = ext4_dir_entry_next(&d)) != NULL) {
        if (de->name_length == 1 && de->name[0] == '.') continue;
        if (de->name_length == 2 && de->name[0] == '.' && de->name[1] == '.') continue;
        if (cur == index) {
            unsigned int len = de->name_length < 255 ? de->name_length : 255;
            for (unsigned int i = 0; i < len; i++) out_name[i] = (char)de->name[i];
            out_name[len] = '\0';
            if (out_is_dir) *out_is_dir = (de->inode_type == EXT4_DE_DIR) ? 1 : 0;
            ext4_dir_close(&d);
            return 1;
        }
        cur++;
    }

    ext4_dir_close(&d);
    return 0;
}

int sys_fs_stat(const char *path, unsigned int *out_size, int *out_is_dir) {
    char resolved[256];
    resolve_fs_path(path, resolved);
    if (!fs_path_valid(resolved)) return -1;

    ext4_dir d;
    if (ext4_dir_open(&d, resolved) == EOK) {
        ext4_dir_close(&d);
        if (out_size) *out_size = 0;
        if (out_is_dir) *out_is_dir = 1;
        return 0;
    }

    ext4_file f;
    if (ext4_fopen(&f, resolved, "rb") == EOK) {
        if (out_size) *out_size = (unsigned int)ext4_fsize(&f);
        if (out_is_dir) *out_is_dir = 0;
        ext4_fclose(&f);
        return 0;
    }

    return -1;
}

unsigned int sys_rtc_unix_time(void) {
    checkCMOSTime();
    return CurrentTime;
}

#define TCC_MAX_FDS 16

typedef struct {
    int used;
    ext4_file file;
} tcc_fd_t;

static tcc_fd_t tcc_fds[TCC_MAX_FDS];

int sys_fs_open_raw(const char *path, int write_mode) {
    if (!fs_path_valid(path)) return -1;
    for (int i = 0; i < TCC_MAX_FDS; i++) {
        if (!tcc_fds[i].used) {
            if (ext4_fopen(&tcc_fds[i].file, path, write_mode ? "wb+" : "rb") != EOK) return -1;
            tcc_fds[i].used = 1;
            return i + 3;
        }
    }
    return -1;
}

int sys_fs_read_raw(int fd, void *buf, unsigned int count) {
    int idx = fd - 3;
    if (idx < 0 || idx >= TCC_MAX_FDS || !tcc_fds[idx].used || !buf) return -1;
    size_t br = 0;
    if (ext4_fread(&tcc_fds[idx].file, buf, count, &br) != EOK) return -1;
    return (int)br;
}

int sys_fs_write_raw(int fd, const void *buf, unsigned int count) {
    int idx = fd - 3;
    if (idx < 0 || idx >= TCC_MAX_FDS || !tcc_fds[idx].used || !buf) return -1;
    size_t bw = 0;
    if (ext4_fwrite(&tcc_fds[idx].file, buf, count, &bw) != EOK) return -1;
    fs_sync();
    return (int)bw;
}

int sys_fs_lseek_raw(int fd, int offset, int whence) {
    int idx = fd - 3;
    if (idx < 0 || idx >= TCC_MAX_FDS || !tcc_fds[idx].used) return -1;
    uint32_t origin = SEEK_SET;
    if (whence == 1) origin = SEEK_CUR;
    else if (whence == 2) origin = SEEK_END;
    if (ext4_fseek(&tcc_fds[idx].file, (int64_t)offset, origin) != EOK) return -1;
    return (int)ext4_ftell(&tcc_fds[idx].file);
}

int sys_fs_close_raw(int fd) {
    int idx = fd - 3;
    if (idx < 0 || idx >= TCC_MAX_FDS || !tcc_fds[idx].used) return -1;
    ext4_fclose(&tcc_fds[idx].file);
    tcc_fds[idx].used = 0;
    return 0;
}

int sys_fs_unlink_raw(const char *path) {
    if (!fs_path_valid(path)) return -1;
    int rc = ext4_fremove(path);
    fs_sync();
    return rc == EOK ? 0 : -1;
}


#include "tcc/tour_libtcc.h"

// Commands.
void ver() {
    printcol("TOUR (TOUR Offends UNIX Rules)\nBy Turlum25, DYTRootRed\n=====================================\n", VGA_COLOR_GREEN);
    printcolvar((uint32_t)"Version : ", 0, VGA_COLOR_RED);
    VERSION(VGA_COLOR_YELLOW);
    printcol("\n", VGA_COLOR_YELLOW);
}
void clear() {
    extern uint32_t cursor_pos;
    clear_screen(0x00);
    cursor_pos = 0;
}

static int shell_next_token(const char **cursor, char *out, size_t max_len);


void help() {
    printcol("help    - show this message\n", VGA_COLOR_WHITE);
    printcol("ver     - show version\n", VGA_COLOR_WHITE); // Practically useless after i made fetch.
    printcol("clear   - clear screen\n", VGA_COLOR_WHITE);
    printcol("echo    - repeat text \n", VGA_COLOR_WHITE);
    printcol("peek    - read a byte from RAM address\n", VGA_COLOR_WHITE);
    printcol("poke    - modify a byte at RAM address\n", VGA_COLOR_WHITE);
    printcol("fetch   - get system and RAM info; fetch URL - download file\nusbscan - rescan USB HID; usbinfo - show USB and mouse state\n", VGA_COLOR_WHITE);
    printcol("time    - get current time in seconds since boot\n", VGA_COLOR_WHITE);
    printcol("sleep   - wait specific time\n", VGA_COLOR_WHITE);
    printcol("strpeek - read specific sector in SSD\n", VGA_COLOR_WHITE);
    printcol("strpoke - write specific sector in SSD\n", VGA_COLOR_WHITE);
    printcol("read    - print a file from filesystem\n", VGA_COLOR_WHITE);
    printcol("list    - list folders/files, list [-a] [-l] [path]\n", VGA_COLOR_WHITE);
    printcol("chdir   - change directory, cd [path]\n", VGA_COLOR_WHITE);
    printcol("panic   - debug - panic host with return 123\n", VGA_COLOR_WHITE);
    printcol("regdump - dump registers of host\n", VGA_COLOR_WHITE);
    printcol("bcol    - change background of console\n", WHITE);
    printcol("tcol    - black instead of white text\n", WHITE);
    printcol("knad    - information about kernel\n", WHITE);
    printcol("pxl     - mess around with framebuffer\n", WHITE);
    print("shrek   - shrek\n");
    print("view    - set .raw image as background, view file.raw [x] [y] [center] e.g view bob.raw 640 480\n");
    print("run     - run elf32 .elf files in ring-0\n");
    print("date    - Show date in UNIX epoch time\n");
    print("pci     - Show connected PCI devices");
    print("rm      - Remove directories or files\n");
    print("mkdir   - Make directories\n");
    print("edit    - Create and modify files\n");
    print("\n\nnetinfo / ifconfig          - show network status\n"
             "nettest                     - UDP loopback\n"
             "dhcp                        - restart DHCP\n"
             "ping HOST                   - ICMP echo\n"
             "nslookup HOST               - DNS\n"
             "nslookup6 HOST              - IPv6 DNS\n"
             "httpget http(s)://HOST/PATH - HTTP or HTTPS\n"
             "httppost URL TEXT           - HTTP or HTTPS POST\n\n");

    printcol("\nreboot  - reboot computer [WARNING: triple faulter]\n", VGA_COLOR_WHITE);
}
void echo(const char *buffer) {
    if (strings_match(buffer, "echo")) {
        print("\n");
        return;
    }
    if (StringPrefixMatch(buffer, "echo ")) {
        printcol(buffer + 5, VGA_COLOR_WHITE);
    } else {
        printcol("Incorrect echo formatting\nUsage: echo <text>\n", VGA_COLOR_RED);
    }
}

void peek(const char *buffer) {
    uint32_t address = parse_hex(buffer + 5);
    volatile uint8_t *ptr = (volatile uint8_t *)address;
    uint8_t value = *ptr;

    printcol("Reading memory\n", VGA_COLOR_WHITE);
    if (value >= 32 && value <= 126) {
        char out_str[2] = {(char)value, '\0'};
        printcol(out_str, VGA_COLOR_YELLOW);
    } else {
        printcol("Error (Cannot read bytes)\n", VGA_COLOR_RED);
    }
}

void poke(const char *buffer) {
    int i = 5;
    while (buffer[i] != ' ' && buffer[i] != '\0') {
        i++;
    }
    if (buffer[i] == '\0') {
        printcol("Error (Invalid target value. Did you enter right value?)\n", VGA_COLOR_RED);
        return;
    }
    
    char addr_buf[32];
    int addr_len = i - 5;
    if (addr_len > 31) addr_len = 31;
    for (int j = 0; j < addr_len; j++) {
        addr_buf[j] = buffer[5 + j];
    }
    addr_buf[addr_len] = '\0';
    
    uint32_t address = parse_hex(addr_buf);
    uint8_t value = (uint8_t)parse_hex(buffer + i + 1);
    

    if (address >= 0x08000 && address < 0x20000) {
        printcol("Critical error (User tried modifying kernel space)\n", VGA_COLOR_RED);
        return;
    }
    
    volatile uint8_t *ptr = (volatile uint8_t *)address;
    *ptr = value;
    
    printcol("Done", VGA_COLOR_GREEN);
}

void run(const char *file) {
    ext4_file elf_file;
    uint64_t file_size;
    size_t bytes_read;
    unsigned char *image;
    char resolved_path[256];

    if (file == (const char *)0 || file[0] == '\0') {
        print_text("Usage: run <path>\n");
        return;
    }

    if (file[0] == '/') {
        strcpy(resolved_path, file);
    } else {
        strcpy(resolved_path, current_directory);
        size_t len = strlen(resolved_path);
        if (len > 1 && resolved_path[len - 1] != '/') {
            resolved_path[len++] = '/';
            resolved_path[len] = '\0';
        }
        strcpy(resolved_path + len, file);
    }

    if (ext4_fopen(&elf_file, resolved_path, "rb") != EOK) {
        print_text("Could not open ELF file\n");
        return;
    }

    file_size = ext4_fsize(&elf_file);

    if (file_size == 0 || file_size > 0xFFFFFFFFu) {
        print_text("Invalid ELF file size\n");
        ext4_fclose(&elf_file);
        return;
    }

    image = (unsigned char *)kmalloc((unsigned int)file_size);
    if (debug == 1) {print_text("ELF image buffer: ");
        print_hex((unsigned int)image);
        print_text("\n");}

    if (!image) {
        print_text("Out of memory\n");
        ext4_fclose(&elf_file);
        return;
    }

    if (ext4_fread(&elf_file, image, (size_t)file_size, &bytes_read) != EOK ||
        bytes_read != (size_t)file_size) {
        print_text("Failed to read ELF\n");
        kfree(image);
        ext4_fclose(&elf_file);
        return;
    }

    ext4_fclose(&elf_file);


    

    if (!elf32_load_and_run(image, (unsigned int)file_size)) {
        sleep(5);
        print_text("ELF load failed\n");
        kfree(image);
        return;
    }
    kfree(image);
}


void ring0run(const char *file){
    ext4_file elf_file;
    uint64_t file_size;
    size_t bytes_read;
    unsigned char *image;

    if (file == (const char *)0) {
        print_text("Usage: run <ext4 path>\n");
        return;
    }

    if (ext4_fopen(&elf_file, file, "rb") != EOK) {
        print_text("Could not open ELF file\n");
        return;
    }

    file_size = ext4_fsize(&elf_file);

    if (file_size == 0 || file_size > 0xFFFFFFFFu) {
        print_text("Invalid ELF file size\n");
        ext4_fclose(&elf_file);
        return;
    }

    image = (unsigned char *)kmalloc((unsigned int)file_size);
    print_text("ELF image buffer: ");
    print_hex((unsigned int)image);
    print_text("\n");

    if (!image) {
        print_text("Out of memory\n");
        ext4_fclose(&elf_file);
        return;
    }

    if (ext4_fread(&elf_file, image, (size_t)file_size, &bytes_read) != EOK ||
        bytes_read != (size_t)file_size) {
        print_text("Failed to read ELF\n");
        kfree(image);
        ext4_fclose(&elf_file);
        return;
    }

    ext4_fclose(&elf_file);

    print_text("Loading ELF32\n\n"); 
    
    sleep(1); // Prepare.
    

    if (!elf32_load_and_run(image, (unsigned int)file_size)) {
        sleep(5);
        print_text("ELF load failed\n");
        kfree(image);
        return;
    }

    print_text("\nProgram returned\n");
    kfree(image);
}


void pci() {
    unsigned int count = pci_scan();

    printcol("\n[pci] Devices found: ", VGA_COLOR_GREEN);
    printcolvar(count, 1, VGA_COLOR_WHITE);
    print("\n");
    sleep(1);
    for (unsigned int i = 0; i < count; i++) {
        pci_device_t *dev = pci_get_device(i);

        if (!dev) continue;

        printcol("\nBus: ", VGA_COLOR_YELLOW);
        printcolvar(dev->bus, 1, VGA_COLOR_WHITE);

        printcol(" Device: ", VGA_COLOR_YELLOW);
        printcolvar(dev->device, 1, VGA_COLOR_WHITE);

        printcol(" Function: ", VGA_COLOR_YELLOW);
        printcolvar(dev->function, 1, VGA_COLOR_WHITE);

        printcol("\nVendor ID: ", VGA_COLOR_GREEN);
        printcolvar(dev->vendor_id, 1, VGA_COLOR_WHITE);

        printcol(" Device ID: ", VGA_COLOR_GREEN);
        printcolvar(dev->device_id, 1, VGA_COLOR_WHITE);

        printcol(" | Class: ", VGA_COLOR_GREEN);
        printcolvar(dev->class_code, 1, VGA_COLOR_WHITE);

        printcol(" Subclass: ", VGA_COLOR_GREEN);
        printcolvar(dev->subclass, 1, VGA_COLOR_WHITE);

        printcol(" Prog IF: ", VGA_COLOR_GREEN);
        printcolvar(dev->prog_if, 1, VGA_COLOR_WHITE);

    }
}


// Dear me: ...
//          Presenting.. Just fetch.
void fetch() {
    DetectCPU();
    checkprintram();
    
    print("\n");
    printcolvar((uint32_t)User, 0, VGA_COLOR_GREEN);
    printcol("@", VGA_COLOR_GREEN); // First modification of fetch since 0.04
    printcolvar((uint32_t)Host, 0, VGA_COLOR_GREEN);
    printcol("\n==============\n", VGA_COLOR_WHITE);
    printcolvar((uint32_t)"TOUR Version : ", 0, VGA_COLOR_GREEN);
    VERSION(VGA_COLOR_YELLOW);
    print("\n");
    printcolvar((uint32_t)"CPU          : ", 0, VGA_COLOR_WHITE);
    printcolvar((uint32_t)CPUFull, 0, VGA_COLOR_YELLOW);
    print("\nCPU Codename : ");
    printcol(CPUType, VGA_GREEN);
    
    uint32_t print_taken = (uint32_t)TakenRAM;
    uint32_t print_total = (uint32_t)TotalRAM; /*TotalRAM always will print 640KB. That's what the fucking BIOS sees apparently.
                                                 Really damn irritating. Hope some smartass fixes it.
                                                 Re: Fixed. Meh.*/                                    

    printcolvar((uintptr_t)"\nRAM Taken    : ", 0, VGA_COLOR_WHITE);
    printcolvar(print_taken, 1, VGA_COLOR_YELLOW);
    printcolvar((uintptr_t)"KB / ", 0, VGA_COLOR_YELLOW);
    printcolvar(print_total, 1, VGA_COLOR_YELLOW); 
    printcolvar((uintptr_t)"KB\n", 0, VGA_COLOR_YELLOW);

	// Dec 3 2026
	// Yummy! First actual addition to fetch after a looong time 
    print("Resolution   : ");
    printcolvar(fb_width, 1, YELLOW);
    printcol("x", YELLOW);
    printcolvar(fb_height, 1, YELLOW);
    print("\n");

}

void time() {
    checkCMOSTime();
    // printcolvar((uint32_t)"Seconds from boot: ", 0, VGA_COLOR_WHITE); After a long time.. it's gone
    printcolvar(CurrentTime, 1, VGA_COLOR_YELLOW);
}

void date() { checkCMOSTime(); // Checks the time and tells the date according to the calculation of the 
	// Unlike this prehistoric section, this function was written not in 1970 but December 4 2026.
	// And oof is 2027 getting close
	int y = 1970;
	char year[10000];
	int yd = 365; // Year days.

	int md[] = {31, 28, 31, 30, 31, 30,
	                   31, 31, 30, 31, 30, 31};
	
	int m = 1;
	char month[10000];
	int d = 1;
	char day[10000];
	
	// We gonna sort out the minutes first of all. Because i have a brain smaller than a pea.
	int s = CurrentTime;

	s = CurrentTime;
	d = s / 86400;
	s %= 86400;
	if (y % 4 == 0 && (y % 100 != 0 || y % 400 == 0)) {yd = 366;}
	else {yd = 365;}
	if (yd == 366) {md[1] = 29;}
	else {md[1] = 28;}
	
	while (d >= yd) {
	    d -= yd;
	    y++;

    	if (y % 4 == 0 && (y % 100 != 0 || y % 400 == 0)) {
        	yd = 366;
        	md[1] = 29;
    	} else {
        	yd = 365;
        	md[1] = 28;
    	}
	}
	
	while (d >= md[m - 1]) {
	    d -= md[m - 1];
	    m++;
	}
	
	d++;

	itoa(y, year);
	itoa(m, month);
	itoa(d, day);
	print(year);
	printf("-%s", month);
	printf("-%s", day);
}

// TODO: Fix this shitty command. Doesnt work properly
//       TLDR: Disgrace, fix.
// Re: TODO done, at least i think 
//     Might still be one of, at least, the shittiest commands of this kernel ever. 
//     I admit it: I have not tested this. I am full of shit just like roman bellic 
//                 Niko my cousin! Let's go for some bowling
void snore() {
    // debug = 1; // EMABLE DEBUG FOR SLEEP ET CETERA
    checkCMOSTime();
    char buff1[1024];
    if (debug == 1) { // Originally added debug just to see buff1. How lazy am I?
        printcolvar((uint32_t)"[debug] buffer : ", 0, VGA_COLOR_YELLOW);
        printcolvar((uint32_t)buff1, 0, VGA_COLOR_YELLOW);
        print("\n");
    }
    input("Enter seconds to sleep : ", buff1, buff1 + 1024);
    int preseconds = parse_hex(buff1);
    int seconds = preseconds + 1; // Add 1 second to sleep. THen it'll be accurate to user input
                                  // "Your honor i added an extra second to align with *fucking reality*"\
                                     Re: 10/31/2026 It somehow works, i don't know why but it somehow does.\
                                         Alongside with the rest of the entire kernel
                                  
    sleep(seconds);
    if (debug == 1) {
        printcolvar((uint32_t)"[debug] buffer : ", 0, VGA_COLOR_YELLOW);
        printcolvar((uint32_t)buff1, 0, VGA_COLOR_YELLOW);
        print("\n");
    }
    charis(buff1, buffclearer);
    if (debug == 1) {
        printcolvar((uint32_t)"[debug] buffer : ", 0, VGA_COLOR_YELLOW);
        printcolvar((uint32_t)buff1, 0, VGA_COLOR_YELLOW);
        print("\n");
    }
    seconds = 0; // Clear seconds for next run
    preseconds = 0; // Also this. We shall not forget.
    // debug = 0; // DISABLE DEBUG FOR OTHER SHIT
}

/*  10/26/2026
    Removed reboot() from main.c to system/control.h
    Added panic, DumpRegister too.
*/

int enableDebug() {
    debug = 1;
}
int disableDebug() {
    debug = 0;
}


/*
INITPROC
This is initproc section
Veri good
Helthi
Importan
*/


// usernane()
// Checks for username, etc etc.
// Dev note: Dear me, this might worsen your posture
//           And a neck beard
//           Because handwritten code is always shit.
int username() {
    printcol("[disk] Searching for user in disk\n", VGA_COLOR_WHITE);
    sleep(1);
    char YNcache[10];
    int sata_data = 0;
    int nvme_data = 0;
    int use_nvme = 0;

    if (mounted) {
        strsee(10);
        sata_data = (SeeData[0] != '\0' && SeeData[0] != '0');
    }

    if (nvme_is_ready()) {
        nvmesee(10);
        nvme_data = (SeeData[0] != '\0' && SeeData[0] != '0');
    }

    if (sata_data) {
        strsee(10);
    } else if (nvme_data) {
        use_nvme = 1;
        nvmesee(10);
    } else if (!mounted && !nvme_is_ready()) {
        printcol("[warning] Cannot search for username, no disk mounted.\n", VGA_COLOR_RED);
        sleep(1);
        return 2;
    }

// This checks whether username is in sector 10.
// If not, it asks for username. Then it writes to disk. Repeat
    if(SeeData[0] == '\0' || SeeData[0] == '0') {
        printcol("[warning] Username not found in disk (sector 10)\n", VGA_COLOR_RED);
        input("Skip username? (Y/n) : ", YNcache, YNcache + 10);
        if (YNcache[0] == 'Y' || YNcache[0] == 'y') {
            printcol("[note] Skipping user will temporarily be set to 'root'.\n       Unless you reboot, you will not be able to re-set your username\n", VGA_COLOR_YELLOW);
            return 2;
        }
        else {
            input("Enter username: ", User, User + 1024);
            if (User[0] == '0') {
                printcol("[error] You cannot set first character as 0.", VGA_COLOR_RED);
                reboot();
            }

            if (mounted) {
                strwrite(10, User);
                strsee(10);
            } else {
                nvmewrite(10, User);
                nvmesee(10);
            }
        }
    }
    else {
        printcol("[disk] Found username: ", VGA_COLOR_GREEN);
        printcolvar((uint32_t)SeeData, 0, VGA_COLOR_YELLOW);
        charis(User, SeeData);
        print("\n");
        return 1;
    }
}

// hostname()
// Just same thing as username, BUT checks for data in sector 9.
// Practically useless'nt

int hostname() {
    printcol("[disk] Searching for hostname in disk\n", VGA_COLOR_WHITE);
    char yncache[10];
    int sata_data = 0;
    int nvme_data = 0;
    int use_nvme = 0;

    if (mounted) {
        strsee(9);
        sata_data = (SeeData[0] != '\0' && SeeData[0] != '0');
    }

    if (nvme_is_ready()) {
        nvmesee(9);
        nvme_data = (SeeData[0] != '\0' && SeeData[0] != '0');
    }

    if (sata_data) {
        strsee(9);
    } else if (nvme_data) {
        use_nvme = 1;
        nvmesee(9);
    } else if (!mounted && !nvme_is_ready()) {
        printcol("[warning] Cannot search for hostname, no disk mounted\n          Hostname will temporarily be set to NULL and not be saved.", VGA_COLOR_RED);
        return 2;
    }

    if (SeeData[0] == '\0' || SeeData[0] == '0') {
        printcol("[warning] Cannot find hostname in disk (sector 9)\n", VGA_COLOR_RED);
        input("Skip hostname? (Y/n): ", yncache, yncache + 10);
        if (yncache[0] == 'Y' || yncache[0] == 'y') {
            printcol("[note] Skipping hostname will temporarily be set to 'tour'.\n       Unless you reboot, you will not be able to re-set your hostname", VGA_COLOR_YELLOW);
        } else {
            input("Enter hostname: ", Host, Host + 1024);
            if (Host[0] == '0') {
                printcol("[error] You cannot set first character as 0.", VGA_COLOR_RED);
                reboot();
            }

            if (mounted) {
                strwrite(9, Host);
                strsee(9);
            } else {
                nvmewrite(9, Host);
                nvmesee(9);
            }
        }
    }
    else {
        printcol("[disk] Found hostname: ", VGA_COLOR_GREEN);
        printcolvar((uint32_t)SeeData, 0, VGA_COLOR_YELLOW);
        charis(Host, SeeData);
        print("\n");
        return 1;
    }
}

int fileinit() {
    int sata_ok = sata_mounted;
    int nvme_ok = nvme_mounted;

    print("\n[ext4] Initialising filesystem\n");

    print("[ext4] sata... ");
    if (!sata_mounted && mounted) {
        sata_ok = fs_mount();
    }

    printcol(sata_ok ? "OK\n" : "FAILED\n",
             sata_ok ? VGA_COLOR_GREEN : VGA_COLOR_RED);

    print("[ext4] nvme... ");
    nvme_ok = 0;
    nvme_mounted = 0;
    nvme_ok = fs_mount_nvme();

    printcol(nvme_ok ? "OK\n" : "FAILED\n",
             nvme_ok ? VGA_COLOR_GREEN : VGA_COLOR_RED);

    if (!sata_mounted && !nvme_mounted) {
        return 2;
    }

    if (debug == 1 && sata_mounted) {
        const char *msg = "Doohickey\n";
        fs_write("/sata/welcome.txt", msg, 10, 0);
    }

    return 1;
}



// Starts up username, disk drivers.

int initproc() {
    paging_init((unsigned int)fb_addr, fb_pitch * fb_height);
    pic_remap();
    idt_init();
    ps2_init();
    timer_init(1000);
    task_init();
    asm volatile ("sti");
    pci_scan();
    DetectCPU();
    checkprintram();
    // autopanic();
	// tPyInit();
    
    printcol("\nTOUR, by Turlum25 and DYTRootRed, September, October, November, December 2026\n", VGA_COLOR_GREEN);
    printcolvar((uint32_t)"Version detected: ", 0, VGA_COLOR_GREEN);
    VERSION(VGA_COLOR_YELLOW);
    printcol("\n[warning] You may not be booting off of disk.\n          Your data may be lost after rebooting.\n", VGA_COLOR_RED);

    init_tmpfs(); // Starts temporary file system. Needed for disk mounting
                  // Re: Nov 22 2026: Not needed as of now. Microkernels are superior btw

    printcol("\n[note] This disk driver is still in development. Please use in caution. \n", VGA_COLOR_YELLOW);
    sleep(0.5);
    
    if (pci_get_device_count() == 0) {
        pci_scan();
    }

    // I actually crashed out SO fucking hard here. IASHEGSEUIYG
    // Ykw? I'll use AI just for this. 
    print("[SATA] Initialising SATA... ");
    pci_device_t *ahci_dev = pci_find_device(0x01, 0x06, 0xFF);
    int can_sata = 1;
    if (ahci_dev) {
        pci_enable_device(ahci_dev);
        unsigned int abar = pci_get_bar_address(ahci_dev, 5) & ~0xFu;
        if (abar == 0 || !paging_map_region(abar & ~0xFFFu, 0x10000u)) {
            can_sata = 0;
        }
    }
    if (can_sata && sata_detect_device(&primary_sata_master, 0x1F0, 0x3F6, 0)) {
        printcol("OK", VGA_GREEN);
        mounted = 1;
    } else {
        printcol("FAILED", VGA_COLOR_RED);
    }

    print("\n[NVMe] Initialising NVME... ");
    pci_device_t *nvme_dev = pci_find_device(0x01, 0x08, 0x02);
    int can_nvme = 1;
    if (nvme_dev) {
        pci_enable_device(nvme_dev);
        unsigned int nvme_bar = pci_get_bar_address(nvme_dev, 0) & ~0xFu;
        if (nvme_bar == 0 || !paging_map_region(nvme_bar & ~0xFFFu, 0x10000u)) {
            can_nvme = 0;
        }
    }
    if (can_nvme && nvme_init() == 0) {
        printcol("OK\n", VGA_GREEN);
        nvme_mounted = 1;
    } else {
        printcol("FAILED\n", VGA_COLOR_RED);
        nvme_mounted = 0;
    }




    username();
    /*
    Yeah no need. username() at its duty since 1 am at fucking 20 october
    // Practically telling user to look for their names in the large bytes of ram. HAHAHAHAHAHA IM SO EVIL
    printcol("\n[warning] Username is currently stored in RAM as char 'User'.", VGA_COLOR_RED); 
    // Sir, I was late for work because I was looking for my username in TOUR's RAM
    */
    hostname();
    fileinit();
    pci();

	/*Dear contributor:
	  Please place your new drivers properly. Thank you.*/
	
	print("\n"); usb_init(); // USB HID, PS/2 still works.
    network_init(); // The internet is now TOUR's problem.
    task_start_network_service();

    printcol("\n[info] CPU Generation: ", VGA_COLOR_WHITE);
    printcol(CPUType, VGA_COLOR_GREEN);
    printcol("\n[info] Total memory (KB): ", VGA_COLOR_WHITE);
    printcolvar(TotalRAM, 1, VGA_COLOR_GREEN);
    printcol("\n[info] Taken memory (KB): ", VGA_COLOR_WHITE);
    printcolvar(TakenRAM, 1, VGA_COLOR_GREEN);

    
    printcol("\n\n[info] Set resoliton to ", WHITE);
    printcolvar(fb_width, 1, GREEN);
    printcol("x", GREEN);
    printcolvar(fb_height, 1, GREEN);
    print("\n");
   	print("[info] Date: "); date(); print("\n");
   	print("       Total seconds: "); time(); print("\n");

    print_uint(pmm_get_free_page_count());
    print_text(" free physical pages\n");
    return 0;
}


// End of initproc
// Ok

// Just too damn lazy to explain these two functions, read it, earn some IQ points (you probably have none)
// In case you're a really big dumbass who doesn't know how to read C and use AI to use it:
// strpeek absolutely sudo rm -fr /* your PC. 
// strpoke totally haxxors the mainframe of your pentagon opsec levels and accesses the memory buffer of each FBI agent's terminal
// Trust (/s)

#define STR_SECTOR_SIZE 512u

__attribute__((aligned(4096))) char ReadStorage[512];


static int parse_lba_silent(const char *buff, const char *cmd, uint32_t *lba, const char **args) {
    if (!buff || !cmd || !lba) return 0;
    while (*cmd && *buff == *cmd) { cmd++; buff++; }
    if (*cmd == '\0' && *buff == '\0') {
        *lba = 0u; // Fallback to safe baseline sector
        if (args) *args = buff;
        return 1;  
    }
    if (*cmd != '\0' || (*buff != ' ' && *buff != '\t')) return 0;
    while (*buff == ' ' || *buff == '\t') buff++;

    uint32_t base = 10u;
    if (buff[0] == '0' && (buff[1] == 'x' || buff[1] == 'X')) {
        base = 16u;
        buff += 2;
    }

    uint32_t val = 0;
    int digits = 0;
    while (*buff && *buff != ' ' && *buff != '\t') {
        uint32_t d = 0xFFFFFFFFu;
        if (*buff >= '0' && *buff <= '9') d = (uint32_t)(*buff - '0');
        else if (base == 16u) {
            if (*buff >= 'a' && *buff <= 'f') d = (uint32_t)(*buff - 'a' + 10);
            else if (*buff >= 'A' && *buff <= 'F') d = (uint32_t)(*buff - 'A' + 10);
        }
        if (d >= base || val > (0xFFFFFFFFu - d) / base) return 0;
        val = val * base + d;
        digits++;
        buff++;
    }
    if (!digits) return 0;
    *lba = val;
    while (*buff == ' ' || *buff == '\t') buff++;
    if (args) *args = buff;
    return 1;
}

int strpeek(const char *buff) {
    int use_nvme = 0;

    if (buff[0] == '-' && buff[1] == 'n' &&
        (buff[2] == ' ' || buff[2] == '\0')) {
        use_nvme = 1;
        buff += 2;

        while (*buff == ' ') {
            buff++;
        }
    }

    if ((!use_nvme && !mounted) ||
        (use_nvme && !nvme_is_ready())) {
        printcol("Disk is not mounted.\n", VGA_COLOR_RED);
        return 1;
    }

    uint32_t lba;

    if (!parse_lba_silent(buff, "strpeek", &lba, NULL)) {
        return 0;
    }

    for (uint32_t i = 0; i < STR_SECTOR_SIZE; i++) {
        ReadStorage[i] = '\0';
    }

    if (use_nvme) {
        if (nvme_get_block_size() != STR_SECTOR_SIZE ||
            nvme_read(lba, 1, (void *)ReadStorage) != 0) {
            return 0;
        }
    } else {
        if (!sata_read_sector(&primary_sata_master, lba,
                              (uint8_t *)ReadStorage)) {
            return 0;
        }
    }

    char out_str[2] = { '\0', '\0' };

    for (uint32_t i = 0; i < STR_SECTOR_SIZE; i++) {
        char c = ReadStorage[i];

        if (c >= 32 && c <= 126) {
            out_str[0] = c;
            printcol(out_str, VGA_COLOR_WHITE);
        } else {
            printcol(".", VGA_COLOR_WHITE);
        }
    }

    print("\n");
    return 1;
}


int strpoke(const char *buff) {
    int use_nvme = 0;

    if (buff[0] == '-' && buff[1] == 'n' &&
        (buff[2] == ' ' || buff[2] == '\0')) {
        use_nvme = 1;
        buff += 2;

        while (*buff == ' ') {
            buff++;
        }
    }

    if ((!use_nvme && !mounted) ||
        (use_nvme && !nvme_is_ready())) {
        printcol("Disk is not mounted.\n", VGA_COLOR_RED);
        return 1;
    }

    uint32_t lba;
    const char *payload = NULL;
    uint8_t sector_buff[STR_SECTOR_SIZE];

    if (!parse_lba_silent(buff, "strpoke", &lba, &payload) || !payload || *payload == '\0') { 
        return 0;
    }

    for (uint32_t i = 0; i < STR_SECTOR_SIZE; i++) {
        sector_buff[i] = '\0';
    }

    uint32_t i = 0;

    while (payload[i] != '\0' && i < (STR_SECTOR_SIZE - 1u)) {
        sector_buff[i] = (uint8_t)payload[i];
        i++;
    }

    if (use_nvme) {
        if (nvme_get_block_size() != STR_SECTOR_SIZE ||
            nvme_write(lba, 1, sector_buff) != 0) {
            return 0;
        }
    } else {
        if (!sata_write_sector(&primary_sata_master, lba, sector_buff)) {
            return 0;
        }
    }

    strpeek(buff);
    return 1;
}


// list command!
void list(const char *command) {
    const char *arg = (strncmp(command, "list", 4) == 0) ? command + 4 : command + 2;
    char path[256];

    while (arg && (*arg == ' ' || *arg == '\t')) arg++;

    if (!arg || arg[0] == '\0') {
        strcpy(path, current_directory);
    } else if (arg[0] == '/') {
        strcpy(path, arg);
    } else {
        strcpy(path, current_directory);
        size_t len = strlen(path);
        if (len > 1 && path[len - 1] != '/') {
            path[len++] = '/';
            path[len] = '\0';
        }
        strcpy(path + len, arg);
    }

    size_t plen = strlen(path);
    if (plen > 1 && path[plen - 1] == '/') {
        path[plen - 1] = '\0';
    }

    if (strcmp(path, "/") == 0) {
        printcol("(dir) ", VGA_LIGHT_CYAN);
        printcol("sata", VGA_LIGHT_CYAN);
        printcol(" (Disk)\n", VGA_LIGHT_GREY);

        printcol("(dir) ", VGA_LIGHT_CYAN);
        printcol("nvme", VGA_LIGHT_CYAN);
        printcol(" (Disk)\n", VGA_LIGHT_GREY);

        return;
    }

    if (strcmp(path, "/sata") == 0) {
        if (!sata_mounted) return;
        strcpy(path, "/sata/");
    } else if (strcmp(path, "/nvme") == 0) {
        if (!nvme_mounted) return;
        strcpy(path, "/nvme/");
    } else if (strncmp(path, "/sata/", 6) == 0) {
        if (!sata_mounted) return;
    } else if (strncmp(path, "/nvme/", 6) == 0) {
        if (!nvme_mounted) return;
    } else {
        printcol("Directory not found\n", VGA_COLOR_RED);
        return;
    }

    ext4_dir d;
    if (ext4_dir_open(&d, path) != EOK) {
        printcol("Directory not found\n", VGA_COLOR_RED);
        return;
    }

    const ext4_direntry *de;
    while ((de = ext4_dir_entry_next(&d)) != NULL) {
        const char *name = (const char *)de->name;
        if (name[0] == '.') {
            continue;
        }

        char full_item[512];
        strcpy(full_item, path);
        size_t flen = strlen(full_item);
        if (flen > 1 && full_item[flen - 1] != '/') {
            full_item[flen++] = '/';
            full_item[flen] = '\0';
        }
        strcpy(full_item + flen, name);

        if (de->inode_type == EXT4_DE_DIR) {
            printcol("(dir) ", VGA_LIGHT_CYAN);
            printcol(name, VGA_LIGHT_CYAN);
            printcol(" (Unknown)\n", VGA_LIGHT_GREY);
        } else {
            uint64_t fsz = 0;
            ext4_file f;
            if (ext4_fopen(&f, full_item, "rb") == EOK) {
                fsz = ext4_fsize(&f);
                ext4_fclose(&f);
            }
            printcol("(file) ", VGA_COLOR_WHITE);
            printcol(name, VGA_COLOR_GREEN);
            printcol(" (", VGA_LIGHT_GREY);
            printcolvar(fsz, 1, VGA_LIGHT_GREY);
            printcol("B)\n", VGA_LIGHT_GREY);
        }
    }

    ext4_dir_close(&d);
}

static int shell_next_token(const char **cursor, char *out, size_t max_len) {
    const char *p = *cursor;
    while (*p == ' ' || *p == '\t') p++;
    if (*p == '\0') {
        *cursor = p;
        return 0;
    }
    size_t i = 0;
    while (*p && *p != ' ' && *p != '\t') {
        if (i + 1 >= max_len) return -1;
        out[i++] = *p++;
    }
    out[i] = '\0';
    *cursor = p;
    return 1;
}


// chdir.
void chdir(const char *command) {
    const char *path = (strncmp(command, "chdir", 5) == 0) ? command + 5 : command + 2;

    while (*path == ' ' || *path == '\t') {
        ++path;
    }

    char token[256];
    char resolved[256];

    if (!*path) {
        path = "/";
    }

    const char *cursor = path;

    if (shell_next_token(&cursor, token, sizeof(token)) != 1) {
        printcol("Usage: chdir [directory]\n", VGA_COLOR_YELLOW);
        return;
    }

    while (*cursor == ' ' || *cursor == '\t') {
        ++cursor;
    }

    if (*cursor != '\0') {
        printcol("Usage: chdir [directory] (Too many arguments)\n",
                 VGA_COLOR_YELLOW);
        return;
    }

    if (token[0] == '/') {
        strcpy(resolved, token);
    } else {
        strcpy(resolved, current_directory);
        size_t len = strlen(resolved);
        if (len > 1 && resolved[len - 1] != '/') {
            resolved[len++] = '/';
            resolved[len] = '\0';
        }
        strcpy(resolved + len, token);
    }

    size_t rlen = strlen(resolved);
    if (rlen > 1 && resolved[rlen - 1] == '/') {
        resolved[rlen - 1] = '\0';
        --rlen;
    }

    if (strcmp(resolved, "/") == 0) {
        strcpy(current_directory, "/");
        return;
    }

    if (strcmp(resolved, "/sata") == 0 ||
        strcmp(resolved, "/nvme") == 0) {
        resolved[rlen++] = '/';
        resolved[rlen] = '\0';
    }

    ext4_dir d;
    if (!fs_path_valid(resolved) || ext4_dir_open(&d, resolved) != EOK) {
        printcol("Directory not found\n", VGA_COLOR_RED);
        return;
    }
    ext4_dir_close(&d);

    uint32_t i = 0;
    while (resolved[i] && i < sizeof(current_directory) - 1) {
        current_directory[i] = resolved[i];
        ++i;
    }
    current_directory[i] = '\0';
}

void readFile(const char *command) {
    const char *cursor = command;
    if (strncmp(cursor, "read", 4) == 0) cursor += 4;
    else if (strncmp(cursor, "cat", 3) == 0) cursor += 3;


    if (strncmp(cursor, "read", 4) == 0) {
        cursor += 4;
    }

    char filename[256];
    char extra[256];

    if (shell_next_token(&cursor, filename, sizeof(filename)) != 1 ||
        shell_next_token(&cursor, extra, sizeof(extra)) != 0) {
        printcol("Usage: read <filename>\n", VGA_COLOR_YELLOW);
        return;
    }

    char resolved[256];
    if (filename[0] == '/') {
        strcpy(resolved, filename);
    } else {
        strcpy(resolved, current_directory);
        size_t len = strlen(resolved);
        if (len > 1 && resolved[len - 1] != '/') {
            resolved[len++] = '/';
            resolved[len] = '\0';
        }
        strcpy(resolved + len, filename);
    }

    if (!fs_path_valid(resolved)) {
        printcol("Disk/filesystem is not ready\n", VGA_COLOR_RED);
        return;
    }

    ext4_file f;
    int rc = ext4_fopen(&f, resolved, "rb");
    if (rc != EOK) {
        printf("ext4_fopen failed (%d) for: %s\n", rc, resolved);
        return;
    }

    char buf[512];
    size_t br = 0;
    while ((rc = ext4_fread(&f, buf, sizeof(buf) - 1, &br)) == EOK && br > 0) {
        buf[br] = '\0';
        print(buf);
    }

    if (rc != EOK) {
        printf("ext4_fread error: %d\n", rc);
    }

    ext4_fclose(&f);
    print("\n");
}

void tcol() {
    if (VGA_COLOR_WHITE != 0x0F) {
        VGA_COLOR_WHITE = 0x0F;
    } else {VGA_COLOR_WHITE = 0x00;} 
}






void bcol(const char *character) { // Changes background color
    const char *pointer = character + 5; // "bcol "

    int black = 0;
    int blue = 0;
    int green = 0;
    int cyan = 0;
    int red = 0;
    int magenta = 0;
    int brown = 0;
    int orange = 0;
    int light_grey = 0;
    int dark_grey = 0;
    int light_blue = 0;
    int light_green = 0;
    int light_cyan = 0;
    int light_red = 0;
    int light_magenta = 0;
    int yellow = 0;
    int white = 0;

    str(pointer, "black", black);
    str(pointer, "blue", blue);
    str(pointer, "green", green);
    str(pointer, "cyan", cyan);
    str(pointer, "red", red);
    str(pointer, "magenta", magenta);
    str(pointer, "brown", brown);
    str(pointer, "orange", orange);
    str(pointer, "light grey", light_grey);
    str(pointer, "dark grey", dark_grey);
    str(pointer, "light blue", light_blue);
    str(pointer, "light green", light_green);
    str(pointer, "light cyan", light_cyan);
    str(pointer, "light red", light_red);
    str(pointer, "light magenta", light_magenta);
    str(pointer, "yellow", yellow);
    str(pointer, "white", white);
    
    if (black != 0) {clear_screen(VGA_BLACK);}
    else if (blue != 0) {clear_screen(VGA_BLUE);}
    else if (green != 0) {clear_screen(VGA_GREEN);}
    else if (cyan != 0) {clear_screen(VGA_CYAN);}
    else if (red != 0) {clear_screen(VGA_RED);}
    else if (magenta != 0) {clear_screen(VGA_MAGENTA);}
    else if (brown != 0) {clear_screen(VGA_BROWN);}
    else if (orange != 0) {clear_screen(VGA_BROWN);}
    else if (light_grey != 0) {clear_screen(VGA_LIGHT_GREY);}
    else if (dark_grey != 0) {clear_screen(VGA_DARK_GREY);}
    else if (light_blue != 0) {clear_screen(VGA_LIGHT_BLUE);}
    else if (light_green != 0) {clear_screen(VGA_LIGHT_GREEN);}
    else if (light_cyan != 0) {clear_screen(VGA_LIGHT_CYAN);}
    else if (light_red != 0) {clear_screen(VGA_LIGHT_RED);}
    else if (light_magenta != 0) {clear_screen(VGA_LIGHT_MAGENTA);}
    else if (yellow != 0) {clear_screen(VGA_YELLOW);}
    else if (white != 0) {clear_screen(VGA_WHITE); tcol();}
    else if (pointer[0] == '\0') {clear_screen(VGA_BLACK);
        printcol("Usage: bcol <color>\n", VGA_YELLOW);
        printcol("Colors: black, blue, green, cyan,\nred, magenta, brown, orange, \nlight grey, dark grey, light blue, light green, \nlight cyan, light red, light magenta, yellow, white\n", VGA_LIGHT_CYAN);
    }
}

void coffee() {
    printcol("[err] I'm a teapot\n      Returned code 418\n", VGA_LIGHT_CYAN);
    return;
}

void bob() {printcol("bob\n", VGA_LIGHT_CYAN);}

void knad(const char *character) { // Know About (The) Details
    const char *pointer = character + 5; // "knad "

    if (pointer[0] == '-') {
        if (pointer[1] == 'a') { // knad -a (-all)
            print(sysname);
            printf(" %s", branch);
            print(" ");
            VERSION(VGA_WHITE);
            printf(" %s", build);
            printf(" cpu:%s", CPUType);
            print(" date:");
            date();
        }
        else if (pointer[1] == 'b') { // Build, branch
            print(build);
            printf(" %s", branch);
        }
        else if (pointer[1] == 'n') { // Base name print
            print(sysname);
        }
        else if (pointer[1] == 'v') { // Base version print
            print(vernum);
        }

        else if(pointer[1] == 'h') { // Help
            printcol("knad [-a][-b][-n][-v]\n", VGA_LIGHT_CYAN);
        }
    }
    else {print(vernum);}
}



void pxl() {
    char x[32];
    char y[32];
    char c[32];
    char sx[999];
    char sy[999];

    input("x: ", x, x + sizeof(x));
    input("size x :", sx, sx + sizeof(sx));

    input("y: ", y, y + sizeof(y));
    input("size y:", sy, sy + sizeof(sy));
    input("color: ", c, c + sizeof(c));

    int sizex = atoi(sx);
    int sizey = atoi(sy);
    int xint = atoi(x);
    int yint = atoi(y);
    uint32_t color = RGB_WHITE; // Default obv

    if (strings_match(c, "black")) color = RGB_BLACK;
    else if (strings_match(c, "blue")) color = RGB_BLUE;
    else if (strings_match(c, "green")) color = RGB_GREEN;
    else if (strings_match(c, "cyan")) color = RGB_CYAN;
    else if (strings_match(c, "red")) color = RGB_RED;
    else if (strings_match(c, "magenta")) color = RGB_MAGENTA;
    else if (strings_match(c, "brown")) color = RGB_BROWN;
    else if (strings_match(c, "lightgrey")) color = RGB_LIGHT_GREY;
    else if (strings_match(c, "darkgrey")) color = RGB_DARK_GREY;
    else if (strings_match(c, "lightblue")) color = RGB_LIGHT_BLUE;
    else if (strings_match(c, "lightgreen")) color = RGB_LIGHT_GREEN;
    else if (strings_match(c, "lightcyan")) color = RGB_LIGHT_CYAN;
    else if (strings_match(c, "lightred")) color = RGB_LIGHT_RED;
    else if (strings_match(c, "lightmagenta")) color = RGB_LIGHT_MAGENTA;
    else if (strings_match(c, "yellow")) color = RGB_YELLOW;
    else if (strings_match(c, "white")) color = RGB_WHITE;

    for (int py = 0; py < sizey; py++) {
        for (int px = 0; px < sizex; px++) {
            put_pixel(xint + px, yint + py, color);
        }
    }
}


void halt(const char *message) {
	printf("halt (%s", message);
	printf(")\n");
	for (;;) {asm volatile ("cli; hlt");}	
}

void wasmtest(void) { // I give up
}

void shrek(void) {
	// I have spent a good 3 ish minutes centering this. What the fuck.
	// That simple?
    int start_x = (fb_width - 200) / 2;
    int start_y = (fb_height - 200) / 2;

    for (int y = 0; y < 200; y++) {
        for (int x = 0; x < 200; x++) {
            uint32_t idx = (uint32_t)(y * 200 + x) * 4u;
            uint32_t b = shrek_raw[idx + 0];
            uint32_t g = shrek_raw[idx + 1];
            uint32_t r = shrek_raw[idx + 2];
            put_pixel(start_x + x, start_y + y, (r << 16) | (g << 8) | b);
        }
    }
}

void view(const char *command) {
    const char *cursor = command;
    if (strncmp(cursor, "view", 4) == 0) cursor += 4;

    char filename[256];
    char w_str[32];
    char h_str[32];
    char mode[32];

    if (shell_next_token(&cursor, filename, sizeof(filename)) != 1 ||
        shell_next_token(&cursor, w_str, sizeof(w_str)) != 1 ||
        shell_next_token(&cursor, h_str, sizeof(h_str)) != 1) {
        printcol("Usage: view <file.raw> <width> <height> [center]\n", VGA_COLOR_YELLOW);
        return;
    }

    int center = 0;
    if (shell_next_token(&cursor, mode, sizeof(mode)) == 1 && strings_match(mode, "center")) {
        center = 1;
    }

    int width = atoi(w_str);
    int height = atoi(h_str);
    if (width <= 0 || height <= 0) {
        printcol("Invalid dimensions\n", VGA_COLOR_RED);
        return;
    }

    char resolved[256];
    if (filename[0] == '/') {
        strcpy(resolved, filename);
    } else {
        strcpy(resolved, current_directory);
        size_t len = strlen(resolved);
        if (len > 1 && resolved[len - 1] != '/') {
            resolved[len++] = '/';
            resolved[len] = '\0';
        }
        strcpy(resolved + len, filename);
    }

    if (!fs_path_valid(resolved)) {
        printcol("Disk/filesystem is not mounted\n", VGA_COLOR_RED);
        return;
    }

    ext4_file f;
    if (ext4_fopen(&f, resolved, "rb") != EOK) {
        printcol("File not found: ", VGA_COLOR_RED);
        printcol(resolved, VGA_COLOR_RED);
        print("\n");
        return;
    }

    uint8_t row_buf[1920 * 4];
    size_t row_bytes = (size_t)width * 4u;
    if (row_bytes > sizeof(row_buf)) {
        ext4_fclose(&f);
        printcol("Image too wide (max 1920px)\n", VGA_COLOR_RED);
        return;
    }

    clear_screen(VGA_BLACK);

    if (center) {
        int start_x = ((int)fb_width > width) ? ((int)fb_width - width) / 2 : 0;
        int start_y = ((int)fb_height > height) ? ((int)fb_height - height) / 2 : 0;

        for (int y = 0; y < height; y++) {
            size_t br = 0;
            if (ext4_fread(&f, row_buf, row_bytes, &br) != EOK || br < row_bytes) break;
            for (int x = 0; x < width; x++) {
                uint32_t b = row_buf[x * 4 + 0];
                uint32_t g = row_buf[x * 4 + 1];
                uint32_t r = row_buf[x * 4 + 2];
                put_pixel(start_x + x, start_y + y, (r << 16) | (g << 8) | b);
            }
        }
    } else {
        int dst_w = (int)fb_width;
        int dst_h = (int)fb_height;
        int cached_src_y = -1;

        for (int dy = 0; dy < dst_h; dy++) {
            int sy = (dy * height) / dst_h;
            if (sy != cached_src_y) {
                ext4_fseek(&f, (int64_t)sy * (int64_t)row_bytes, SEEK_SET);
                size_t br = 0;
                if (ext4_fread(&f, row_buf, row_bytes, &br) != EOK || br < row_bytes) break;
                cached_src_y = sy;
            }
            for (int dx = 0; dx < dst_w; dx++) {
                int sx = (dx * width) / dst_w;
                uint32_t b = row_buf[sx * 4 + 0];
                uint32_t g = row_buf[sx * 4 + 1];
                uint32_t r = row_buf[sx * 4 + 2];
                put_pixel((unsigned int)dx, (unsigned int)dy, (r << 16) | (g << 8) | b);
            }
        }
    }

    ext4_fclose(&f);
}

void game()
{
    char world[10] = "        #";
    // Ladees and gentelmen
    // This was gently coded by the peabrain guy that is me, turlum25

    int i;
    // It bounces. Sideways gravity actually. No, it crashes on you
    for (i = 1; i < strlen(world); i++) {
        if (world[i] == '#') {break;}
        world[i] = 'o';
        world[i-1] = ' ';
        print("\r");
        print(world);
        print("\n");
        sleep(1);
    }
    
    for (int j = i - 1; j >= 0; j--) {
        world[j] = 'o';
        if (world[j + 1] != '#') {
            world[j + 1] = ' ';
        }
        print("\r");
        print(world);
        print("\n");
        sleep(1);
    }
}


void runparse(const char *buffer) {
    const char *pointer = buffer + 4; // "run "
    run(pointer);
}

void rm(const char *buffer) {
    const char *pointer = buffer + 3; // "rm "
    if (pointer[0] == '-') {
        if (pointer[1] == 'f') {
            pointer = buffer + 6;
            fs_rmdir(pointer); return;
        }
        printcol("rm [-f, deletes folder] <file/folder>", VGA_LIGHT_CYAN);return;
    }
    else if (pointer[0] == '\0') {
        printcol("rm [-f, deletes folder] <file/folder>", VGA_LIGHT_CYAN);
        return;
    }
    fs_rm(pointer);
    return;
}

void mkdir(const char *buffer) {
    const char *pointer = buffer + 6; // "mkdir "
    fs_mkdir(pointer);
}

/*static inline int fs_write(const char *path, const void *data, size_t len, int append) {
    if (!ext4_mounted) return 0;
    ext4_file f;
    if (ext4_fopen(&f, path, append ? "ab" : "wb") != EOK) return 0;
    size_t written = 0;
    int rc = ext4_fwrite(&f, data, len, &written);
    ext4_fclose(&f);
    fs_sync();
    return (rc == EOK && written == len);
} */ 


void *edit(void) {
    char file[1024] = {0};
    char *buffer = kmalloc(4096);

    if (!buffer) {
        return NULL;
    }

    buffer[0] = '\0';

    clear();

    if (!input("filename> ", file, file + sizeof(file))) {
        kfree(buffer);
        return NULL;
    }

    size_t bytes_read = 0;

    if (fs_read(file, buffer, 4095, &bytes_read) != 0) {
        kfree(buffer);
        return NULL;
    }

    if (bytes_read >= 4096) {
        kfree(buffer);
        return NULL;
    }

    buffer[bytes_read] = '\0';

    print("\n\n");
    mlinput(buffer, buffer + 4096);

    size_t save_length = strlen(buffer);

    if (save_length >= 6 &&
        strcmp(buffer + save_length - 6, "::save") == 0) {
        save_length -= 6;

        if (save_length > 0 && buffer[save_length - 1] == '\n') {
            save_length--;
        }
    }

    fs_write(file, buffer, save_length, 0);

    kfree(buffer);
    return NULL;}








static void tcc_resolve_path(const char *in, char *out) {
    if (in[0] == '/') {
        strcpy(out, in);
    } else {
        strcpy(out, current_directory);
        size_t len = strlen(out);
        if (len > 1 && out[len - 1] != '/') {
            out[len++] = '/';
            out[len] = '\0';
        }
        strcpy(out + len, in);
    }
}

static void tcc_err_cb(void *opaque, const char *msg) {
    (void)opaque;
    printcol(msg, VGA_COLOR_RED);
    print("\n");
}


static int tcc_ends_with(const char *str, const char *suffix) {
    size_t slen = strlen(str), suflen = strlen(suffix);
    if (slen < suflen) return 0;
    return strcmp(str + slen - suflen, suffix) == 0;
}

static void tinycc(const char *command) {
    const char *cursor = command;
    if (strncmp(cursor, "tcc", 3) == 0) cursor += 3;

    char tok[256] = {0};
    char out_path[256] = {0};
    char inputs[32][256];
    int input_count = 0;

    while (shell_next_token(&cursor, tok, sizeof(tok)) == 1) {
        if (strcmp(tok, "-o") == 0) {
            if (shell_next_token(&cursor, tok, sizeof(tok)) != 1) {
                printcol("Usage: tcc <file.c...> [-o <out.elf>]\n", VGA_COLOR_YELLOW);
                return;
            }
            tcc_resolve_path(tok, out_path);
        } else if (input_count < 32) {
            tcc_resolve_path(tok, inputs[input_count++]);
        }
    }

    if (input_count == 0) {
        printcol("Usage: tcc <file.c...> [-o <out.elf>]\n", VGA_COLOR_YELLOW);
        return;
    }

    if (!out_path[0]) { print_text("tcc: specify -o app.elf, then run app.elf\n"); return; }
    TCCState *s = tcc_new();
    if (!s) {
        printcol("tcc: out of memory\n", VGA_COLOR_RED);
        return;
    }

    tcc_set_error_func(s, NULL, tcc_err_cb);
    tcc_set_options(s, "-nostdinc -nostdlib -Wl,-Ttext=0x10001000");

    tcc_add_sysinclude_path(s, "/nvme/tlibc");
    tcc_add_sysinclude_path(s, "/sata/tlibc");
    tcc_add_include_path(s, "/nvme/tlibc");
    tcc_add_include_path(s, "/sata/tlibc");
    tcc_add_library_path(s, "/nvme/tlibc");
    tcc_add_library_path(s, "/sata/tlibc");

    tcc_set_output_type(s, out_path[0] != '\0' ? TCC_OUTPUT_EXE : TCC_OUTPUT_MEMORY);
    if (tcc_add_file(s, "/nvme/tlibc/crt1.o") < 0) {
        tcc_add_file(s, "/sata/tlibc/crt1.o");
    }

    int ok = 1;
    for (int i = 0; i < input_count && ok; i++) {
        if (tcc_ends_with(inputs[i], "/*.c")) {
            char dir_path[256];
            strcpy(dir_path, inputs[i]);
            dir_path[strlen(dir_path) - 3] = '\0';
            ext4_dir d;
            if (ext4_dir_open(&d, dir_path) != EOK) {
                printcol("tcc: directory not found\n", VGA_COLOR_RED);
                ok = 0;
                break;
            }
            const ext4_direntry *de;
            while ((de = ext4_dir_entry_next(&d)) != NULL) {
                const char *name = (const char *)de->name;
                if (de->inode_type != EXT4_DE_DIR && tcc_ends_with(name, ".c")) {
                    char full[256];
                    strcpy(full, dir_path);
                    size_t fl = strlen(full);
                    if (fl > 1 && full[fl - 1] != '/') { full[fl++] = '/'; full[fl] = '\0'; }
                    strcpy(full + fl, name);
                    if (tcc_add_file(s, full) < 0) { ok = 0; break; }
                }
            }
            ext4_dir_close(&d);
        } else {
            if (tcc_add_file(s, inputs[i]) < 0) ok = 0;
        }
    }

    if (!ok) {
        printcol("tcc: compilation failed\n", VGA_COLOR_RED);
    } else if (out_path[0] != '\0') {
        if (tcc_output_file(s, out_path) < 0) {
            printcol("tcc: link failed\n", VGA_COLOR_RED);
        } else {
            printcol("tcc: compiled ", VGA_COLOR_GREEN);
            print(out_path);
            print("\n");
        }
    } else {
        if (tcc_relocate(s) < 0) {
            printcol("tcc: relocate failed\n", VGA_COLOR_RED);
        } else {
            void *entry = tcc_get_symbol(s, "_start");
            if (!entry) entry = tcc_get_symbol(s, "main");
            if (entry) elf32_run((unsigned int)entry);
            else printcol("tcc: no _start or main symbol found\n", VGA_COLOR_RED);
        }
    }

    tcc_delete(s);
}

void autodisk() { // Basic shit don't need AI nowadays
    int nvme = 0;
    int sata = 0;

    if (nvme_mounted == 1 && mounted == 1) {
        strsee(20);
        str(SeeData, "default", sata);
        nvmesee(20);
        str(SeeData, "default", nvme);
        if (nvme == 1 && sata == 0) {
            strcpy(current_directory, "/nvme");
            return;
        }
        else if (sata == 1 && nvme == 0) {
            strcpy(current_directory, "/sata");
            return;
        }
        else if (sata == 1 && nvme == 1) {
            print("[note] System will default to / if both sata and nvme are labeled as default.\n");
            return;
        }
    }
    if (nvme_mounted == 1 && mounted == 0) { strcpy(current_directory, "/nvme"); return; }
    else if (mounted == 1 && nvme_mounted == 0) { strcpy(current_directory, "/sata"); return; }
    else { print("[note] Defaulting to / \n"); return; }
}

// Why do I not comment at all in super fucking duper complicated functions? 


// Dear spookinate from Discord: 
// Prepare to be scared. I added a shell to the fucking kernel
// HAHAHAHA I BROKE THE LAWS OF FUCKING KERNEL DEVELOPMENT
// MIJAJAJAAFBFUIHJGFUIBFDUYFEUIYHFGFUYTEGFBIHDGFUE
void kernel_main(void) __attribute__((noreturn, used));

void kernel_main(void) {
	shell = 1;
    clear_screen(VGA_BLACK);
    extern uint32_t cursor_pos;

    // Main kernel print, stuff.

	char shellbuff[10];
    char buff[1024]; // Input buffer

    // Input string match stuff. Will be 1 when matches.
    static uint8_t CLEAR = 0;
    static uint8_t HELP = 0;
    static uint8_t VER = 0;
    static uint8_t ECHO = 0;
    static uint8_t EXIT = 0;
    static uint8_t PEEK = 0;
    static uint8_t POKE = 0;
    static uint8_t STRPOKE = 0;
    static uint8_t STRPEEK = 0;
    static uint8_t FETCH = 0;
    static uint8_t TIME = 0;
    static uint8_t SLEEP = 0;
    static uint8_t ENABLEDEBUG = 0;
    static uint8_t DISABLEDEBUG = 0;
    static uint8_t REBOOT = 0;
    static uint8_t TSTPNC = 0;
    static uint8_t REGDUMP = 0;
    static uint8_t LIST = 0;
    static uint8_t READ = 0;
    static uint8_t CHDIR = 0;
    static uint8_t RUN = 0;
    static uint8_t BCOL = 0; 
    static uint8_t TCOL = 0;
    static uint8_t BOB = 0;
    static uint8_t CFE = 0;
    static uint8_t KNAD = 0;
    static uint8_t PXL = 0;
    static uint8_t HALT = 0; // Though EXIT exists, it'll be used later. It's also a monument to the first iteration
    static uint8_t PYTHON = 0; // Re: used for WASM now. Too lazy to replace
                               // Re2: shrek.
    static uint8_t IMG = 0;
    static uint8_t DATE = 0;
    static uint8_t PCI = 0;
    static uint8_t MKDIR = 0;
    static uint8_t RM = 0;
    static uint8_t EDIT = 0;
    static uint8_t TCC = 0;

    initproc();
    autodisk();
    
    if (shell != 99) {printcol("\nType 'help' for a list of commands.\n", VGA_COLOR_GREEN);}

    else if (shell == 99) {print("\nDear me, you seem to have forgot to make a shell for TOUR. Don't be lazy"); while(1) {if(shell != 99) {break;}}} // No shell.

    while (1) {

		if (shell == 0) { // Fun stuff to mess around when bored.
						  // This is the newer present shell.
        	printcol("{ ", VGA_COLOR_WHITE);
        	printcol(User, VGA_COLOR_WHITE);
        	printcol("@", VGA_COLOR_WHITE); 
        	printcol(Host, VGA_COLOR_WHITE);
        	print(" ");
        	printcol(current_directory, VGA_COLOR_WHITE);
        	printcol(" }", VGA_COLOR_WHITE); 
        	input(" % ", buff, buff + 1024); }

		// Old shell structure, used 0.01 - 0.06b1 (not exactly b1, internet out as of now).
        else if (shell == 1) {input("# ", buff, buff + 1024);}
        else if (shell == 2) {print("["); // ZSH-like shell.  neat
            print(User);
            print("@");
            print(Host);
            print("] ");
            print(current_directory);
            input(" % ", buff, buff + 1024);}
        else if (shell == 3) {input("$ ", buff, buff + 1024);} // The standard

        str(buff, "help", HELP);
        str(buff, "ver", VER);
        str(buff, "clear", CLEAR);
        ECHO = StringPrefixMatch(buff, "echo ") || strings_match(buff, "echo");
        PEEK = StringPrefixMatch(buff, "peek ");
        POKE = StringPrefixMatch(buff, "poke ");
        str(buff, "fetch", FETCH);
        str(buff, "time", TIME);
        str(buff, "sleep", SLEEP);
        str(buff, "enabledebug", ENABLEDEBUG);
        str(buff, "disabledebug", DISABLEDEBUG);
        str(buff, "reboot", REBOOT);
        STRPEEK = StringPrefixMatch(buff, "strpeek ");
        STRPOKE = StringPrefixMatch(buff, "strpoke ");
        str(buff, "panic", TSTPNC);
        str(buff, "regdump", REGDUMP);
        LIST = strings_match(buff, "list") || StringPrefixMatch(buff, "list ") ||
               strings_match(buff, "ls")   || StringPrefixMatch(buff, "ls ");
        READ = strings_match(buff, "read") || StringPrefixMatch(buff, "read ") ||
               strings_match(buff, "cat")  || StringPrefixMatch(buff, "cat ");
        CHDIR = strings_match(buff, "chdir") || StringPrefixMatch(buff, "chdir ") ||
                strings_match(buff, "cd")    || StringPrefixMatch(buff, "cd ");

        RUN = strings_match(buff, "run") || StringPrefixMatch(buff, "run ");
        RUN = strings_match(buff, "run") || StringPrefixMatch(buff, "run ");
        BCOL = strings_match(buff, "bcol") || StringPrefixMatch(buff, "bcol ");
        str(buff, "tcol", TCOL);
        str(buff, "bob", BOB);
        str(buff, "coffee", CFE);
        KNAD = strings_match(buff, "knad") || StringPrefixMatch(buff, "knad ");
        str(buff, "pxl", PXL);
        str(buff, "halt", HALT);
        str(buff, "shrek", PYTHON);
        IMG = strings_match(buff, "view") || StringPrefixMatch(buff, "view ");
        str(buff, "date", DATE);
        str(buff, "pci", PCI);
        RM = strings_match(buff, "rm") || StringPrefixMatch(buff, "rm ");
        MKDIR = strings_match(buff, "mkdir") || StringPrefixMatch(buff, "mkdir ");
        str(buff, "edit", EDIT);
        TCC = strings_match(buff, "tcc") || StringPrefixMatch(buff, "tcc ");


        if (usb_command(buff)) { /* USB diagnostics. */ }
        else if (!strcmp(buff,"usernettest")) {
            extern void tour_user_network_test(void); tour_user_network_test();
        }
        else if (network_command(buff)) { /* The network nerds handled it. */ }
        else if (HELP != 0) { help(); }
        else if (VER != 0) { ver(); }
        else if (ECHO != 0) { echo(buff); }
        else if (CLEAR != 0) { clear(); }
        else if (PEEK != 0) { peek(buff); }
        else if (POKE != 0) { poke(buff); }
        else if (FETCH != 0) { fetch(); }
        else if (TIME != 0) { time(); }
        else if (SLEEP != 0) { snore(); }
        else if (ENABLEDEBUG != 0) { enableDebug(); }
        else if (DISABLEDEBUG != 0) { disableDebug(); }
        else if (REBOOT != 0) { reboot(); }
        else if (STRPEEK != 0) { strpeek(buff); }
        else if (STRPOKE != 0) { strpoke(buff); }
        else if (TSTPNC != 0) { panic("Debug panic", 123); }
        else if (REGDUMP != 0) { DumpRegisters(); }
        else if (LIST != 0) { list(buff); }
        else if (strcmp(buff, "read") == 0 || strncmp(buff, "read ", 5) == 0) {readFile(buff);}
        else if (CHDIR != 0) { chdir(buff); }
        else if (RUN != 0) { runparse(buff);}
        else if (BCOL != 0) {bcol(buff);}
        else if (TCOL != 0) {tcol();}
        else if (BOB != 0) {bob();}
        else if (CFE != 0) {coffee();}
        else if (KNAD != 0) {knad(buff);}
        else if (PXL != 0) {pxl();}
        else if (HALT != 0) {halt("User decided to halt system");}
        else if (PYTHON != 0) {shrek();}
        else if (IMG != 0) {view(buff);}
        else if (DATE != 0) {date();}
        else if (PCI != 0) {pci();}
        else if (RM != 0) {rm(buff);}
        else if (MKDIR != 0) {mkdir(buff);}
        else if (EDIT != 0) {edit();}
        else if (TCC != 0) { tinycc(buff); }

        else if (buff[0] == '\0') {print("\n");}
        else { 
            printcolvar((uint32_t)"Incorrect command: ", 0, VGA_COLOR_RED);
            printcolvar((uint32_t)buff, 0, VGA_COLOR_RED);
        } 
        
        // This block clears out the variables that enable commands.
        // Specific commands at least. 
        CLEAR = 0;
        HELP = 0;
        VER = 0;
        ECHO = 0;
        EXIT = 0;
        PEEK = 0;
        POKE = 0;
        TIME = 0;
        SLEEP = 0;
        STRPEEK = 0;
        STRPOKE = 0;
        READ = 0;
        LIST = 0;
        CHDIR = 0;
        RUN = 0;
        PXL = 0; // Added this later
        BOB = 0; // This
        CFE = 0; // Also this
        KNAD = 0; // This too. Idk how it worked without these flag resetters :sob:
        // REBOOT = 0; Not needed. This value resets back to 0 after reboot.
        // TSTPNC not needed.
        
        if (cursor_pos != 0) {
            print("\n");
        }
        print("\n");
    }

   // End of main kernel stuff.
}
