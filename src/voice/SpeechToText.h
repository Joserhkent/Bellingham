#pragma once

#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

struct whisper_context;

// Reconocimiento de voz local con whisper.cpp (sin red). Corre en un hilo propio;
// el hilo de render solo encola audio y recoge resultados.
class SpeechToText
{
public:
    struct Result
    {
        uint64_t id{0};
        std::string text;
        float confidence{0.0f};      // media geométrica de p(token) sobre tokens de texto
        float noSpeechProb{0.0f};
        float audioSec{0.0f};
        double processingMs{0.0};
        bool ok{false};
        bool cancelled{false};
        std::string error;
    };

    SpeechToText() = default;
    ~SpeechToText();

    bool load(const std::string& modelPath, int threads = 0);
    bool isLoaded() const { return m_ctx != nullptr; }
    std::string modelName() const { return m_modelName; }
    std::string lastError() const { return m_error; }

    // Vocabulario del dominio: nombres del equipo, ambientes y órdenes (sesga el decodificador)
    void setPrompt(const std::string& prompt);

    uint64_t submit(std::vector<float> samples16k);
    bool poll(Result& out);
    void cancel();               // aborta la decodificación en curso
    bool busy() const { return m_busy.load(); }
    void setFastEncoder(bool on) { m_fastEncoder = on; }

    // Uso síncrono (pruebas y evaluación offline)
    Result transcribe(const std::vector<float>& samples16k);

private:
    void workerLoop();

    whisper_context* m_ctx{nullptr};
    int m_threads{4};
    std::string m_modelName;
    std::string m_error;
    std::string m_prompt;
    bool m_fastEncoder{true};

    std::thread m_worker;
    std::mutex m_mutex;
    std::condition_variable m_cv;
    std::deque<std::pair<uint64_t, std::vector<float>>> m_jobs;
    std::deque<Result> m_results;
    std::atomic<bool> m_abort{false};
    std::atomic<bool> m_busy{false};
    bool m_quit{false};
    uint64_t m_nextId{1};
    std::mutex m_decodeMutex;
};
