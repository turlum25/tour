#ifndef FB_H
#define FB_H

#include <stdint.h>
#include "font.h"
#include "colors.h"

#define GLYPH_W 8
#define GLYPH_H 16
#define VGA_TEXT_ADDR 0xB8000
#define VGA_COLS 80
#define VGA_ROWS 25

extern unsigned char* fb_addr;
extern unsigned int fb_pitch;
extern unsigned int fb_width;
extern unsigned int fb_height;
extern unsigned int fb_bpp;

extern unsigned int cols;
extern unsigned int rows;

extern unsigned int cursor_index;
extern unsigned int vga_text_offset;

extern unsigned int current_fg;
extern unsigned int current_bg;
extern unsigned char current_vga_attr;

extern unsigned char* fb_back_ptr;
extern unsigned char* fb_front_ptr;
extern unsigned int fb_back_size;

extern void* kmalloc(unsigned int size);

static inline void clear_screen_reset_cursor(void);

static unsigned int color_to_rgb(unsigned char color)
{
    switch (color & 0x0F) {
        case 0:  return 0x00000000;
        case 1:  return 0x000000AA;
        case 2:  return 0x0000AA00;
        case 3:  return 0x0000AAAA;
        case 4:  return 0x00AA0000;
        case 5:  return 0x00AA00AA;
        case 6:  return 0x00AA5500;
        case 7:  return 0x00AAAAAA;
        case 8:  return 0x00555555;
        case 9:  return 0x005555FF;
        case 10: return 0x0055FF55;
        case 11: return 0x0055FFFF;
        case 12: return 0x00FF5555;
        case 13: return 0x00FF55FF;
        case 14: return 0x00FFFF55;
        case 15: return 0x00FFFFFF;
        default: return 0x00FFFFFF;
    }
}

static unsigned char rgb_to_vga_attr(unsigned int rgb)
{
    unsigned char r = (rgb >> 16) & 0xFF;
    unsigned char g = (rgb >> 8) & 0xFF;
    unsigned char b = rgb & 0xFF;
    unsigned char attr = 0;
    if (r > 128) attr |= 4;
    if (g > 128) attr |= 2;
    if (b > 128) attr |= 1;
    if (r > 200 || g > 200 || b > 200) attr |= 8;
    return attr;
}

static inline void fb_attach_backbuffer(void)
{
    if (!fb_addr || (fb_back_ptr && fb_front_ptr) || fb_height == 0 || fb_pitch == 0) return;
    unsigned int sz = fb_height * fb_pitch;
    unsigned char* back = (unsigned char*)kmalloc(sz);
    unsigned char* front = (unsigned char*)kmalloc(sz);
    if (back && front) {
        unsigned char* dst = back;
        unsigned char* src = fb_addr;
        unsigned int words = sz / 4u;
        asm volatile("cld; rep movsl" : "+D"(dst), "+S"(src), "+c"(words) : : "memory", "cc");

        dst = front;
        src = back;
        words = sz / 4u;
        asm volatile("cld; rep movsl" : "+D"(dst), "+S"(src), "+c"(words) : : "memory", "cc");

        fb_back_size = sz;
        fb_back_ptr = back;
        fb_front_ptr = front;
    }
}

static void put_pixel(unsigned int x, unsigned int y, unsigned int rgb)
{
    if (!fb_addr || x >= fb_width || y >= fb_height) {
        return;
    }

    unsigned int offset = y * fb_pitch + x * (fb_bpp / 8);
    unsigned char* p = fb_addr + offset;
    unsigned char* bp = (fb_back_ptr && offset < fb_back_size) ? (fb_back_ptr + offset) : 0;
    unsigned char* fp = (fb_front_ptr && offset < fb_back_size) ? (fb_front_ptr + offset) : 0;

    if (fb_bpp == 32) {
        p[0] = (unsigned char)(rgb & 0xFF);
        p[1] = (unsigned char)((rgb >> 8) & 0xFF);
        p[2] = (unsigned char)((rgb >> 16) & 0xFF);
        p[3] = (unsigned char)((rgb >> 24) & 0xFF);
        if (bp) { bp[0] = p[0]; bp[1] = p[1]; bp[2] = p[2]; bp[3] = p[3]; }
        if (fp) { fp[0] = p[0]; fp[1] = p[1]; fp[2] = p[2]; fp[3] = p[3]; }
    } else if (fb_bpp == 24) {
        p[0] = (unsigned char)(rgb & 0xFF);
        p[1] = (unsigned char)((rgb >> 8) & 0xFF);
        p[2] = (unsigned char)((rgb >> 16) & 0xFF);
        if (bp) { bp[0] = p[0]; bp[1] = p[1]; bp[2] = p[2]; }
        if (fp) { fp[0] = p[0]; fp[1] = p[1]; fp[2] = p[2]; }
    } else if (fb_bpp == 16) {
        unsigned char r = (unsigned char)((rgb >> 16) & 0xFF);
        unsigned char g = (unsigned char)((rgb >> 8) & 0xFF);
        unsigned char b = rgb & 0xFF;
        unsigned short packed = (unsigned short)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
        p[0] = (unsigned char)(packed & 0xFF);
        p[1] = (unsigned char)((packed >> 8) & 0xFF);
        if (bp) { bp[0] = p[0]; bp[1] = p[1]; }
        if (fp) { fp[0] = p[0]; fp[1] = p[1]; }
    }
}

