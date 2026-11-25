#include "SpeechToText.h"

#ifdef __linux__
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif

#include <whisper.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <iostream>

namespace
{
    void quietLog(enum ggml_log_level level, const char* text, void*)
    {
        if (level >= GGML_LOG_LEVEL_WARN) std::cerr << "[whisper] " << text;
    }
}

SpeechToText::~SpeechToText()
{
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_quit = true;
        m_abort = true;
    }
    m_cv.notify_all();
    if (m_worker.joinable()) m_worker.join();
    if (m_ctx) whisper_free(m_ctx);
}

bool SpeechToText::load(const std::string& modelPath, int threads)
{
    if (!std::filesystem::exists(modelPath))
    {
        m_error = "No existe el modelo Whisper: " + modelPath + " (ver docs/VOZ.md para descargarlo)";
        std::cerr << "[STT] " << m_error << "\n";
        return false;
    }
    whisper_log_set(quietLog, nullptr);
    whisper_context_params cp = whisper_context_default_params();
    cp.use_gpu = false;   // iGPU AMD sin backend de cómputo: CPU con AVX2
    m_ctx = whisper_init_from_file_with_params(modelPath.c_str(), cp);
    if (!m_ctx)
    {
        m_error = "whisper.cpp no pudo cargar " + modelPath;
        return false;
    }
    const int hw = static_cast<int>(std::thread::hardware_concurrency());
    m_threads = threads > 0 ? threads : std::clamp(hw / 2, 2, 8);   // con prioridad baja: 4 hilos subían la latencia 37 % sin ganar fotogramas
    m_modelName = std::filesystem::path(modelPath).filename().string();
    m_worker = std::thread(&SpeechToText::workerLoop, this);
    std::cout << "[STT] Whisper listo: " << m_modelName << " (" << m_threads << " hilos)\n";
    return true;
}

void SpeechToText::setPrompt(const std::string& prompt)
{
    std::lock_guard<std::mutex> lock(m_decodeMutex);
    m_prompt = prompt;
}

uint64_t SpeechToText::submit(std::vector<float> samples16k)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    const uint64_t id = m_nextId++;
    m_jobs.emplace_back(id, std::move(samples16k));
    m_cv.notify_one();
    return id;
}

bool SpeechToText::poll(Result& out)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_results.empty()) return false;
    out = std::move(m_results.front());
    m_results.pop_front();
    return true;
}

void SpeechToText::cancel()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_jobs.clear();
    if (m_busy) m_abort = true;
}

void SpeechToText::workerLoop()
{
#ifdef __linux__
    // Prioridad menor que el render: los hilos que crea whisper la heredan
    setpriority(PRIO_PROCESS, static_cast<id_t>(syscall(SYS_gettid)), 10);
#endif
    while (true)
    {
        std::pair<uint64_t, std::vector<float>> job;
        {
            std::unique_lock<std::mutex> lock(m_mutex);
            m_cv.wait(lock, [&] { return m_quit || !m_jobs.empty(); });
            if (m_quit) return;
            job = std::move(m_jobs.front());
            m_jobs.pop_front();
            m_abort = false;
            m_busy = true;
        }
        Result r = transcribe(job.second);
        r.id = job.first;
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_busy = false;
            m_results.push_back(std::move(r));
        }
    }
}

