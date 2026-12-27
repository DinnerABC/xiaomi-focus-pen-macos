// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <stddef.h>
#include <stdint.h>

// ShengHidInput PenBleProfile.h. A bare pressure sample can itself start with 5.
static inline unsigned pen_full_scale(unsigned pid) {
    return pid == 0x4d80 ? 4095 : pid == 0x4d81 ? 16383 : 0;
}
static inline int pen_decode(unsigned pid, unsigned id, const uint8_t *data,
                             size_t length, unsigned *value) {
    unsigned max = pen_full_scale(pid);
    if (!max || !data || !length || !value) return 0;
    if (id == 5) {
        if ((length == 15 || length == 3) && data[0] == id) {
            ++data;
            --length;
        }
        if (length != 14 && length != 2) return 0;
        unsigned raw = data[0] | ((unsigned)data[1] << 8);
        *value = raw > max ? max : raw;
        return 1;
    }
    if (id != 2 || length > 9) return 0;
    unsigned mask = 0;
    for (size_t i = length > 1 && data[0] == id; i < length; ++i) {
        if (data[i] == 0x4e) mask |= 1;
        if (data[i] == 0x4b) mask |= 2;
        if (data[i] == 0x6e) mask |= 4;
    }
    *value = mask;
    return 1;
}

// M80p mouse collection: button byte, signed relative X/Y and signed wheel.
static inline int pen_relative(unsigned pid, const uint8_t *data, size_t size,
                               int *dx, int *dy) {
    if (pid != 0x4d80 || !data || !dx || !dy) return 0;
    if (size == 5 && data[0] == 1) { ++data; --size; }
    if (size != 4) return 0;
    *dx = (int8_t)data[1];
    *dy = (int8_t)data[2];
    return 1;
}

#define PEN_FOCUS_HOLD_MS 320u
