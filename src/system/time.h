#ifndef TIME_H
#define TIME_H

#include "../kernel.h"
#include "../net/network.h"
#include "../drivers/usb.h"
#include "../drivers/sleep/sleep.h"
#include "task.h"

extern uint32_t CurrentTime;
extern uint8_t CurrentHour;
extern uint8_t CurrentMinute;
extern uint8_t CurrentSec;

static inline uint8_t readCMOSRegister(uint8_t reg) {
    outb(0x70, (inb(0x70) & 0x80) | (reg & 0x7F));
    return inb(0x71);
}

static inline uint8_t cmosBCD(uint8_t value) {
    return (uint8_t)(((value >> 4) * 10) + (value & 0x0F));
}

static inline void checkCMOSTime(void) {
    uint8_t second, minute, hour, day, month, year, century;
    uint8_t status_b;

    while (readCMOSRegister(0x0A) & 0x80) {
    }

    second = readCMOSRegister(0x00);
    minute = readCMOSRegister(0x02);
    hour = readCMOSRegister(0x04);
    day = readCMOSRegister(0x07);
    month = readCMOSRegister(0x08);
    year = readCMOSRegister(0x09);
    century = readCMOSRegister(0x32);
    status_b = readCMOSRegister(0x0B);

    while (readCMOSRegister(0x0A) & 0x80) {
    }

    if (!(status_b & 0x04)) {
        second = cmosBCD(second);
        minute = cmosBCD(minute);
        day = cmosBCD(day);
        month = cmosBCD(month);
        year = cmosBCD(year);
        century = cmosBCD(century);
    }

    if (!(status_b & 0x02)) {
        uint8_t pm = hour & 0x80;
        hour &= 0x7F;

        if (!(status_b & 0x04)) {
            hour = cmosBCD(hour);
        }

        hour = (hour % 12) + (pm ? 12 : 0);
    } else if (!(status_b & 0x04)) {
        hour = cmosBCD(hour);
    }

    uint32_t full_year = century * 100 + year;

    if (century < 19 || century > 99) {
        full_year = year < 70 ? 2000 + year : 1900 + year;
    }

    uint32_t days = 0;

    for (uint32_t y = 1970; y < full_year; y++) {
        days += (y % 4 == 0 && (y % 100 != 0 || y % 400 == 0)) ? 366 : 365;
    }

    static const uint8_t month_days[12] = {
        31, 28, 31, 30, 31, 30,
        31, 31, 30, 31, 30, 31
    };

    for (uint32_t m = 1; m < month; m++) {
        days += month_days[m - 1];

        if (m == 2 && full_year % 4 == 0 &&
            (full_year % 100 != 0 || full_year % 400 == 0)) {
            days++;
        }
    }

    days += day - 1;

    CurrentHour = hour;
    CurrentMinute = minute;
    CurrentSec = second;

    CurrentTime = days * 86400u +
                  hour * 3600u +
                  minute * 60u +
                  second;
}

void sleep(uint32_t seconds) {
    checkCMOSTime();

    uint32_t start_tick = CurrentTime;

    while ((CurrentTime - start_tick) < seconds) {
        if(task_current_pid()==0) {
            network_poll();
            usb_poll();
            msleep(1);
        }
        checkCMOSTime();
    }
}

#endif /* TIME_H */