static void draw_glyph(unsigned int col, unsigned int row, char c, unsigned int fg, unsigned int bg)
{
    const unsigned char* glyph = &iso_font[(unsigned char)c * GLYPH_H];

    unsigned int base_x = col * GLYPH_W;
    unsigned int base_y = row * GLYPH_H;

    if (fb_addr && fb_bpp == 32 && base_x + GLYPH_W <= fb_width &&
        base_y + GLYPH_H <= fb_height) {
        for (unsigned int gy = 0; gy < GLYPH_H; gy++) {
            unsigned int offset = (base_y + gy) * fb_pitch + base_x * 4u;
            volatile uint32_t *pixels = (volatile uint32_t *)(fb_addr + offset);
            uint32_t *bpixels = (fb_back_ptr && offset + GLYPH_W * 4u <= fb_back_size)
                ? (uint32_t *)(fb_back_ptr + offset) : 0;
            uint32_t *fpixels = (fb_front_ptr && offset + GLYPH_W * 4u <= fb_back_size)
                ? (uint32_t *)(fb_front_ptr + offset) : 0;
            unsigned int bits = glyph[gy];
            for (unsigned int gx = 0; gx < GLYPH_W; gx++) {
                uint32_t color = (bits & (1u << gx)) ? fg : bg;
                pixels[gx] = color;
                if (bpixels) bpixels[gx] = color;
                if (fpixels) fpixels[gx] = color;
            }
        }
        return;
    }

    for (unsigned int gy = 0; gy < GLYPH_H; gy++) {
        unsigned char bits = glyph[gy];
        for (unsigned int gx = 0; gx < GLYPH_W; gx++) {
            unsigned int rgb = (bits & (1 << gx)) ? fg : bg;
            put_pixel(base_x + gx, base_y + gy, rgb);
        }
    }
}

static void draw_cell_blank(unsigned int col, unsigned int row, unsigned int bg)
{
    draw_glyph(col, row, ' ', bg, bg);
}

static inline void screen_init(unsigned long long addr, unsigned int pitch,
                  unsigned int width, unsigned int height, unsigned int bpp)
{
    if (addr == 0 || (bpp != 32 && bpp != 24 && bpp != 16)) {
        fb_addr = 0;
        cols = VGA_COLS;
        rows = VGA_ROWS;
        vga_text_offset = 0;
        return;
    }

    fb_addr   = (unsigned char*)(unsigned int)addr;
    fb_pitch  = pitch;
    fb_width  = width;
    fb_height = height;
    fb_bpp    = bpp;

    cols = fb_width / GLYPH_W;
    rows = fb_height / GLYPH_H;
    cursor_index = 0;

    fb_attach_backbuffer();
}

