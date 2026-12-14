#include "headers/stdint.h"
#include "headers/stdarg.h"

#ifndef CPU_H
#define CPU_H

extern char CPUType[];
extern char CPUFull[];

static inline void cpuid_exec(uint32_t leaf, uint32_t *eax, uint32_t *ebx, uint32_t *ecx, uint32_t *edx) {
    asm volatile("cpuid"
                 : "=a"(*eax), "=b"(*ebx), "=c"(*ecx), "=d"(*edx)
                 : "a"(leaf), "c"(0));
}

static inline int str_eq_12(const char *a, const char *b) {
    for (int i = 0; i < 12; i++) {
        if (a[i] != b[i]) return 0;
    }
    return 1;
}

static inline void copy_str_bounded(char *dest, const char *src, int max_len) {
    int i = 0;
    while (src[i] != '\0' && i < max_len - 1) {
        dest[i] = src[i];
        i++;
    }
    dest[i] = '\0';
}

static inline void DetectCPU(void) {
    uint32_t eax, ebx, ecx, edx;

    cpuid_exec(0, &eax, &ebx, &ecx, &edx);
    char vendor[13];
    *(uint32_t *)&vendor[0] = ebx;
    *(uint32_t *)&vendor[4] = edx;
    *(uint32_t *)&vendor[8] = ecx;
    vendor[12] = '\0';

    cpuid_exec(1, &eax, &ebx, &ecx, &edx);
    uint32_t model      = (eax >> 4) & 0xF;
    uint32_t family     = (eax >> 8) & 0xF;
    uint32_t ext_model  = (eax >> 16) & 0xF;
    uint32_t ext_family = (eax >> 20) & 0xFF;

    if (family == 6 || family == 15) {
        model += (ext_model << 4);
    }
    if (family == 15) {
        family += ext_family;
    }

    const char *codename = "Unknown x86 CPU";

    if (str_eq_12(vendor, "GenuineIntel")) {
        codename = "Intel Core Processor";
        if (family == 6) {
            switch (model) {
                case 0x1C: case 0x26: case 0x36:
                    codename = "Intel Atom";
                    break;
                case 0x2A: case 0x2D:
                    codename = "Intel Sandy Bridge";
                    break;
                case 0x3A: case 0x3E:
                    codename = "Intel Ivy Bridge";
                    break;
                case 0x3C: case 0x3F: case 0x45: case 0x46:
                    codename = "Intel Haswell";
                    break;
                case 0x3D: case 0x47: case 0x4F: case 0x56:
                    codename = "Intel Broadwell";
                    break;
                case 0x4E: case 0x5E:
                    codename = "Intel Skylake";
                    break;
                case 0x8E: case 0x9E:
                    codename = "Intel Kaby / Coffee Lake";
                    break;
                default:
                    codename = "Intel P6 / Modern Core";
                    break;
            }
        } else if (family == 15) {
            codename = "Intel Pentium 4";
        } else if (family == 5) {
            codename = "Intel Pentium Classic";
        } else if (family == 4) {
            codename = "Intel i486";
        }
    } else if (str_eq_12(vendor, "AuthenticAMD")) {
        switch (family) {
            case 4:  codename = "AMD Am486 / 5x86"; break;
            case 5:  codename = (model >= 6) ? "AMD K6" : "AMD K5"; break;
            case 6:  codename = "AMD K7 (Athlon)"; break;
            case 15: codename = "AMD K8 (Athlon 64)"; break;
            case 16: codename = "AMD K10 (Phenom)"; break;
            case 21: codename = "AMD Bulldozer"; break;
            case 23: codename = (model >= 0x30) ? "AMD Zen 2" : "AMD Zen / Zen+"; break;
            case 25: codename = (model >= 0x60) ? "AMD Zen 4" : "AMD Zen 3"; break;
            case 26: codename = "AMD Zen 5"; break;
            default: codename = "AMD Processor"; break;
        }
    }

    copy_str_bounded(CPUType, codename, 64);

    cpuid_exec(0x80000000, &eax, &ebx, &ecx, &edx);
    if (eax >= 0x80000004) {
        char brand[49];
        uint32_t *ptr = (uint32_t *)brand;

        for (uint32_t leaf = 0x80000002; leaf <= 0x80000004; leaf++) {
            cpuid_exec(leaf, &eax, &ebx, &ecx, &edx);
            *ptr++ = eax;
            *ptr++ = ebx;
            *ptr++ = ecx;
            *ptr++ = edx;
        }
        brand[48] = '\0';

        int start = 0;
        while (brand[start] == ' ') {
            start++;
        }

        if (brand[start] != '\0') {
            copy_str_bounded(CPUFull, &brand[start], 64);
            return;
        }
    }

    copy_str_bounded(CPUFull, CPUType, 64);
}

#endif
