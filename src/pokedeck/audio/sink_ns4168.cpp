// The black deck's audio output (black/audio/sink.h) on the Pokédeck's NS4168 I2S amplifier: no
// codec, no enable pin and no wake wait. The level is halved here, for every clip (util/pokedeck/
// halflevel).
#include <Arduino.h>
#include <driver/i2s.h>
#include "../../black/audio/sink.h"
#include "../../util/pokedeck/halflevel.h"

namespace audiosink {

extern const int GREETING_VOLUME = 100;
extern const int FINALE_VOLUME = 100;

namespace {
constexpr i2s_port_t PORT = I2S_NUM_0;
constexpr int BCLK = 42, LRCK = 2, DOUT = 41;
constexpr int DMA_BUFS = 6, DMA_LEN = 256;
constexpr size_t CHUNK = 128;   // mono samples per i2s_write
int s_rate = 16000;
bool s_open = false;
int16_t s_buf[2 * CHUNK];       // one clip writes at a time (greeting's output lock)
}  // namespace

bool open(int clipRate) {
    i2s_config_t cfg = {};
    cfg.mode = static_cast<i2s_mode_t>(I2S_MODE_MASTER | I2S_MODE_TX);
    cfg.sample_rate = static_cast<uint32_t>(clipRate);
    cfg.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
    cfg.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
    cfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    cfg.dma_buf_count = DMA_BUFS;
    cfg.dma_buf_len = DMA_LEN;
    cfg.tx_desc_auto_clear = true;   // silence, not the last buffer again, when the clip ends
    i2s_pin_config_t pins = {};
    pins.mck_io_num = I2S_PIN_NO_CHANGE;
    pins.bck_io_num = BCLK;
    pins.ws_io_num = LRCK;
    pins.data_out_num = DOUT;
    pins.data_in_num = I2S_PIN_NO_CHANGE;
    if (i2s_driver_install(PORT, &cfg, 0, nullptr) != ESP_OK) {
        Serial.println("[audio] the I2S driver didn't start");
        return false;
    }
    if (i2s_set_pin(PORT, &pins) != ESP_OK) {
        i2s_driver_uninstall(PORT);
        Serial.println("[audio] the I2S pins didn't take");
        return false;
    }
    s_rate = clipRate;
    s_open = true;
    return true;
}

void write(const int16_t* s, size_t n) {
    while (n && s_open) {
        const size_t k = n < CHUNK ? n : CHUNK;
        halflevel::stereo(s, k, s_buf);
        size_t written = 0;
        // Bounded: a driver that stops taking samples ends the clip instead of hanging the boot.
        if (i2s_write(PORT, s_buf, k * 2 * sizeof(int16_t), &written, pdMS_TO_TICKS(1000)) != ESP_OK || !written) {
            Serial.println("[audio] the sound stopped early");
            s_open = false;              // the rest of this clip is dropped
            i2s_driver_uninstall(PORT);
            return;
        }
        s += k;
        n -= k;
    }
}

void close() {
    if (!s_open) return;
    vTaskDelay(pdMS_TO_TICKS(1000u * DMA_BUFS * DMA_LEN / static_cast<uint32_t>(s_rate) + 20));   // play out
    i2s_driver_uninstall(PORT);
    s_open = false;
}

// A clip cued now is heard at once: this amplifier needs no wake.
bool warm(int) { return true; }

}  // namespace audiosink
