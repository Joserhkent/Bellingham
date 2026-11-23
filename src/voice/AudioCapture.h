#pragma once

#include <atomic>
#include <chrono>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

// Captura de micrófono a 16 kHz mono (formato nativo de Whisper) con detección de turno por energía.
// Modos: pulsar-para-hablar (el usuario delimita el turno) y manos libres (VAD adaptativo).
class AudioCapture
{
public:
    enum class Mode { PushToTalk, HandsFree };
    enum class State { Stopped, Listening, Speaking };

    struct Utterance
    {
        std::vector<float> samples;          // 16 kHz mono, incluye 300 ms de pre-roll
        float durationSec{0.0f};
        float peakRms{0.0f};
        float noiseFloor{0.0f};
        float snrDb{0.0f};
        std::chrono::steady_clock::time_point endOfSpeech;  // marca para medir latencia fin-de-habla -> acción
        bool truncated{false};                // alcanzó la duración máxima
    };

    struct Config
    {
        int sampleRate{16000};
        float frameMs{20.0f};
        float startThresholdFactor{3.2f};    // umbral = max(minAbs, ruido * factor)
        float minAbsThreshold{0.008f};
        float endSilenceMs{750.0f};          // silencio que cierra el turno en manos libres
        float minSpeechMs{280.0f};           // turnos más cortos se descartan (golpes, clics)
        float maxUtteranceSec{15.0f};
        float preRollMs{300.0f};
    };

    AudioCapture();
    ~AudioCapture();

    bool start(int deviceIndex = -1);
    void stop();
    bool isRunning() const { return m_running; }

    static std::vector<std::string> listDevices();
    std::string deviceName() const { return m_deviceName; }
    std::string lastError() const { return m_error; }

    void setMode(Mode m) { m_mode = m; }
    Mode mode() const { return m_mode; }
    void setEnabled(bool enabled);     // privacidad: sin consentimiento no se procesa audio
    bool enabled() const { return m_enabled; }

    // Pulsar-para-hablar
    void beginTurn();
    void endTurn();
    // Descarta el turno en curso (tecla Esc / comando "cancelar")
    void cancelTurn();

    bool popUtterance(Utterance& out);
    State state() const { return m_state.load(); }
    float level() const { return m_level.load(); }        // RMS del último bloque
    float noiseFloor() const { return m_noise.load(); }
    float threshold() const;
    int discardedShort() const { return m_discardedShort.load(); }

    // Inyección de audio (pruebas automatizadas / voice_eval): mismo camino que el micrófono
    void feed(const float* samples, size_t count);

    Config config;

private:
    void processFrame(const float* frame, size_t n);
    void closeTurn(bool truncated);
    static void dataCallback(void* device, void* output, const void* input, unsigned int frameCount);

    struct Impl;
    std::unique_ptr<Impl> m_impl;

    std::atomic<bool> m_running{false};
    std::atomic<bool> m_enabled{true};
    std::atomic<State> m_state{State::Stopped};
    std::atomic<float> m_level{0.0f};
    std::atomic<float> m_noise{0.004f};
    std::atomic<int> m_discardedShort{0};
    Mode m_mode{Mode::PushToTalk};
    std::string m_deviceName;
    std::string m_error;

    std::mutex m_mutex;
    std::vector<float> m_pending;           // muestras aún no agrupadas en un bloque
    std::deque<float> m_preRoll;
    std::vector<float> m_turn;
    bool m_pttHeld{false};
    float m_speechMs{0.0f};
    float m_silenceMs{0.0f};
    int m_loudFrames{0};
    float m_peak{0.0f};
    std::deque<Utterance> m_ready;
};