static void scroll_screen(void)
{
    if (!fb_addr) {
        unsigned short* vga_mem = (unsigned short*)VGA_TEXT_ADDR;
        for (int i = 0; i < VGA_COLS * (VGA_ROWS - 1); i++) {
            vga_mem[i] = vga_mem[i + VGA_COLS];
        }
        for (int i = VGA_COLS * (VGA_ROWS - 1); i < VGA_COLS * VGA_ROWS; i++) {
            vga_mem[i] = (current_vga_attr << 8) | ' ';
        }
        vga_text_offset -= VGA_COLS;
        return;
    }

    if (!fb_back_ptr || !fb_front_ptr) {
        fb_attach_backbuffer();
    }

    unsigned int row_bytes = GLYPH_H * fb_pitch;
    unsigned int total_bytes = row_bytes * rows;
    unsigned int bytes_to_move = row_bytes * (rows - 1);

    if (fb_back_ptr && fb_front_ptr && total_bytes <= fb_back_size) {
        unsigned char* dst = fb_back_ptr;
        unsigned char* src = fb_back_ptr + row_bytes;
        unsigned int words = bytes_to_move / 4u;
        unsigned int tail = bytes_to_move % 4u;
        asm volatile("cld; rep movsl" : "+D"(dst), "+S"(src), "+c"(words) : : "memory", "cc");
        asm volatile("rep movsb" : "+D"(dst), "+S"(src), "+c"(tail) : : "memory");

        if (fb_bpp == 32) {
            uint32_t* clear_dst = (uint32_t*)(fb_back_ptr + bytes_to_move);
            unsigned int clear_words = row_bytes / 4u;
            asm volatile("cld; rep stosl" : "+D"(clear_dst), "+c"(clear_words) : "a"(current_bg) : "memory", "cc");
        } else {
            unsigned char* real_fb = fb_addr;
            unsigned char* real_front = fb_front_ptr;
            fb_addr = fb_back_ptr;
            fb_front_ptr = 0;
            for (unsigned int c = 0; c < cols; c++) {
                draw_cell_blank(c, rows - 1, current_bg);
            }
            fb_addr = real_fb;
            fb_front_ptr = real_front;
        }

        uint32_t* fb32 = (uint32_t*)fb_addr;
        uint32_t* back32 = (uint32_t*)fb_back_ptr;
        uint32_t* front32 = (uint32_t*)fb_front_ptr;
        unsigned int total_words = total_bytes / 4u;

        for (unsigned int i = 0; i < total_words; i++) {
            uint32_t px = back32[i];
            if (px != front32[i]) {
                front32[i] = px;
                fb32[i] = px;
            }
        }
    } else {
        unsigned char* dst = fb_addr;
        unsigned char* src = fb_addr + row_bytes;
        unsigned int words = bytes_to_move / 4u;
        unsigned int tail = bytes_to_move % 4u;
        asm volatile("cld; rep movsl" : "+D"(dst), "+S"(src), "+c"(words) : : "memory", "cc");
        asm volatile("rep movsb" : "+D"(dst), "+S"(src), "+c"(tail) : : "memory");

        for (unsigned int c = 0; c < cols; c++) {
            draw_cell_blank(c, rows - 1, current_bg);
        }
    }

    cursor_index -= cols;
}

static void advance_cursor(void)
{
    if (!fb_addr) {
        while (vga_text_offset >= VGA_COLS * VGA_ROWS) {
            scroll_screen();
        }
        return;
    }
    while (cursor_index >= cols * rows) {
        scroll_screen();
    }
}

static unsigned int parse_ansi_num(const char* str, int* idx)
{
    unsigned int val = 0;
    while (str[*idx] >= '0' && str[*idx] <= '9') {
        val = (val * 10) + (str[*idx] - '0');
        (*idx)++;
    }
    return val;
}

static inline void fb_print(const char* str, uint8_t col)
{
    current_fg = color_to_rgb(col & 0x0F);
    current_vga_attr = (current_vga_attr & 0xF0) | (col & 0x0F);

    int i = 0;
    while (str[i] != '\0') {
        if (str[i] == '\033' && str[i+1] == '[') {
            int orig_i = i;
            i += 2;
            unsigned int p1 = parse_ansi_num(str, &i);
            
            if (p1 == 38 && str[i] == ';') {
                i++;
                unsigned int p2 = parse_ansi_num(str, &i);
                if (p2 == 2 && str[i] == ';') {
                    i++;
                    unsigned int r = parse_ansi_num(str, &i);
                    if (str[i] == ';') i++;
                    unsigned int g = parse_ansi_num(str, &i);
                    if (str[i] == ';') i++;
                    unsigned int b = parse_ansi_num(str, &i);
                    
                    if (str[i] == 'm') {
                        i++;
                        current_fg = (r << 16) | (g << 8) | b;
                        current_vga_attr = (current_vga_attr & 0xF0) | rgb_to_vga_attr(current_fg);
                        continue;
                    }
                }
            } else if (p1 == 0 && str[i] == 'm') {
                i++;
                current_fg = color_to_rgb(col & 0x0F);
                current_bg = 0x00000000;
                current_vga_attr = (current_vga_attr & 0xF0) | (col & 0x0F);
                continue;
            }

            i = orig_i;
        }

        if (str[i] == '\n') {
            if (!fb_addr) {
                vga_text_offset = ((vga_text_offset / VGA_COLS) + 1) * VGA_COLS;
            } else {
                cursor_index = ((cursor_index / cols) + 1) * cols;
            }
            advance_cursor();
            i++;
            continue;
        }

        if (!fb_addr) {
            unsigned short* vga_mem = (unsigned short*)VGA_TEXT_ADDR;
            vga_mem[vga_text_offset++] = (current_vga_attr << 8) | str[i];
        } else {
            draw_glyph(cursor_index % cols, cursor_index / cols, str[i], current_fg, current_bg);
            cursor_index++;
        }
        advance_cursor();
        i++;
    }
}

