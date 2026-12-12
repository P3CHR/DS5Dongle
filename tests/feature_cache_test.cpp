// Host test for src/feature_cache.h, run by tests/test_core.py.
#undef NDEBUG
#include <cassert>
#include <cstring>

#include "feature_cache.h"

int main() {
    static FeatureCache<3, 8> cache;
    uint8_t out[16];

    assert(!cache.has(0x20));
    assert(cache.epoch(0x20) == 0);
    assert(cache.get(0x20, out, sizeof(out)) == 0);

    const uint8_t a[] = {1, 2, 3, 4};
    cache.put(0x20, a, sizeof(a));
    assert(cache.has(0x20));
    assert(cache.get(0x20, out, sizeof(out)) == 4 && memcmp(out, a, 4) == 0);
    // The caller's buffer bounds the copy.
    memset(out, 0xEE, sizeof(out));
    assert(cache.get(0x20, out, 2) == 2 && out[1] == 2 && out[2] == 0xEE);

    // Rewriting a report changes its epoch: this is what a live read waits for.
    const uint32_t before = cache.epoch(0x20);
    cache.put(0x20, a, sizeof(a));
    assert(cache.epoch(0x20) != before);

    // A report longer than a slot is cut, never written past the slot.
    const uint8_t big[12] = {9, 9, 9, 9, 9, 9, 9, 9, 7, 7, 7, 7};
    cache.put(0x05, big, sizeof(big));
    assert(cache.get(0x05, out, sizeof(out)) == 8 && out[7] == 9);

    // With every slot taken, the report written longest ago is replaced.
    cache.put(0x09, a, 1);
    cache.put(0x20, a, 2); // refresh 0x20, so 0x05 is now the oldest
    cache.put(0x22, a, 3);
    assert(!cache.has(0x05));
    assert(cache.has(0x20) && cache.has(0x09) && cache.has(0x22));

    // An epoch read before clear() never matches one read after it.
    const uint32_t old = cache.epoch(0x22);
    cache.clear();
    assert(!cache.has(0x22) && cache.epoch(0x22) == 0);
    cache.put(0x22, a, 3);
    assert(cache.epoch(0x22) != old);

    // An empty report is cached but reads as zero bytes.
    cache.put(0x70, a, 0);
    assert(cache.has(0x70) && cache.get(0x70, out, sizeof(out)) == 0);
    return 0;
}
