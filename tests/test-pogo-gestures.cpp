#include <cassert>
#include <cstdint>
#include <cstdio>
#include "Tb710fuPogoGestures.h"

int main() {
    PogoGestures pad{};
    uint64_t now = 0;
    auto move = [&](unsigned n, int dx = 0, int dy = 0, int spread = 0, bool held = false,
                    unsigned mask = 15, bool reversed = false) {
        int8_t id[4];
        int32_t x[4], y[4];
        for (unsigned i = 0; i < 4; ++i) {
            int k = reversed ? (int)n - 1 - (int)i : (int)i;
            id[i] = k;
            x[i] = 500 + dx + 160 * k + (k ? spread : -spread);
            y[i] = 350 + dy;
        }
        return pad.step(n, id, x, y, now += 16000000ULL, held, mask);
    };
    auto swipe = [&](unsigned n, int dx, int dy, unsigned key, unsigned mod) {
        move(0);
        move(1);
        move(n);
        move(n, dx / 2, dy / 2, 0, false, 15, true);
        auto a = move(n, dx, dy);
        assert(a.key == key && a.mod == mod && a.eat && a.moved);
        assert(!move(n, dx + 15, dy).key && move(1).eat && !move(0).eat);
    };
    for (unsigned n = 3; n <= 4; ++n) {
        swipe(n, -220, 10, 0x4f, 1);
        swipe(n, 225, 0, 0x50, 1);
        swipe(n, 15, -200, 0x52, 1);
        swipe(n, 0, 190, 0x51, 1);
    }
    swipe(2, 250, 25, 0x2f, 8);
    swipe(2, -250, 25, 0x30, 8);
    move(2);
    assert(!move(2, 1, 32).eat);
    assert(!move(2, 289, 55).key);
    move(0);
    move(2);
    move(2, 0, 0, 25);
    assert(move(2, 0, 0, 65).key == 0x2e);
    assert(!move(2, 0, 0, 130).key);
    now += 120000000ULL;
    assert(move(2, 0, 0, -5).key == 0x2d);
    assert(move(1).eat);
    move(0);
    move(4);
    move(4, 0, 0, 45);
    assert(move(4, 0, 0, 125).key == 0x44);
    move(0);
    move(3);
    move(3, 120, 0, 0, true);
    assert(!move(3, 240).key);
    move(0);
    move(3);
    move(3, 100);
    now += 500000000ULL;
    assert(!move(3, 245).key);
    move(0);
    move(3);
    move(3, 100, 80);
    assert(!move(3, 200, 190).key);
    move(0);
    move(2);
    move(2, 120, 0, 0, false, 1);
    assert(!move(2, 240, 0, 0, false, 1).key);
    move(0);
    move(3);
    move(3, 112);
    assert(!move(3, 280, 0, 0, false, 0).eat);
    move(0);
    assert(!move(1).eat && !move(2).moved && !move(0).moved);
    move(3);
    move(3, 90);
    assert(!move(3, 650).key);
    assert(!move(3, 235).key);
    move(0);
    move(3);
    move(3, -120);
    pad.reset();
    assert(!move(3, -230).key);
    puts("PASS Pogo gesture direction, count, lift, reset, repeat, timing, key/click suppression and mask");
}