static inline void print_char(char c)
{
    if (c == '\n') {
        if (!fb_addr) {
            vga_text_offset = ((vga_text_offset / VGA_COLS) + 1) * VGA_COLS;
        } else {
            cursor_index = ((cursor_index / cols) + 1) * cols;
        }
        advance_cursor();
        return;
    }

    if (c == '\b') {
        if (!fb_addr) {
            if (vga_text_offset > 0) {
                vga_text_offset--;
                unsigned short* vga_mem = (unsigned short*)VGA_TEXT_ADDR;
                vga_mem[vga_text_offset] = (current_vga_attr << 8) | ' ';
            }
        } else {
            if (cursor_index > 0) {
                cursor_index--;
                draw_cell_blank(cursor_index % cols, cursor_index / cols, current_bg);
            }
        }
        return;
    }

    if (!fb_addr) {
        unsigned short* vga_mem = (unsigned short*)VGA_TEXT_ADDR;
        vga_mem[vga_text_offset++] = (current_vga_attr << 8) | c;
    } else {
        draw_glyph(cursor_index % cols, cursor_index / cols, c, current_fg, current_bg);
        cursor_index++;
    }
    advance_cursor();
}

static inline void fb_print_uint(unsigned int n)
{
    char buf[11];
    int i = 10;
    buf[10] = '\0';

    if (n == 0) {
        print_char('0');
        return;
    }

    while (n > 0 && i > 0) {
        i--;
        buf[i] = '0' + (n % 10);
        n /= 10;
    }

    fb_print(&buf[i], 0x0F);
}

static inline void fb_print_hex(unsigned int n)
{
    const char* hex_digits = "0123456789ABCDEF";
    char buf[9];
    buf[8] = '\0';

    for (int i = 7; i >= 0; i--) {
        buf[i] = hex_digits[n & 0xF];
        n >>= 4;
    }

    fb_print("0x", 0x0F);
    fb_print(buf, 0x0F);
}

static inline void clear_screen(unsigned char color)
{
    current_bg = color_to_rgb(color);
    current_vga_attr = (current_vga_attr & 0xF0) | ((color & 0x0F) << 4);

    if (!fb_addr) {
        unsigned short* vga_mem = (unsigned short*)VGA_TEXT_ADDR;
        for (int i = 0; i < VGA_COLS * VGA_ROWS; i++) {
            vga_mem[i] = (current_vga_attr << 8) | ' ';
        }
    } else {
        if (!fb_back_ptr || !fb_front_ptr) {
            fb_attach_backbuffer();
        }
        if (fb_bpp == 32 && fb_back_ptr && fb_front_ptr) {
            uint32_t* bdst = (uint32_t*)fb_back_ptr;
            unsigned int words = fb_back_size / 4u;
            asm volatile("cld; rep stosl" : "+D"(bdst), "+c"(words) : "a"(current_bg) : "memory", "cc");

            uint32_t* fdst = (uint32_t*)fb_front_ptr;
            words = fb_back_size / 4u;
            asm volatile("cld; rep stosl" : "+D"(fdst), "+c"(words) : "a"(current_bg) : "memory", "cc");

            unsigned char* dst = fb_addr;
            unsigned char* src = fb_back_ptr;
            words = fb_back_size / 4u;
            asm volatile("cld; rep movsl" : "+D"(dst), "+S"(src), "+c"(words) : : "memory", "cc");
        } else {
            for (unsigned int r = 0; r < rows; r++) {
                for (unsigned int c = 0; c < cols; c++) {
                    draw_cell_blank(c, r, current_bg);
                }
            }
        }
    }

    clear_screen_reset_cursor();
}

static inline void fb_draw_cursor(void)
{
    unsigned int x, y;

    if (!fb_addr) return;

    x = (cursor_index % cols) * GLYPH_W;
    y = (cursor_index / cols) * GLYPH_H + GLYPH_H - 2;

    for (unsigned int i = 2; i < GLYPH_W - 2; i++)
        put_pixel(x + i, y, current_fg);
}

static inline void clear_screen_reset_cursor(void)
{
    cursor_index = 0;
    vga_text_offset = 0;
}

// void print_text(const char *t) {fb_print(t, VGA_WHITE);}
static inline void sys_fb_blit(const uint32_t *buf, unsigned int w, unsigned int h) {
    if (!fb_addr || !buf || fb_bpp != 32) return;
    unsigned int ox = (fb_width > w) ? (fb_width - w) / 2 : 0;
    unsigned int oy = (fb_height > h) ? (fb_height - h) / 2 : 0;
    unsigned int copy_w = (w > fb_width) ? fb_width : w;
    unsigned int copy_h = (h > fb_height) ? fb_height : h;
    for (unsigned int y = 0; y < copy_h; y++) {
        uint32_t *dst = (uint32_t *)(fb_addr + (oy + y) * fb_pitch) + ox;
        const uint32_t *src = buf + y * w;
        for (unsigned int x = 0; x < copy_w; x++) {
            dst[x] = src[x];
        }
    }
}

#endif