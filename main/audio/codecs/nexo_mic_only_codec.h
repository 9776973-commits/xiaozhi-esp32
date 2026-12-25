#ifndef _NEXO_MIC_ONLY_CODEC_H
#define _NEXO_MIC_ONLY_CODEC_H

#include "audio_codec.h"
#include <driver/i2s_std.h>
#include <mutex>
#include <vector>

class NexoMicOnlyCodec : public AudioCodec {
public:
    NexoMicOnlyCodec(int input_sample_rate,
                     gpio_num_t mic_sck,
                     gpio_num_t mic_ws,
                     gpio_num_t mic_din);
    ~NexoMicOnlyCodec() override;

protected:
    int Read(int16_t* dest, int samples) override;
    int Write(const int16_t* data, int samples) override;
    void EnableInput(bool enable) override;
    void EnableOutput(bool enable) override;

private:
    std::mutex mutex_;
    std::vector<int32_t> read_buffer_;
};

#endif
