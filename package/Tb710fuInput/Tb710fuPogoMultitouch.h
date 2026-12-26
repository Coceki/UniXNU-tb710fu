// TB710FU Pogo protocol -> USB multitouch reports. No userspace event injection.
// Coordinates from TB710FU-Archlinux 4fb93c35. Sensor queries follow the
// public MT2 protocol described by VoodooInput d8978137 and hid-magicmouse.
#pragma once
#include <stdint.h>
namespace PogoMT {
static constexpr uint8_t descriptor[] = {
    5,  1,    9, 2,    0xa1, 1,    9,    1,    0xa1, 0,    0x85, 2,    5,    9,    0x19, 1,    0x29,
    3,  0x15, 0, 0x25, 1,    0x75, 1,    0x95, 3,    0x81, 2,    0x75, 5,    0x95, 1,    0x81, 1,
    5,  1,    9, 0x30, 9,    0x31, 0x15, 0x81, 0x25, 127,  0x75, 8,    0x95, 2,    0x81, 6,    0x95,
    4,  0x81, 1, 0xc0, 0xc0, 5,    13,   9,    5,    0xa1, 1,    6,    0,    255,  9,    12,   0x85,
    63, 0x15, 0, 0x26, 255,  0,    0x75, 8,    0x95, 16,   0x81, 0x22, 0xc0, 6,    0,    255,  9,
    12, 0xa1, 1, 0x85, 68,   9,    12,   0x75, 8,    0x96, 0x6b, 5,    0x81, 0,    0xc0};
struct Features {
    uint32_t last, requests, configs, geometry;
    static unsigned query(unsigned id, uint8_t *p) {
        // Sensor identity, grid, region, parameters, surface and mode.
        // Default physical extent approximates the active cover area in 0.01 mm.
        static const uint8_t d1[] = {0xd1, 129}, d3[] = {0xd3, 1, 22, 30, 3, 149, 0, 20, 30, 98, 5, 0, 0};
        static const uint8_t d0[] = {0xd0, 2, 1, 0, 20, 1, 0, 30, 0, 2, 20, 2, 1, 14, 2, 0};
        static const uint8_t a1[] = {0xa1, 0, 0, 5, 0, 252, 1}, z[] = {127, 0, 0, 0, 0};
        static const uint8_t d9[] = {0xd9, 0xf8, 0x2a, 0,    0,    0x32, 0x19, 0,   0,
                                     0x44, 0xe3, 0x52, 0xff, 0xbd, 0x1e, 0xe4, 0x26};
        const uint8_t *const fields[] = {d1, d3, d0, a1, d9, z};
        const uint8_t sizes[] = {sizeof(d1), sizeof(d3), sizeof(d0), sizeof(a1), sizeof(d9), sizeof(z)};
        unsigned at = 0;
        if (id == 0xdb) {
            p[at++] = 0xdb;
            p[at++] = 1;
        }
        for (unsigned i = 0; i < 6; ++i) {
            if (id == 0xdb) {
                p[at++] = sizes[i];
                p[at++] = 0;
            } else if (id != fields[i][0])
                continue;
            for (unsigned j = 0; j < sizes[i]; ++j)
                p[at++] = fields[i][j];
        }
        if (id == 0xc8 || id == 2 || id == 0) {
            p[0] = (uint8_t)id;
            p[1] = id == 0xc8 ? 8 : 1;
            return 2;
        }
        return at;
    }
    unsigned get(unsigned id, uint8_t *reply) {
        __atomic_fetch_add(&requests, 1u, __ATOMIC_RELAXED);
        if (id == 1) {
            const unsigned reg = __atomic_load_n(&last, __ATOMIC_ACQUIRE);
            if (!reg)
                return 0;
            if (reg == 0xd9)
                return query(reg, reply);
            const unsigned n = query(reg, reply);
            if (!n)
                return 0;
            reply[0] = 1;
            reply[1] = (uint8_t)reg;
            reply[2] = 0;
            reply[3] = (uint8_t)(n - 1);
            reply[4] = 0;
            return 5;
        }
        return query(id, reply);
    }
};
struct Stream {
    struct Pt {
        int32_t x, y;
        uint8_t id, slot;
    };
    Pt prev[4];
    unsigned count;
    uint64_t tick;
    static void point(uint8_t *d, const Pt &p, unsigned phase) {
        const int x = (p.x * 8134 + 1605) / 3211 - 4067;
        const int y = 2603 - (p.y * 5206 + 939) / 1879;
        const uint32_t word = (uint32_t(x) & 8191u) | ((uint32_t(y) & 8191u) << 13) |
                              ((phase ? unsigned(p.slot + 2) : 0u) << 26) | (phase << 29);
        for (unsigned i = 0; i < 4; ++i)
            d[i] = uint8_t(word >> (i * 8));
        const bool valid = phase == 3 || phase == 4;
        d[4] = valid ? 20 : 0;
        d[5] = valid ? 18 : 0;
        d[6] = valid ? 10 : 0;
        d[7] = valid ? 5 : 0;
        d[8] = uint8_t(0x80u + p.slot + 1u);
    }
    unsigned frame(unsigned n, const int8_t *id, const int32_t *x, const int32_t *y, uint64_t now,
                   uint8_t *out) {
        Pt active[4] = {};
        unsigned used = 0, ids = 0;
        if (n > 4)
            return 0;
        for (unsigned i = 0; i < n; ++i) {
            if ((unsigned)id[i] >= 16 || (ids & (1u << id[i])) || (unsigned)x[i] > 3211 ||
                (unsigned)y[i] > 1879)
                return 0;
            ids |= 1u << id[i];
            active[i] = {x[i], y[i], (uint8_t)id[i], 255};
            for (unsigned j = 0; j < count; ++j)
                if (prev[j].id == id[i]) {
                    active[i].slot = prev[j].slot;
                    used |= 1u << active[i].slot;
                }
        }
        if (!n && !count)
            return 0;
        for (unsigned i = 0; i < 12; ++i)
            out[i] = 0;
        out[0] = 2;
        out[7] = n ? 3 : 2;
        out[8] = 49;
        const uint64_t ms = now / 1000000u;
        tick = ms > tick ? ms : tick + 1;
        for (unsigned i = 0; i < 3; ++i)
            out[9 + i] = uint8_t(((tick << 3) | 4) >> (8 * i));
        unsigned len = 12;
        for (unsigned j = 0; j < count; ++j)
            if (!(ids & (1u << prev[j].id))) {
                used |= 1u << prev[j].slot;
                point(out + len, prev[j], 7);
                len += 9;
            }
        for (unsigned i = 0; i < n; ++i) {
            bool fresh = active[i].slot == 255;
            if (fresh) {
                unsigned slot = 0;
                while (slot < 6 && (used & (1u << slot)))
                    ++slot;
                if (slot == 6)
                    return 0;
                used |= 1u << slot;
                active[i].slot = (uint8_t)slot;
            }
            point(out + len, active[i], fresh ? 3u : 4u);
            len += 9;
        }
        for (unsigned i = 0; i < n; ++i)
            prev[i] = active[i];
        count = n;
        return len;
    }
};
} // namespace PogoMT
