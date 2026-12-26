// TB710FU Pogo. Only integer arithmetic, no allocation or timing sleeps.
// Decode the coordinate reports upstream already checks. Ignore release tails.
// mask bits: 1 Spaces / Mission Control / App Expose, 2 zoom, 4 browser, 8 desktop.
#pragma once
#include <stdint.h>
struct PogoGestures {
    struct Event {
        unsigned mod, key;
        bool eat, moved;
    };
    enum Phase { Await, Scroll, Zoom, History, Consumed };
    Phase phase;
    unsigned fingers, ids, seen;
    int x0, y0, r0, rLast, xLast, yLast;
    uint64_t stamp, pulse;
    bool blocked;
    void reset() {
        *this = PogoGestures{};
    }
    static int mag(int a) {
        return a < 0 ? -a : a;
    }
    static int width(int x, int y) {
        x = mag(x);
        y = mag(y);
        return x > y ? x + (3 * y) / 8 : y + (3 * x) / 8;
    }
    Event fire(unsigned mods, unsigned usage) {
        phase = Consumed;
        return {mods, usage, true, true};
    }
    Event step(unsigned n, const int8_t *id, const int32_t *x, const int32_t *y, uint64_t now, bool busy,
               unsigned mask) {
        const Event pass{0, 0, false, false}, stop{0, 0, true, true};
        if (!n || !mask) {
            reset();
            return pass;
        }
        if (n > 4) {
            reset();
            return stop;
        }
        if (stamp && (now < stamp || now - stamp > 250000000ULL))
            reset();
        stamp = now;
        if (busy)
            blocked = true;
        if (phase == Consumed || n < fingers) {
            phase = Consumed;
            return stop;
        }
        if (n < 2)
            return pass;
        int cx = 0, cy = 0, r = 0;
        unsigned bits = 0;
        for (unsigned i = 0; i < n; ++i) {
            if ((unsigned)id[i] >= 16 || (bits & (1u << id[i]))) {
                phase = Consumed;
                return stop;
            }
            bits |= 1u << id[i];
            cx += x[i];
            cy += y[i];
            for (unsigned j = 0; j < i; ++j) {
                int v = width(x[i] - x[j], y[i] - y[j]);
                if (v > r)
                    r = v;
            }
        }
        cx /= (int)n;
        cy /= (int)n;
        if (n != fingers) {
            if (phase == Zoom) {
                phase = Consumed;
                return stop;
            }
            fingers = n;
            ids = bits;
            x0 = xLast = cx;
            y0 = yLast = cy;
            r0 = rLast = r;
            phase = Await;
            seen = 1;
            return n > 2 ? stop : pass;
        }
        if (ids != bits || mag(cx - xLast) > 450 || mag(cy - yLast) > 450 || mag(r - rLast) > 900) {
            phase = Consumed;
            return stop;
        }
        xLast = cx;
        yLast = cy;
        if (seen < 5)
            ++seen;
        int dx = cx - x0, dy = cy - y0, ax = mag(dx), ay = mag(dy), dr = r - r0, ar = mag(dr);
        if (blocked)
            return (n == 2 && phase != Zoom && phase != History) ? pass : stop;
        if (n >= 3) {
            if (seen < 3)
                return stop;
            if (n == 4 && (mask & 8) && ar >= 210 && ar > 2 * (ax + ay))
                return fire(0, 0x44); // F11
            if (!(mask & 1) || ar > 180)
                return stop;
            if (ax >= 170 && ax * 2 > ay * 3)
                return fire(1, dx < 0 ? 0x4f : 0x50);
            if (ay >= 145 && ay * 2 > ax * 3)
                return fire(1, dy < 0 ? 0x52 : 0x51);
            return stop;
        }
        if (phase == Scroll)
            return pass;
        if (phase == Await) {
            if ((mask & 2) && ar >= 40 && ar * 3 > 4 * (ax + ay))
                phase = Zoom;
            else if ((mask & 4) && ax >= 44 && ax > 2 * ay && ax > ar)
                phase = History;
            else if (ay >= 24 && ay >= ax && 2 * ay >= ar)
                phase = Scroll;
        }
        if (phase == Zoom) {
            int delta = r - rLast;
            if (seen >= 3 && mag(delta) >= 110 && (!pulse || now - pulse >= 110000000ULL)) {
                pulse = now;
                rLast = r;
                return {8, delta > 0 ? 0x2eu : 0x2du, true, true};
            }
            return stop;
        }
        if (phase == History) {
            if (seen >= 3 && ax >= 210 && ax > 2 * ay && ax > 2 * ar)
                return fire(8, dx > 0 ? 0x2f : 0x30);
            return stop;
        }
        return {0, 0, false, ax > 50 || ay > 50 || ar > 50};
    }
};
