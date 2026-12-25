#include "nexo_mic_only_codec.h"

#include <esp_log.h>
#include <algorithm>
#include <cstdint>
#include <climits>
#include <vector>

#define TAG "NexoMicOnly"

NexoMicOnlyCodec::NexoMicOnlyCodec(
    int input_sample_rate,
    gpio_num_t mic_sck,
    gpio_num_t mic_ws,
    gpio_num_t mic_din) {

    duplex_ = false;
    input_sample_rate_ = input_sample_rate;
    output_sample_rate_ = 0;
    output_enabled_ = false;

    i2s_chan_config_t chan_cfg = {
        .id = XIAOZHI_I2S_PORT(0),
        .role = I2S_ROLE_MASTER,
        .dma_desc_num = AUDIO_CODEC_DMA_DESC_NUM,
        .dma_frame_num = AUDIO_CODEC_DMA_FRAME_NUM,
        .auto_clear_after_cb = true,
        .auto_clear_before_cb = false,
        .intr_priority = 0,
    };

    ESP_ERROR_CHECK(i2s_new_channel(&chan_cfg, nullptr, &rx_handle_));

    i2s_std_config_t std_cfg = {
        .clk_cfg = {
            .sample_rate_hz = static_cast<uint32_t>(input_sample_rate_),
            .clk_src = I2S_CLK_SRC_DEFAULT,
#if SOC_I2S_HW_VERSION_2
            .ext_clk_freq_hz = 0,
#endif
            .mclk_multiple = I2S_MCLK_MULTIPLE_256,
        },
        .slot_cfg = {
            .data_bit_width = I2S_DATA_BIT_WIDTH_32BIT,
            .slot_bit_width = I2S_SLOT_BIT_WIDTH_AUTO,
            .slot_mode = I2S_SLOT_MODE_MONO,
            .slot_mask = I2S_STD_SLOT_LEFT,
            .ws_width = I2S_DATA_BIT_WIDTH_32BIT,
            .ws_pol = false,
            .bit_shift = true,
#if SOC_I2S_HW_VERSION_2
            .left_align = true,
            .big_endian = false,
            .bit_order_lsb = false,
#endif
        },
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = mic_sck,
            .ws = mic_ws,
            .dout = I2S_GPIO_UNUSED,
            .din = mic_din,
            .invert_flags = {
                .mclk_inv = false,
                .bclk_inv = false,
                .ws_inv = false,
            },
        },
    };

    ESP_ERROR_CHECK(i2s_channel_init_std_mode(rx_handle_, &std_cfg));

    ESP_LOGI(TAG, "Microphone-only I2S initialized at %d Hz",
             input_sample_rate_);
}

NexoMicOnlyCodec::~NexoMicOnlyCodec() {
    if (rx_handle_ != nullptr) {
        if (input_enabled_) {
            i2s_channel_disable(rx_handle_);
        }
        i2s_del_channel(rx_handle_);
        rx_handle_ = nullptr;
    }
}

int NexoMicOnlyCodec::Read(int16_t* dest, int samples) {
    std::lock_guard<std::mutex> lock(mutex_);

    if (rx_handle_ == nullptr || samples <= 0 || !input_enabled_) {
        return 0;
    }

    read_buffer_.resize(samples);
    size_t bytes_read = 0;

    esp_err_t err = i2s_channel_read(
        rx_handle_,
        read_buffer_.data(),
        samples * sizeof(int32_t),
        &bytes_read,
        pdMS_TO_TICKS(200)
    );

    if (err != ESP_OK) {
        return 0;
    }

    int count = bytes_read / sizeof(int32_t);

    for (int i = 0; i < count; ++i) {
        int32_t value = read_buffer_[i] >> 12;

        if (input_gain_ > 0.0f) {
            value = static_cast<int32_t>(value * input_gain_);
        }

        value = std::clamp(value, -static_cast<int32_t>(INT16_MAX),
                                  static_cast<int32_t>(INT16_MAX));

        dest[i] = static_cast<int16_t>(value);
    }

    return count;
}

int NexoMicOnlyCodec::Write(const int16_t* data, int samples) {
    // NEXO has no speaker. Discard audio output safely.
    return samples;
}

void NexoMicOnlyCodec::EnableInput(bool enable) {
    std::lock_guard<std::mutex> lock(mutex_);

    if (enable == input_enabled_) {
        return;
    }

    if (enable) {
        ESP_ERROR_CHECK(i2s_channel_enable(rx_handle_));
    } else {
        ESP_ERROR_CHECK(i2s_channel_disable(rx_handle_));
    }

    AudioCodec::EnableInput(enable);
}

void NexoMicOnlyCodec::EnableOutput(bool enable) {
    // No TX channel exists on NEXO.
    AudioCodec::EnableOutput(enable);
}
