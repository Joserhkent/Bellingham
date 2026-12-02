#pragma once

#include "Visemes.h"

#include <atomic>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

// Síntesis de voz en español con libespeak-ng en proceso (sin std::system ni shell).
// Se sintetiza a memoria con eventos de fonema y se reproduce con miniaudio; el reloj de
// reproducción del dispositivo gobierna los visemas, de modo que labios y audio comparten base de tiempo.
class TextToSpeech
{
public:
    struct VoiceProfile
    {
        std::string voice{"es-419"};  // nombre de voz espeak-ng (o "mb-es2" si mbrola está instalado)
        int rate{165};                 // palabras por minuto
        int pitch{45};                 // 0-100
        int range{55};
    };

    struct Utterance
    {
        uint64_t id{0};
        std::string text;
        std::string speaker;           // clave del integrante que habla
        std::vector<int16_t> pcm;
        std::vector<PhonemeEvent> phonemes;
        double durationMs{0.0};
        double synthMs{0.0};
    };

    TextToSpeech();
    ~TextToSpeech();

    bool init();
    bool isReady() const { return m_ready; }
    bool audioOutputAvailable() const { return m_outputOk; }
    std::string lastError() const { return m_error; }
    int sampleRate() const { return m_sampleRate; }

    void setProfile(const std::string& speaker, const VoiceProfile& p);
    void speak(const std::string& text, const std::string& speaker);
    void cancel();                     // corta la reproducción y vacía la cola
    void setMuted(bool m) { m_muted = m; }
    bool muted() const { return m_muted; }

    bool isSpeaking() const { return m_playing.load(); }
    std::string currentSpeaker() const;
    std::string currentText() const;
    // Tiempo de reproducción en ms del enunciado activo (según el cursor del dispositivo)
    double playbackMs() const;
    // Latencia estimada de salida del dispositivo (búfer de periodo); se suma al desfase de visemas
    double outputLatencyMs() const { return m_outputLatencyMs; }
    std::vector<PhonemeEvent> currentPhonemes() const;
    uint64_t currentId() const;            // 0 si no hay locución
    double currentDurationMs() const;
    bool writeCurrentWav(const std::string& path) const;

    // Síntesis síncrona sin reproducir (pruebas, generación de audio para evaluación)
    bool synthesize(const std::string& text, const VoiceProfile& p, Utterance& out);
    static bool writeWav(const std::string& path, const std::vector<int16_t>& pcm, int sampleRate);

private:
    void workerLoop();
    void startPlayback(std::shared_ptr<Utterance> u);
    static void playbackCallback(void* device, void* output, const void* input, unsigned int frames);

    struct Impl;
    std::unique_ptr<Impl> m_impl;

    std::atomic<bool> m_ready{false};
    bool m_outputOk{false};
    std::string m_error;
    int m_sampleRate{22050};
    double m_outputLatencyMs{0.0};
    std::atomic<bool> m_muted{false};

    std::thread m_worker;
    std::mutex m_mutex;
    std::condition_variable m_cv;
    std::deque<std::pair<std::string, std::string>> m_queue;   // (texto, hablante)
    bool m_quit{false};
    uint64_t m_nextId{1};
    std::vector<std::pair<std::string, VoiceProfile>> m_profiles;

    mutable std::mutex m_playMutex;
    std::shared_ptr<Utterance> m_current;
    std::atomic<size_t> m_cursor{0};
    std::atomic<bool> m_playing{false};
};
