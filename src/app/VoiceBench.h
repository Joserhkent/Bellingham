#pragma once

#include "../voice/AudioUtil.h"
#include "../voice/VoicePipeline.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

// Medición reproducible del costo de la voz sobre los fotogramas: ./build/grafiK --bench-voz salida.csv
// Fases con la misma escena y cámara: reposo, habla con labios (dos integrantes), transcripción Whisper y reposo final.
class VoiceBench
{
public:
    bool active{false};
    std::string path;

    // Una vez por fotograma, con la duración real del fotograma anterior (ms). Devuelve true al terminar.
    // Las condiciones se alternan en ventanas de 2 s (los cambios de carga o de frecuencia afectan a todas por igual).
    bool step(double frameMs, VoicePipeline& voice)
    {
        static const char* kNames[] = { "reposo", "habla_joserh", "reposo_2", "habla_joaquin", "reposo_3", "whisper" };
        constexpr int kStates = 6, kCycles = 8;
        constexpr double kWarmup = 5000.0, kWindow = 2000.0, kSkip = 400.0;   // se descarta el transitorio de cada ventana
        if (!m_started)
        {
            if ((m_elapsed += std::min(frameMs, 100.0)) < kWarmup) return false;
            TextToSpeech::Utterance u;
            if (voice.tts().synthesize("Joserh, dirigete al laboratorio A y dime tu posicion actual", {}, u))
                m_samples = audio::resample(audio::int16ToFloat(u.pcm), voice.tts().sampleRate(), 16000);
            m_started = true;
            m_elapsed = 0.0;
            m_ms.assign(kStates, {});
            return false;
        }
        const int state = m_window % kStates;
        if (m_first)
        {
            m_first = false;
            if (state == 1 || state == 3)
                voice.tts().speak("Esta es una locucion de prueba para medir el costo de la animacion facial mientras se habla.",
                                  state == 1 ? "joserh" : "joaquin");
            if (state == 5 && !m_samples.empty()) voice.stt().submit(m_samples);   // su resultado no pertenece a ningún turno
        }
        m_elapsed += frameMs;
        if (m_elapsed > kSkip) m_ms[state].push_back(frameMs);
        if (m_elapsed < kWindow) return false;
        voice.tts().cancel();
        voice.stt().cancel();
        m_elapsed = 0.0;
        m_first = true;
        if (++m_window < kStates * kCycles) return false;

        std::ofstream f(path);
        f << "condicion,fotogramas,media_ms,p95_ms,max_ms,fps\n";
        for (int k = 0; k < kStates; ++k)
        {
            auto& v = m_ms[k];
            if (v.empty()) continue;
            std::sort(v.begin(), v.end());
            double sum = 0.0;
            for (double x : v) sum += x;
            const double mean = sum / v.size(), p95 = v[(v.size() - 1) * 95 / 100];
            f << kNames[k] << ',' << v.size() << ',' << mean << ',' << p95 << ',' << v.back() << ',' << 1000.0 / mean << '\n';
            std::printf("[BenchVoz] %-14s n=%zu media=%.2f ms p95=%.2f ms max=%.2f ms\n", kNames[k], v.size(), mean, p95, v.back());
        }
        return true;
    }

private:
    bool m_started{false}, m_first{true};
    int m_window{0};
    double m_elapsed{0.0};
    std::vector<std::vector<double>> m_ms;
    std::vector<float> m_samples;
};
