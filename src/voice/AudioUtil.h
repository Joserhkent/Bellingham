#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace audio
{
    // Remuestreo con el filtro paso-bajo de miniaudio (calidad adecuada para STT)
    std::vector<float> resample(const std::vector<float>& in, int fromRate, int toRate);
    std::vector<float> int16ToFloat(const std::vector<int16_t>& in);
    // Lee WAV PCM 16 bit o float32, mezcla a mono y remuestrea a 'targetRate'
    bool loadWav(const std::string& path, std::vector<float>& out, int targetRate = 16000, std::string* error = nullptr);
    bool saveWav16(const std::string& path, const std::vector<float>& samples, int rate);
    float rms(const std::vector<float>& s);
    // Mezcla ruido (blanco o tipo "murmullo" filtrado) a una SNR dada en dB; semilla fija para reproducibilidad
    std::vector<float> addNoise(const std::vector<float>& clean, float snrDb, bool babble, uint32_t seed = 1234);
}
