#include "doomkeys.h"
#include "m_argv.h"
#include "doomgeneric.h"

#define DOOMGENERIC_RESX 320
#define DOOMGENERIC_RESY 200

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

unsigned long long __ashldi3(unsigned long long a, int b) {
    if (b <= 0) return a;
    if (b >= 64) return 0;
    unsigned int lo = (unsigned int)a;
    unsigned int hi = (unsigned int)(a >> 32);
    if (b >= 32) {
        hi = lo << (b - 32);
        lo = 0;
    } else {
        hi = (hi << b) | (lo >> (32 - b));
        lo = lo << b;
    }
    return ((unsigned long long)hi << 32) | lo;
}

unsigned long long __lshrdi3(unsigned long long a, int b) {
    if (b <= 0) return a;
    if (b >= 64) return 0;
    unsigned int lo = (unsigned int)a;
    unsigned int hi = (unsigned int)(a >> 32);
    if (b >= 32) {
        lo = hi >> (b - 32);
        hi = 0;
    } else {
        lo = (lo >> b) | (hi << (32 - b));
        hi = hi >> b;
    }
    return ((unsigned long long)hi << 32) | lo;
}

long long __ashrdi3(long long a, int b) {
    if (b <= 0) return a;
    unsigned int lo = (unsigned int)a;
    int hi = (int)((unsigned long long)a >> 32);
    if (b >= 64) {
        unsigned int sign = (hi < 0) ? 0xFFFFFFFFu : 0u;
        return ((unsigned long long)sign << 32) | sign;
    }
    if (b >= 32) {
        lo = (unsigned int)(hi >> (b - 32));
        hi = (hi < 0) ? -1 : 0;
    } else {
        lo = (lo >> b) | ((unsigned int)hi << (32 - b));
        hi = hi >> b;
    }
    return ((unsigned long long)(unsigned int)hi << 32) | lo;
}


long long __divdi3(long long num, long long den) {
    int neg = 0;
    unsigned long long unum, uden, q = 0, r = 0;
    if (num < 0) { neg = !neg; unum = (unsigned long long)(-(num + 1)) + 1ULL; }
    else unum = (unsigned long long)num;
    if (den < 0) { neg = !neg; uden = (unsigned long long)(-(den + 1)) + 1ULL; }
    else uden = (unsigned long long)den;
    if (uden == 0) return 0;
    for (int i = 63; i >= 0; i--) {
        r = (r << 1) | ((unum >> i) & 1ULL);
        if (r >= uden) {
            r -= uden;
            q |= (1ULL << i);
        }
    }
    return neg ? -(long long)q : (long long)q;
}

long long __fixsfdi(float a) {
    union { float f; unsigned int u; } v;
    v.f = a;
    int neg = (v.u >> 31) & 1;
    int exp = ((v.u >> 23) & 0xFF) - 127;
    unsigned long long mant = (v.u & 0x7FFFFFu) | 0x800000u;
    if (exp < 0) return 0;
    if (exp >= 63) return neg ? (-9223372036854775807LL - 1) : 9223372036854775807LL;
    unsigned long long res = (exp >= 23) ? (mant << (exp - 23)) : (mant >> (23 - exp));
    return neg ? -(long long)res : (long long)res;
}


#define KEYQUEUE_SIZE 64
static unsigned short s_KeyQueue[KEYQUEUE_SIZE];
static unsigned int s_KeyQueueWriteIndex = 0;
static unsigned int s_KeyQueueReadIndex = 0;

static unsigned int start_ticks = 0;
static int extended_scancode = 0;

static inline unsigned int tour_sys(unsigned int num, unsigned int ebx, unsigned int ecx, unsigned int edx) {
    unsigned int ret;
    __asm__ volatile ("int $0x80" : "=a"(ret) : "a"(num), "b"(ebx), "c"(ecx), "d"(edx) : "memory");
    return ret;
}

