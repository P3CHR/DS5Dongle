#include "telemetry.h"

#include <cstring>

#include "audio.h"
#include "bt.h"
#include "pico/time.h"

Telemetry telemetry{.version = 1};
uint16_t telemetry_bt_in, telemetry_usb_in, telemetry_audio_tx;

void __not_in_flash_func(telemetry_tick)() {
    static uint64_t last_us = 0;
    static uint64_t second_us = 0;
    const uint64_t now = time_us_64();
    if (last_us != 0) {
        const uint64_t pass = now - last_us;
        if (pass > telemetry.loop_max_us) {
            telemetry.loop_max_us = pass > 0xFFFF ? 0xFFFF : static_cast<uint16_t>(pass);
        }
    }
    last_us = now;
    if (now - second_us >= 1000000) {
        second_us = now;
        telemetry.bt_in_hz = telemetry_bt_in;
        telemetry.usb_in_hz = telemetry_usb_in;
        telemetry.audio_tx_hz = telemetry_audio_tx;
        telemetry_bt_in = telemetry_usb_in = telemetry_audio_tx = 0;
    }
}

uint16_t telemetry_read(uint8_t *out, uint16_t max) {
    bt_fill_telemetry(telemetry);
    if (audio_speaker_idle()) telemetry.link |= TELEMETRY_LINK_SPEAKER_IDLE;
    telemetry.uptime_s = static_cast<uint32_t>(time_us_64() / 1000000);
    const uint16_t n = max < sizeof(telemetry) ? max : static_cast<uint16_t>(sizeof(telemetry));
    memcpy(out, &telemetry, n);
    telemetry.loop_max_us = 0;
    telemetry.feature_wait_max_ms = 0;
    return n;
}
