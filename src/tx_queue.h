//
// Transmit lanes for the HID interrupt channel.
//
// State reports (rumble, triggers, LEDs, volume) and audio reports used to
// share one FIFO that dropped the newest entry when it was full. Under radio
// loss that kept stale audio and could drop the report that turns rumble off.
// Here each kind has its own ring: state goes out first, and a full lane
// discards its oldest entry, so the most recent command always survives.
// Reports can therefore leave in a different order than they were built.
//
// Core0 only: bt_write() and the L2CAP handler both run from the main loop.
//

#ifndef DS5_BRIDGE_TX_QUEUE_H
#define DS5_BRIDGE_TX_QUEUE_H

#include <cstdint>

template<uint16_t MAX_LEN, uint8_t DEPTH>
struct TxLane {
    uint8_t data[DEPTH][MAX_LEN];
    uint16_t len[DEPTH];
    uint8_t head = 0; // oldest entry
    uint8_t count = 0;
    uint32_t drops = 0; // entries discarded: lane full, or too long for a slot

    // Slot to fill with n bytes, or nullptr when n does not fit a slot.
    uint8_t *push(uint16_t n) {
        if (n > MAX_LEN) {
            drops++;
            return nullptr;
        }
        if (count == DEPTH) {
            head = (head + 1) % DEPTH;
            count--;
            drops++;
        }
        const uint8_t slot = (head + count) % DEPTH;
        len[slot] = n;
        count++;
        return data[slot];
    }

    void pop() {
        if (count == 0) return;
        head = (head + 1) % DEPTH;
        count--;
    }

    void clear() {
        head = 0;
        count = 0;
    }
};

struct TxQueue {
    // A host that sends state reports faster than the link drains them must
    // not silence haptics: after this many state packets in a row, a waiting
    // audio packet takes a turn.
    static constexpr uint8_t STATE_BURST = 3;

    TxLane<143, 16> state; // 0xA2 + 142-byte report
    TxLane<548, 4> audio;  // 0xA2 + 547-byte report
    uint8_t state_run = 0; // state packets sent in a row while audio waited

    bool empty() const { return state.count == 0 && audio.count == 0; }

    // Next packet to send, nullptr when both lanes are empty. The choice only
    // changes on push or pop, so a send that has to be retried sees the same packet.
    const uint8_t *front(uint16_t &n, bool &is_audio) const {
        if (empty()) return nullptr;
        is_audio = state.count == 0 || (audio.count != 0 && state_run >= STATE_BURST);
        if (is_audio) {
            n = audio.len[audio.head];
            return audio.data[audio.head];
        }
        n = state.len[state.head];
        return state.data[state.head];
    }

    void pop(bool is_audio) {
        if (is_audio) {
            audio.pop();
            state_run = 0;
        } else {
            state.pop();
            state_run = audio.count != 0 ? state_run + 1 : 0;
        }
    }

    void clear() {
        state.clear();
        audio.clear();
        state_run = 0;
    }
};

#endif // DS5_BRIDGE_TX_QUEUE_H
