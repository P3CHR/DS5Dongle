//
// Runtime counters, read by the host through feature report 0xF9
// (tools/config_tool.py stats). They exist so a change to the link or audio
// path can be judged on real hardware instead of by feel.
//

#ifndef DS5_BRIDGE_TELEMETRY_H
#define DS5_BRIDGE_TELEMETRY_H

#include <cstdint>

// Wire layout, little-endian, appended after the two bytes 0xF9 already
// carried (RSSI, audio flags). Only append fields; tools/config_tool.py
// (TELEMETRY_FMT) mirrors this struct.
struct __attribute__((packed)) Telemetry {
    uint8_t version;              // 1
    uint8_t link;                 // TELEMETRY_LINK_* bits
    uint16_t sniff_interval;      // Bluetooth slots (0.625 ms) while in sniff mode, else 0
    uint16_t loop_max_us;         // longest main-loop pass since the last read, saturating
    uint16_t feature_wait_max_ms; // longest blocking feature-report wait since the last read
    uint16_t bt_in_hz;            // input reports received from the controller in the last second
    uint16_t usb_in_hz;           // input reports handed to the host in the last second
    uint16_t audio_tx_hz;         // audio reports sent to the controller in the last second
    uint32_t tx_state_drops;      // state reports discarded by the send queue
    uint32_t tx_audio_drops;      // audio reports discarded by the send queue
    uint32_t haptic_drops;        // haptic frames discarded before packing
    uint32_t speaker_drops;       // speaker frames discarded before encoding
    uint32_t uptime_s;
};

static_assert(sizeof(Telemetry) == 34); // TELEMETRY_FMT; at most 61: 0xF9 holds 63 bytes, two are used

enum : uint8_t {
    TELEMETRY_LINK_CONNECTED = 1 << 0,
    TELEMETRY_LINK_CENTRAL = 1 << 1,      // the dongle is the Bluetooth central
    TELEMETRY_LINK_SNIFF = 1 << 2,
    TELEMETRY_LINK_SPEAKER_IDLE = 1 << 3, // speaker frames currently left out (speaker_idle_gate)
};

// Written from core0 only.
extern Telemetry telemetry;

// Per-second counters behind the *_hz fields.
extern uint16_t telemetry_bt_in, telemetry_usb_in, telemetry_audio_tx;

// Once per main-loop pass.
void telemetry_tick();
// Copies the snapshot and restarts the "since the last read" maxima.
uint16_t telemetry_read(uint8_t *out, uint16_t max);

#endif // DS5_BRIDGE_TELEMETRY_H