static unsigned char scancode_to_doomkey(unsigned char sc, int ext) {
    if (ext) {
        switch (sc) {
            case 0x48: return KEY_UPARROW;
            case 0x50: return KEY_DOWNARROW;
            case 0x4B: return KEY_LEFTARROW;
            case 0x4D: return KEY_RIGHTARROW;
            case 0x1D: return KEY_FIRE;
            case 0x38: return KEY_RALT;
            default:   return 0;
        }
    }
    switch (sc) {
        case 0x01: return KEY_ESCAPE;
        case 0x1C: return KEY_ENTER;
        case 0x0F: return KEY_TAB;
        case 0x0E: return KEY_BACKSPACE;
        case 0x39: return KEY_USE;
        case 0x1D: return KEY_FIRE;
        case 0x2A:
        case 0x36: return KEY_RSHIFT;
        case 0x38: return KEY_LALT;
        case 0x48: return KEY_UPARROW;
        case 0x50: return KEY_DOWNARROW;
        case 0x4B: return KEY_LEFTARROW;
        case 0x4D: return KEY_RIGHTARROW;
        case 0x02: return 49;
        case 0x03: return 50;
        case 0x04: return 51;
        case 0x05: return 52;
        case 0x06: return 53;
        case 0x07: return 54;
        case 0x08: return 55;
        case 0x09: return 56;
        case 0x0A: return 57;
        case 0x0B: return 48;
        case 0x0C: return KEY_MINUS;
        case 0x0D: return KEY_EQUALS;
        case 0x10: return 113;
        case 0x11: return 119;
        case 0x12: return 101;
        case 0x13: return 114;
        case 0x14: return 116;
        case 0x15: return 121;
        case 0x16: return 117;
        case 0x17: return 105;
        case 0x18: return 111;
        case 0x19: return 112;
        case 0x1E: return 97;
        case 0x1F: return 115;
        case 0x20: return 100;
        case 0x21: return 102;
        case 0x22: return 103;
        case 0x23: return 104;
        case 0x24: return 106;
        case 0x25: return 107;
        case 0x26: return 108;
        case 0x2C: return 122;
        case 0x2D: return 120;
        case 0x2E: return 99;
        case 0x2F: return 118;
        case 0x30: return 98;
        case 0x31: return 110;
        case 0x32: return 109;
        case 0x33: return 44;
        case 0x34: return 46;
        case 0x35: return 47;
        case 0x3B: return KEY_F1;
        case 0x3C: return KEY_F2;
        case 0x3D: return KEY_F3;
        case 0x3E: return KEY_F4;
        case 0x3F: return KEY_F5;
        case 0x40: return KEY_F6;
        case 0x41: return KEY_F7;
        case 0x42: return KEY_F8;
        case 0x43: return KEY_F9;
        case 0x44: return KEY_F10;
        case 0x57: return KEY_F11;
        default:   return 0;
    }
}

static void add_key_to_queue(int pressed, unsigned char keyCode) {
    unsigned short keyData = (unsigned short)((pressed << 8) | keyCode);
    s_KeyQueue[s_KeyQueueWriteIndex] = keyData;
    s_KeyQueueWriteIndex = (s_KeyQueueWriteIndex + 1) % KEYQUEUE_SIZE;
}

static void poll_tour_keyboard(void) {
    while (1) {
        unsigned char sc = (unsigned char)tour_sys(20, 0, 0, 0);
        if (sc == 0) break;
        if (sc == 0xE0) {
            extended_scancode = 1;
            continue;
        }
        int pressed = (sc & 0x80) ? 0 : 1;
        unsigned char code = sc & 0x7F;
        unsigned char dk = scancode_to_doomkey(code, extended_scancode);
        extended_scancode = 0;
        if (dk != 0) {
            add_key_to_queue(pressed, dk);
        }
    }
}

void DG_Init(void) {
    tour_sys(17, 1000, 0, 0);
    start_ticks = tour_sys(18, 0, 0, 0);
}

void DG_DrawFrame(void) {
    tour_sys(19, (unsigned int)DG_ScreenBuffer, DOOMGENERIC_RESX, DOOMGENERIC_RESY);
    poll_tour_keyboard();
}

void DG_SleepMs(uint32_t ms) {
    tour_sys(16, ms, 0, 0);
}

uint32_t DG_GetTicksMs(void) {
    return tour_sys(18, 0, 0, 0) - start_ticks;
}

int DG_GetKey(int *pressed, unsigned char *doomKey) {
    poll_tour_keyboard();
    if (s_KeyQueueReadIndex == s_KeyQueueWriteIndex) {
        return 0;
    }
    unsigned short keyData = s_KeyQueue[s_KeyQueueReadIndex];
    s_KeyQueueReadIndex = (s_KeyQueueReadIndex + 1) % KEYQUEUE_SIZE;
    *pressed = keyData >> 8;
    *doomKey = keyData & 0xFF;
    return 1;
}

void DG_SetWindowTitle(const char *title) {
    (void)title;
}

int main(int argc, char **argv) {
    doomgeneric_Create(argc, argv);
    while (1) {
        doomgeneric_Tick();
    }
    return 0;
}
