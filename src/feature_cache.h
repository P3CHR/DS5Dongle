//
// Fixed-size cache of the controller's feature reports.
//
// Replaces a heap-backed map of vectors that was filled from the Bluetooth
// receive handler: no allocation on that path, and every length is bounded.
//

#ifndef DS5_BRIDGE_FEATURE_CACHE_H
#define DS5_BRIDGE_FEATURE_CACHE_H

#include <cstdint>
#include <cstring>

template<uint8_t SLOTS, uint16_t MAX_LEN>
struct FeatureCache {
    struct Slot {
        bool used;
        uint8_t id;
        uint16_t len;
        uint32_t stamp; // value of clock when the slot was last written
        uint8_t data[MAX_LEN];
    };

    Slot slots[SLOTS]{};
    uint32_t clock = 0;

    const Slot *find(uint8_t id) const {
        for (const auto &slot : slots) {
            if (slot.used && slot.id == id) return &slot;
        }
        return nullptr;
    }

    // Stores a report; one longer than MAX_LEN is cut to MAX_LEN. When every
    // slot is taken, the report written longest ago makes room.
    void put(uint8_t id, const uint8_t *data, uint16_t len) {
        Slot *slot = const_cast<Slot *>(find(id));
        if (slot == nullptr) {
            slot = &slots[0];
            for (auto &candidate : slots) {
                if (!candidate.used) {
                    slot = &candidate;
                    break;
                }
                if (candidate.stamp < slot->stamp) slot = &candidate;
            }
        }
        slot->used = true;
        slot->id = id;
        slot->len = len < MAX_LEN ? len : MAX_LEN;
        memcpy(slot->data, data, slot->len);
        slot->stamp = ++clock;
    }

    // Copies up to max bytes of the report into out; 0 when it is not cached.
    uint16_t get(uint8_t id, uint8_t *out, uint16_t max) const {
        const Slot *slot = find(id);
        if (slot == nullptr) return 0;
        const uint16_t n = slot->len < max ? slot->len : max;
        memcpy(out, slot->data, n);
        return n;
    }

    bool has(uint8_t id) const { return find(id) != nullptr; }

    // Changes every time the report is written; 0 while it is not cached.
    uint32_t epoch(uint8_t id) const {
        const Slot *slot = find(id);
        return slot != nullptr ? slot->stamp : 0;
    }

    // Keeps clock, so an epoch read before clear() never matches one after it.
    void clear() {
        for (auto &slot : slots) slot.used = false;
    }
};

#endif // DS5_BRIDGE_FEATURE_CACHE_H
