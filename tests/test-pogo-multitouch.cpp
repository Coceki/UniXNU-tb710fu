#include <cassert>
#include <cstdint>
#include <cstdio>
#include "Tb710fuPogoMultitouch.h"
int main() {
    PogoMT::Stream s{};
    PogoMT::Features f{};
    int8_t id[] = {1, 3, 5, 7};
    int32_t x[] = {0, 3211, 100, 200}, y[] = {0, 1879, 20, 40};
    uint8_t bytes[96] = {};
    assert(f.get(0xdb, bytes) == 74 && bytes[0] == 219 && bytes[73] == 0);
    for (unsigned i = 0; i <= 255; ++i) {
        f.last = i;
        assert(f.get(i, bytes) <= 96 && f.get(1, bytes) <= 96);
    }
    assert(s.frame(2, id, x, y, 1000000, bytes) == 30 && bytes[0] == 2 && (bytes[15] >> 5) == 3);
    assert(bytes[20] == 129 && bytes[29] == 130);
    id[0] = 3;
    id[1] = 1;
    assert(s.frame(3, id, x, y, 1000000, bytes) == 39 && bytes[20] == 130 && bytes[29] == 129 &&
           (bytes[15] >> 5) == 4);
    assert(s.frame(4, id, x, y, 1000000, bytes) == 48);
    assert(!s.frame(5, id, x, y, 0, bytes));
    id[1] = 3;
    assert(!s.frame(2, id, x, y, 0, bytes));
    id[1] = -1;
    assert(!s.frame(2, id, x, y, 0, bytes));
    id[1] = 4;
    x[1] = 3212;
    assert(!s.frame(2, id, x, y, 0, bytes));
    x[1] = 3211;
    assert(s.frame(2, id, x, y, 0, bytes) == 57 && (bytes[15] >> 5) == 7);
    assert(s.frame(0, nullptr, nullptr, nullptr, 0, bytes) == 30 && bytes[7] == 2);
    assert(!s.frame(0, nullptr, nullptr, nullptr, 0, bytes));
    for (unsigned i = 0; i < 100000; ++i) {
        unsigned n = i % 5;
        for (unsigned j = 0; j < 4; ++j) {
            id[j] = (j + i) % 16;
            x[j] = (i + 17 * j) % 3212;
            y[j] = (i + 71 * j) % 1880;
        }
        unsigned len = s.frame(n, id, x, y, uint64_t(i) * 1000000, bytes);
        assert(len <= 84 && (!len || (len - 12) % 9 == 0));
        unsigned mask = 0;
        for (unsigned j = 20; j < len; j += 9) {
            unsigned bit = 1u << (bytes[j] & 15u);
            assert(!(mask & bit));
            mask |= bit;
        }
    }
    puts("PASS MT: 100000 frames, contact transitions, report lengths, bounds, identity");
}
