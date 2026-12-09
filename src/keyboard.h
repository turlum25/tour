#ifndef KEYBOARD_H
#define KEYBOARD_H

#include "kernel.h"
#include "fb.h"
void newline_32();

static const char scancode_table[64] = {
    0, 0, '1', '2', '3', '4', '5', '6',
    '7', '8', '9', '0', '-', '=', 0, 0,
    'q', 'w', 'e', 'r', 't', 'y', 'u', 'i',
    'o', 'p', '[', ']', 0, 0, 'a', 's',
    'd', 'f', 'g', 'h', 'j', 'k', 'l', ';',
    '\'', '`', 0, '\\', 'z', 'x', 'c', 'v',
    'b', 'n', 'm', ',', '.', '/', 0, '*',
    0, ' ', 0, 0, 0, 0, 0, 0
};

static const char shift_scancode_table[64] = {
    0, 0, '!', '@', '#', '$', '%', '^',
    '&', '*', '(', ')', '_', '+', 0, 0,
    'Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I',
    'O', 'P', '{', '}', 0, 0, 'A', 'S',
    'D', 'F', 'G', 'H', 'J', 'K', 'L', ':',
    '"', '~', 0, '|', 'Z', 'X', 'C', 'V',
    'B', 'N', 'M', '<', '>', '?', 0, '*',
    0, ' ', 0, 0, 0, 0, 0, 0
};


static inline void *keyboard_erase_cursor(char *start, uint32_t origin)
{
    (void)start;
    (void)origin;
    return NULL;
}

static inline void *keyboard_redraw(
    char *start,
    char *current,
    uint32_t origin,
    uint32_t old_length
) {
    if (!start || !current || cols == 0 || rows == 0)
        return NULL;

    uint32_t total_cells = cols * rows;
    uint32_t old_cursor = fb_addr ? cursor_index : vga_text_offset;
    uint32_t pos = origin;
    uint32_t newlines = 0;

    if (fb_addr && old_cursor < total_cells) {
        draw_cell_blank(
            old_cursor % cols,
            old_cursor / cols,
            current_bg
        );
    }

    for (char *p = start; *p && pos < total_cells; p++) {
        if (*p == '\n') {
            pos = ((pos / cols) + 1) * cols;
            newlines++;
            continue;
        }

        if (fb_addr) {
            draw_glyph(
                pos % cols,
                pos / cols,
                *p,
                current_fg,
                current_bg
            );
        } else {
            volatile uint16_t *vga_mem =
                (volatile uint16_t *)VGA_TEXT_ADDR;

            vga_mem[pos] = (current_vga_attr << 8) | *p;
        }

        pos++;
    }

    uint32_t new_end = pos;
    uint32_t old_end = origin + old_length + newlines + 1;

    /* Clear only the leftover characters */
    for (uint32_t i = new_end; i < old_end && i < total_cells; i++) {
        if (fb_addr) {
            draw_cell_blank(i % cols, i / cols, current_bg);
        } else {
            volatile uint16_t *vga_mem =
                (volatile uint16_t *)VGA_TEXT_ADDR;

            vga_mem[i] = (current_vga_attr << 8) | ' ';
        }
    }

    pos = origin;

    for (char *p = start; p < current; p++) {
        if (*p == '\n')
            pos = ((pos / cols) + 1) * cols;
        else
            pos++;
    }

    if (pos >= total_cells)
        pos = total_cells - 1;

    if (fb_addr)
        cursor_index = pos;
    else
        vga_text_offset = pos;

    extern uint32_t cursor_pos;
    cursor_pos = pos * 2u;

    fb_draw_cursor();

    return NULL;
}
static inline void *read_keyboard_input_32(char *start, char *end) {
    char *current = start;
    int extended = 0;

    static int shift_pressed = 0;
    static int caps_locked = 0;

    extern uint32_t cursor_pos;

    if (start == NULL || end == NULL || end <= start)
        return NULL;

    uint32_t origin = fb_addr ? cursor_index : vga_text_offset;
    uint32_t old_length = 0;

    *start = '\0';

    for (;;) {
        if ((inb(0x64) & 1u) == 0)
            continue;

        uint8_t scancode = inb(0x60);

        if (scancode == 0xE0) {
            extended = 1;
            continue;
        }

        if (extended) {
            extended = 0;

            if (scancode == 0x4B && current > start) {
                current--;
                keyboard_redraw(start, current, origin, old_length);
            }
            else if (scancode == 0x4D && *current) {
                current++;
                keyboard_redraw(start, current, origin, old_length);
            }

            continue;
        }

        if (scancode == 0x2A || scancode == 0x36) {
            shift_pressed = 1;
            continue;
        }

        if (scancode == 0xAA || scancode == 0xB6) {
            shift_pressed = 0;
            continue;
        }

        if (scancode == 0x3A) {
            caps_locked = !caps_locked;
            continue;
        }

        if (scancode & 0x80u)
            continue;

        if (scancode == 0x1C) {
            *current = '\0';
            newline_32();
            return start;
        }

        if (scancode == 0x0E) {
            if (current > start) {
                current--;

                char *p = current;
                while (*p) {
                    *p = *(p + 1);
                    p++;
                }

                keyboard_redraw(start, current, origin, old_length);

                old_length = 0;
                while (start[old_length])
                    old_length++;
            }

            continue;
        }

        if (scancode < 64 && current < end - 1) {
            char ch = scancode_table[scancode];
            int is_alpha = (ch >= 'a' && ch <= 'z');

            int use_shift_table =
                is_alpha ? (shift_pressed ^ caps_locked) : shift_pressed;

            char final_ch = use_shift_table
                ? shift_scancode_table[scancode]
                : scancode_table[scancode];

            if (final_ch != '\0') {
                uint32_t length = 0;
                char *p;

                while (start[length])
                    length++;

                if (length >= (uint32_t)(end - start) - 1)
                    continue;

                for (p = start + length + 1; p > current; p--)
                    *p = *(p - 1);

                *current = final_ch;
                current++;

                keyboard_redraw(start, current, origin, old_length);
                old_length = length + 1;
            }
        }
    }
}


