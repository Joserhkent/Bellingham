#include "AudioUtil.h"
#include "miniaudio.h"

#include <cmath>
#include <cstring>
#include <fstream>
#include <random>

namespace audio
{
    std::vector<float> resample(const std::vector<float>& in, int fromRate, int toRate)
    {
        if (fromRate == toRate || in.empty()) return in;
        ma_resampler_config cfg = ma_resampler_config_init(ma_format_f32, 1, static_cast<ma_uint32>(fromRate),
                                                           static_cast<ma_uint32>(toRate), ma_resample_algorithm_linear);
        cfg.linear.lpfOrder = 8;
        ma_resampler rs;
        if (ma_resampler_init(&cfg, nullptr, &rs) != MA_SUCCESS) return {};
        ma_uint64 outFrames = 0;
        ma_resampler_get_expected_output_frame_count(&rs, in.size(), &outFrames);
        std::vector<float> out(static_cast<size_t>(outFrames) + 64);
        ma_uint64 inCount = in.size();
        ma_uint64 outCount = out.size();
        ma_resampler_process_pcm_frames(&rs, in.data(), &inCount, out.data(), &outCount);
        out.resize(static_cast<size_t>(outCount));
        ma_resampler_uninit(&rs, nullptr);
        return out;
    }

    std::vector<float> int16ToFloat(const std::vector<int16_t>& in)
    {
        std::vector<float> out(in.size());
        for (size_t i = 0; i < in.size(); ++i) out[i] = static_cast<float>(in[i]) / 32768.0f;
        return out;
    }

    bool loadWav(const std::string& path, std::vector<float>& out, int targetRate, std::string* error)
    {
        ma_decoder_config cfg = ma_decoder_config_init(ma_format_f32, 1, static_cast<ma_uint32>(targetRate));
        ma_decoder dec;
        if (ma_decoder_init_file(path.c_str(), &cfg, &dec) != MA_SUCCESS)
        {
            if (error) *error = "No se pudo decodificar " + path;
            return false;
        }
        out.clear();
        float buf[4096];
        while (true)
        {
            ma_uint64 read = 0;
            ma_decoder_read_pcm_frames(&dec, buf, 4096, &read);
            if (read == 0) break;
            out.insert(out.end(), buf, buf + read);
        }
        ma_decoder_uninit(&dec);
        return !out.empty();
    }

    bool saveWav16(const std::string& path, const std::vector<float>& samples, int rate)
    {
        std::ofstream f(path, std::ios::binary);
        if (!f) return false;
        auto w32 = [&](uint32_t v) { f.write(reinterpret_cast<const char*>(&v), 4); };
        auto w16 = [&](uint16_t v) { f.write(reinterpret_cast<const char*>(&v), 2); };
        const uint32_t bytes = static_cast<uint32_t>(samples.size() * 2);
        f.write("RIFF", 4); w32(36 + bytes); f.write("WAVE", 4);
        f.write("fmt ", 4); w32(16); w16(1); w16(1); w32(static_cast<uint32_t>(rate));
        w32(static_cast<uint32_t>(rate * 2)); w16(2); w16(16);
        f.write("data", 4); w32(bytes);
        for (float s : samples)
        {
            const int16_t v = static_cast<int16_t>(std::lround(std::fmax(-1.0f, std::fmin(1.0f, s)) * 32767.0f));
            w16(static_cast<uint16_t>(v));
        }
        return true;
    }

    float rms(const std::vector<float>& s)
    {
        if (s.empty()) return 0.0f;
        double acc = 0.0;
        for (float v : s) acc += static_cast<double>(v) * v;
        return static_cast<float>(std::sqrt(acc / static_cast<double>(s.size())));
    }

    std::vector<float> addNoise(const std::vector<float>& clean, float snrDb, bool babble, uint32_t seed)
    {
        std::mt19937 rng(seed);
        std::normal_distribution<float> n(0.0f, 1.0f);
        std::vector<float> noise(clean.size());
        if (babble)
        {
            // Ruido "murmullo de aula": suma de ruido filtrado paso-banda 300-3400 Hz modulado en amplitud
            float lp1 = 0.0f, lp2 = 0.0f, env = 0.0f;
            for (size_t i = 0; i < noise.size(); ++i)
            {
                const float w = n(rng);
                lp1 += 0.25f * (w - lp1);           // paso-bajo ~ 700 Hz a 16 kHz
                lp2 += 0.02f * (lp1 - lp2);         // componente lenta (resta = paso-banda)
                env += 0.0005f * (std::fabs(n(rng)) - env);
                noise[i] = (lp1 - lp2) * (0.5f + env * 2.0f);
            }
        }
        else
        {
            for (auto& v : noise) v = n(rng);
        }
        const float sr = rms(clean), nr = rms(noise);
        if (nr <= 0.0f || sr <= 0.0f) return clean;
        const float gain = sr / (nr * std::pow(10.0f, snrDb / 20.0f));
        std::vector<float> out(clean.size());
        for (size_t i = 0; i < clean.size(); ++i) out[i] = clean[i] + noise[i] * gain;
        return out;
    }
}
