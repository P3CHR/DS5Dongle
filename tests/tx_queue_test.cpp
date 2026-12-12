// Host test for src/tx_queue.h, run by tests/test_core.py.
#undef NDEBUG
#include <cassert>
#include <cstring>

#include "tx_queue.h"

static void put(TxQueue &q, bool audio, uint8_t tag, uint16_t len) {
    uint8_t *slot = audio ? q.audio.push(len) : q.state.push(len);
    assert(slot != nullptr);
    memset(slot, tag, len);
}

static uint8_t take(TxQueue &q, bool expect_audio, uint16_t expect_len) {
    uint16_t len = 0;
    bool audio = false;
    const uint8_t *data = q.front(len, audio);
    assert(data != nullptr);
    assert(audio == expect_audio);
    assert(len == expect_len);
    const uint8_t tag = data[0];
    assert(data[len - 1] == tag);
    q.pop(audio);
    return tag;
}

int main() {
    static TxQueue q;
    uint16_t len = 0;
    bool audio = false;
    assert(q.empty());
    assert(q.front(len, audio) == nullptr);

    // State goes out before audio that was queued earlier.
    put(q, true, 1, 548);
    put(q, false, 2, 79);
    put(q, false, 3, 143);
    assert(take(q, false, 79) == 2);
    assert(take(q, false, 143) == 3);
    assert(take(q, true, 548) == 1);
    assert(q.empty());

    // A flood of state reports cannot starve audio: after STATE_BURST state
    // packets in a row, a waiting audio packet takes a turn.
    put(q, true, 50, 548);
    put(q, true, 51, 548);
    for (uint8_t i = 0; i < 8; i++) put(q, false, static_cast<uint8_t>(60 + i), 79);
    for (uint8_t i = 0; i < 3; i++) assert(take(q, false, 79) == 60 + i);
    {
        // A send that is retried sees the same packet again.
        uint16_t n = 0;
        bool a = false;
        const uint8_t *first = q.front(n, a);
        assert(a && q.front(n, a) == first);
    }
    assert(take(q, true, 548) == 50);
    for (uint8_t i = 3; i < 6; i++) assert(take(q, false, 79) == 60 + i);
    assert(take(q, true, 548) == 51);
    // With no audio waiting, state runs on without a pause.
    assert(take(q, false, 79) == 66);
    assert(take(q, false, 79) == 67);
    assert(q.empty() && q.state_run == 0);

    // A full audio lane loses its oldest frame, not the newest.
    for (uint8_t i = 10; i < 16; i++) put(q, true, i, 548); // 6 into 4 slots
    assert(q.audio.count == 4);
    assert(q.audio.drops == 2);
    for (uint8_t i = 12; i < 16; i++) assert(take(q, true, 548) == i);

    // The same for state: the most recent command survives.
    for (uint8_t i = 0; i < 20; i++) put(q, false, static_cast<uint8_t>(100 + i), 79); // 20 into 16
    assert(q.state.drops == 4);
    for (uint8_t i = 4; i < 20; i++) assert(take(q, false, 79) == 100 + i);
    assert(q.empty());

    // A report longer than a slot is refused and counted, not truncated.
    assert(q.state.push(144) == nullptr);
    assert(q.audio.push(549) == nullptr);
    assert(q.state.drops == 5 && q.audio.drops == 3);
    assert(q.empty());

    // clear() empties both lanes; pop on an empty lane is harmless.
    put(q, true, 7, 10);
    put(q, false, 8, 10);
    q.clear();
    assert(q.empty());
    q.pop(true);
    q.pop(false);
    assert(q.empty());
    return 0;
}