static inline void *read_keyboard_input_multi(char *start, char *end)
{
    if (start == NULL || end == NULL || end <= start)
        return NULL;

    char *current = start;

    while (current < end && *current)
        current++;

    if (current == end)
        return NULL;

    int extended = 0;

    static int shift_pressed = 0;
    static int caps_locked = 0;

    uint32_t origin = fb_addr ? cursor_index : vga_text_offset;
    uint32_t old_length = (uint32_t)(current - start);
    uint32_t capacity = (uint32_t)(end - start);

    for (;;) {
        if ((inb(0x64) & 1u) == 0)
            continue;

        uint8_t scancode = inb(0x60);

        if (scancode == 0xE0) {
            extended = 1;
            continue;
        }

        if (extended) {
            extended = 0;

            if (scancode == 0x4B && current > start) {
                current--;

                keyboard_redraw(start, current, origin, old_length);
            }
            else if (scancode == 0x4D && current < start + old_length) {
                current++;

                keyboard_redraw(start, current, origin, old_length);
            }

            continue;
        }

        if (scancode == 0x2A || scancode == 0x36) {
            shift_pressed = 1;
            continue;
        }

        if (scancode == 0xAA || scancode == 0xB6) {
            shift_pressed = 0;
            continue;
        }

        if (scancode == 0x3A) {
            caps_locked = !caps_locked;
            continue;
        }

        if (scancode & 0x80u)
            continue;

        /* Enter */
        if (scancode == 0x1C) {
            char *line = current;

            while (line > start && *(line - 1) != '\n')
                line--;

            uint32_t line_length = (uint32_t)(current - line);

            if (line_length == 6 &&
                current == start + old_length &&
                line[0] == ':' &&
                line[1] == ':' &&
                line[2] == 's' &&
                line[3] == 'a' &&
                line[4] == 'v' &&
                line[5] == 'e') {
                return start;
            }

            if (old_length < capacity - 1) {
                for (char *p = start + old_length + 1;
                     p > current;
                     p--) {
                    *p = *(p - 1);
                }

                *current++ = '\n';
                old_length++;

                keyboard_redraw(start, current, origin, old_length - 1);
            }

            continue;
        }

        /* Backspace */
        if (scancode == 0x0E) {
            if (current > start) {
                current--;

                for (char *p = current;
                     p < start + old_length;
                     p++) {
                    *p = *(p + 1);
                }

                old_length--;

                keyboard_redraw(start, current, origin, old_length + 1);
            }

            continue;
        }

        /* Normal characters */
        if (scancode < 64 && old_length < capacity - 1) {
            char ch = scancode_table[scancode];

            int is_alpha = (ch >= 'a' && ch <= 'z');

            int use_shift_table =
                is_alpha
                    ? (shift_pressed ^ caps_locked)
                    : shift_pressed;

            char final_ch = use_shift_table
                ? shift_scancode_table[scancode]
                : scancode_table[scancode];

            if (final_ch != '\0') {
                for (char *p = start + old_length + 1;
                     p > current;
                     p--) {
                    *p = *(p - 1);
                }

                *current++ = final_ch;
                old_length++;

                keyboard_redraw(start, current, origin, old_length - 1);
            }
        }
    }
}


static inline void *input(const char *prompt, char *buffer, char *buffer_end) {
    while (*prompt != '\0') {
        put_char(*prompt++, VGA_COLOR_WHITE);
    }

    return read_keyboard_input_32(buffer, buffer_end);
}

static inline void *mlinput(char *buffer, char *buffer_end)
{
    if (!buffer || !buffer_end || buffer_end <= buffer)
        return NULL;

    return read_keyboard_input_multi(buffer, buffer_end);
}

#define str(str1, str2, output) (output = strings_match(str1, str2))

#endif /* KEYBOARD_H */