SpeechToText::Result SpeechToText::transcribe(const std::vector<float>& samples)
{
    Result r;
    r.audioSec = static_cast<float>(samples.size()) / 16000.0f;
    if (!m_ctx)
    {
        r.error = "STT no disponible (modelo no cargado)";
        return r;
    }
    if (samples.size() < 16000 / 4)
    {
        r.error = "Audio demasiado corto";
        return r;
    }

    std::lock_guard<std::mutex> lock(m_decodeMutex);
    const auto t0 = std::chrono::steady_clock::now();

    // Whisper procesa ventanas de 30 s; se rellena hasta 1 s mínimo para estabilidad
    std::vector<float> pcm = samples;
    if (pcm.size() < 16000) pcm.resize(16000, 0.0f);

    whisper_full_params p = whisper_full_default_params(WHISPER_SAMPLING_GREEDY);
    p.n_threads = m_threads;
    p.language = "es";
    p.detect_language = false;
    p.translate = false;
    p.no_timestamps = true;
    p.single_segment = false;
    p.no_context = true;
    p.print_progress = false;
    p.print_realtime = false;
    p.print_special = false;
    p.print_timestamps = false;
    p.suppress_blank = true;
    p.suppress_nst = true;
    p.temperature = 0.0f;
    p.temperature_inc = 0.4f;        // como mucho 2 reintentos: con 0.2 el ruido disparaba hasta 5 decodificaciones; re-decodifica si la entropía es alta (habla ruidosa)
    p.no_speech_thold = 0.6f;
    p.greedy.best_of = 2;
    // El codificador procesa 30 s fijos (1500 posiciones). Para órdenes cortas se reduce el
    // contexto de audio en proporción a la duración real (+ margen): 3-5x más rápido en CPU.
    if (m_fastEncoder)
    {
        const int ctx = static_cast<int>(static_cast<double>(pcm.size()) / 16000.0 * 50.0) + 128;
        p.audio_ctx = std::min(1500, std::max(256, ctx));
    }
    p.initial_prompt = m_prompt.empty() ? nullptr : m_prompt.c_str();
    p.abort_callback = [](void* user) { return static_cast<std::atomic<bool>*>(user)->load(); };
    p.abort_callback_user_data = &m_abort;

    const int rc = whisper_full(m_ctx, p, pcm.data(), static_cast<int>(pcm.size()));
    r.processingMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    if (m_abort)
    {
        r.cancelled = true;
        r.error = "Transcripcion cancelada";
        return r;
    }
    if (rc != 0)
    {
        r.error = "whisper_full fallo (codigo " + std::to_string(rc) + ")";
        return r;
    }

    const whisper_token eot = whisper_token_eot(m_ctx);
    double logSum = 0.0;
    int nTok = 0;
    float noSpeech = 0.0f;
    const int nSeg = whisper_full_n_segments(m_ctx);
    for (int s = 0; s < nSeg; ++s)
    {
        r.text += whisper_full_get_segment_text(m_ctx, s);
        noSpeech = std::max(noSpeech, whisper_full_get_segment_no_speech_prob(m_ctx, s));
        const int nt = whisper_full_n_tokens(m_ctx, s);
        for (int t = 0; t < nt; ++t)
        {
            const whisper_token_data td = whisper_full_get_token_data(m_ctx, s, t);
            if (td.id >= eot) continue;   // tokens especiales y marcas de tiempo
            logSum += std::log(std::max(td.p, 1e-6f));
            nTok++;
        }
    }
    // Recortar espacios
    const auto b = r.text.find_first_not_of(" \t\n");
    const auto e = r.text.find_last_not_of(" \t\n");
    r.text = (b == std::string::npos) ? "" : r.text.substr(b, e - b + 1);
    r.noSpeechProb = noSpeech;
    r.confidence = nTok > 0 ? static_cast<float>(std::exp(logSum / nTok)) : 0.0f;

    // Alucinaciones típicas de Whisper sobre silencio o ruido
    static const char* kHallucinations[] = { "subtítulos", "subtitulos", "gracias por ver", "amara.org",
                                             "suscríbete", "suscribete", "¡gracias!", "música" };
    std::string lower = r.text;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    bool hallucination = false;
    for (const char* h : kHallucinations)
        if (lower.find(h) != std::string::npos) hallucination = true;
    if (r.text.empty() || hallucination || (noSpeech > 0.8f && r.confidence < 0.5f))
    {
        r.error = r.text.empty() ? "No se detecto habla" : "Transcripcion descartada (silencio o ruido)";
        r.text.clear();
        return r;
    }
    r.ok = true;
    return r;
}
