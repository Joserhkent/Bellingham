#include "TextToSpeech.h"
#include "miniaudio.h"

#include <espeak-ng/speak_lib.h>

#include <chrono>
#include <cstring>
#include <fstream>
#include <iostream>

struct TextToSpeech::Impl
{
    ma_device device{};
    bool deviceReady{false};
    std::mutex espeakMutex;   // libespeak-ng no es reentrante
};

namespace
{
    int synthCallback(short* wav, int numSamples, espeak_EVENT* events)
    {
        if (!events) return 0;
        auto* u = static_cast<TextToSpeech::Utterance*>(events->user_data);
        if (!u) return 0;
        if (wav && numSamples > 0) u->pcm.insert(u->pcm.end(), wav, wav + numSamples);
        for (espeak_EVENT* e = events; e->type != espeakEVENT_LIST_TERMINATED; ++e)
        {
            if (e->type == espeakEVENT_PHONEME)
            {
                char name[9] = {0};
                std::memcpy(name, e->id.string, 8);
                u->phonemes.push_back({ static_cast<double>(e->audio_position), name, Viseme::Rest });
            }
        }
        return 0;
    }
}

TextToSpeech::TextToSpeech() : m_impl(std::make_unique<Impl>()) {}

TextToSpeech::~TextToSpeech()
{
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_quit = true;
    }
    m_cv.notify_all();
    if (m_worker.joinable()) m_worker.join();
    if (m_impl->deviceReady) ma_device_uninit(&m_impl->device);
    if (m_ready) espeak_Terminate();
}

bool TextToSpeech::init()
{
#ifdef GRAFIK_ESPEAK_PROPIO
    const char* dataDir = "external";   // contiene espeak-ng-data/ (relativo a la raíz del proyecto)
#else
    const char* dataDir = nullptr;      // datos instalados por el sistema
#endif
    const int sr = espeak_Initialize(AUDIO_OUTPUT_SYNCHRONOUS, 200, dataDir, espeakINITIALIZE_PHONEME_EVENTS);
    if (sr <= 0)
    {
        m_error = "libespeak-ng no pudo inicializarse (¿falta espeak-ng-data?)";
        std::cerr << "[TTS] " << m_error << "\n";
        return false;
    }
    m_sampleRate = sr;
    espeak_SetSynthCallback(synthCallback);
    if (espeak_SetVoiceByName("es-419") != EE_OK) espeak_SetVoiceByName("es");
    m_ready = true;

    ma_device_config cfg = ma_device_config_init(ma_device_type_playback);
    cfg.playback.format = ma_format_s16;
    cfg.playback.channels = 1;
    cfg.sampleRate = static_cast<ma_uint32>(m_sampleRate);
    cfg.periodSizeInMilliseconds = 20;
    cfg.dataCallback = [](ma_device* d, void* o, const void* i, ma_uint32 n) { playbackCallback(d, o, i, n); };
    cfg.pUserData = this;
    if (ma_device_init(nullptr, &cfg, &m_impl->device) == MA_SUCCESS && ma_device_start(&m_impl->device) == MA_SUCCESS)
    {
        m_impl->deviceReady = true;
        m_outputOk = true;
        const auto& pb = m_impl->device.playback;
        m_outputLatencyMs = 1000.0 * static_cast<double>(pb.internalPeriodSizeInFrames * pb.internalPeriods) /
                            static_cast<double>(pb.internalSampleRate ? pb.internalSampleRate : m_sampleRate);
    }
    else
    {
        // Continuidad: sin salida de audio se sigue mostrando el texto y animando visemas con reloj de pared
        m_error = "Sin dispositivo de salida de audio: la respuesta solo se mostrara en pantalla";
        std::cerr << "[TTS] " << m_error << "\n";
    }
    m_worker = std::thread(&TextToSpeech::workerLoop, this);
    std::cout << "[TTS] espeak-ng listo a " << m_sampleRate << " Hz, latencia de salida ~" << m_outputLatencyMs << " ms\n";
    return true;
}

void TextToSpeech::setProfile(const std::string& speaker, const VoiceProfile& p)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    for (auto& kv : m_profiles)
        if (kv.first == speaker) { kv.second = p; return; }
    m_profiles.emplace_back(speaker, p);
}

void TextToSpeech::speak(const std::string& text, const std::string& speaker)
{
    if (!m_ready || text.empty()) return;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_queue.emplace_back(text, speaker);
    }
    m_cv.notify_one();
}

void TextToSpeech::cancel()
{
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_queue.clear();
    }
    std::lock_guard<std::mutex> lock(m_playMutex);
    m_current.reset();
    m_cursor = 0;
    m_playing = false;
}

std::string TextToSpeech::currentSpeaker() const
{
    std::lock_guard<std::mutex> lock(m_playMutex);
    return m_current ? m_current->speaker : std::string();
}

std::string TextToSpeech::currentText() const
{
    std::lock_guard<std::mutex> lock(m_playMutex);
    return m_current ? m_current->text : std::string();
}

uint64_t TextToSpeech::currentId() const
{
    std::lock_guard<std::mutex> lk(m_playMutex);
    return m_current ? m_current->id : 0;
}

double TextToSpeech::currentDurationMs() const
{
    std::lock_guard<std::mutex> lk(m_playMutex);
    return m_current ? m_current->durationMs : 0.0;
}

std::vector<PhonemeEvent> TextToSpeech::currentPhonemes() const
{
    std::lock_guard<std::mutex> lock(m_playMutex);
    return m_current ? m_current->phonemes : std::vector<PhonemeEvent>{};
}

double TextToSpeech::playbackMs() const
{
    return 1000.0 * static_cast<double>(m_cursor.load()) / static_cast<double>(m_sampleRate);
}

void TextToSpeech::playbackCallback(void* devicePtr, void* output, const void*, unsigned int frames)
{
    auto* device = static_cast<ma_device*>(devicePtr);
    auto* self = static_cast<TextToSpeech*>(device->pUserData);
    auto* out = static_cast<int16_t*>(output);
    std::memset(out, 0, frames * sizeof(int16_t));
    if (!self) return;
    std::lock_guard<std::mutex> lock(self->m_playMutex);
    if (!self->m_current) return;
    const auto& pcm = self->m_current->pcm;
    size_t cur = self->m_cursor.load();
    const size_t n = std::min<size_t>(frames, pcm.size() > cur ? pcm.size() - cur : 0);
    if (!self->m_muted && n > 0) std::memcpy(out, pcm.data() + cur, n * sizeof(int16_t));
    cur += frames;
    self->m_cursor = cur;
    if (cur >= pcm.size()) self->m_playing = false;
}

void TextToSpeech::startPlayback(std::shared_ptr<Utterance> u)
{
    std::lock_guard<std::mutex> lock(m_playMutex);
    m_current = std::move(u);
    m_cursor = 0;
    m_playing = true;
}

bool TextToSpeech::synthesize(const std::string& text, const VoiceProfile& p, Utterance& out)
{
    if (!m_ready) return false;
    std::lock_guard<std::mutex> lock(m_impl->espeakMutex);
    const auto t0 = std::chrono::steady_clock::now();
    if (espeak_SetVoiceByName(p.voice.c_str()) != EE_OK && espeak_SetVoiceByName("es-419") != EE_OK)
        espeak_SetVoiceByName("es");
    espeak_SetParameter(espeakRATE, p.rate, 0);
    espeak_SetParameter(espeakPITCH, p.pitch, 0);
    espeak_SetParameter(espeakRANGE, p.range, 0);
    out.text = text;
    out.pcm.clear();
    out.phonemes.clear();
    const espeak_ERROR err = espeak_Synth(text.c_str(), text.size() + 1, 0, POS_CHARACTER, 0,
                                          espeakCHARS_UTF8 | espeakENDPAUSE, nullptr, &out);
    if (err != EE_OK) return false;
    espeak_Synchronize();
    out.durationMs = 1000.0 * static_cast<double>(out.pcm.size()) / static_cast<double>(m_sampleRate);
    out.synthMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    return !out.pcm.empty();
}

void TextToSpeech::workerLoop()
{
    while (true)
    {
        std::pair<std::string, std::string> job;
        {
            std::unique_lock<std::mutex> lock(m_mutex);
            m_cv.wait(lock, [&] { return m_quit || !m_queue.empty(); });
            if (m_quit) return;
            job = std::move(m_queue.front());
            m_queue.pop_front();
        }
        VoiceProfile prof;
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            for (const auto& kv : m_profiles)
                if (kv.first == job.second) prof = kv.second;
        }
        auto u = std::make_shared<Utterance>();
        u->speaker = job.second;
        if (!synthesize(job.first, prof, *u))
        {
            std::cerr << "[TTS] Fallo la sintesis de: " << job.first << "\n";
            continue;
        }
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            u->id = m_nextId++;
        }
        // Espera a que termine el enunciado anterior (cola FIFO), salvo cancelación
        while (m_playing.load())
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            std::lock_guard<std::mutex> lock(m_mutex);
            if (m_quit) return;
        }
        if (!m_outputOk)
        {
            // Sin dispositivo: avanzar el cursor con reloj de pared para que visemas y subtítulos sigan funcionando
            startPlayback(u);
            const auto t0 = std::chrono::steady_clock::now();
            while (true)
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
                const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
                {
                    std::lock_guard<std::mutex> lock(m_playMutex);
                    if (!m_current || m_current.get() != u.get()) break;
                    m_cursor = static_cast<size_t>(ms * m_sampleRate / 1000.0);
                    if (ms >= u->durationMs) { m_playing = false; break; }
                }
            }
            continue;
        }
        startPlayback(u);
    }
}

bool TextToSpeech::writeWav(const std::string& path, const std::vector<int16_t>& pcm, int sampleRate)
{
    std::ofstream f(path, std::ios::binary);
    if (!f) return false;
    auto w32 = [&](uint32_t v) { f.write(reinterpret_cast<const char*>(&v), 4); };
    auto w16 = [&](uint16_t v) { f.write(reinterpret_cast<const char*>(&v), 2); };
    const uint32_t dataBytes = static_cast<uint32_t>(pcm.size() * 2);
    f.write("RIFF", 4); w32(36 + dataBytes); f.write("WAVE", 4);
    f.write("fmt ", 4); w32(16); w16(1); w16(1); w32(static_cast<uint32_t>(sampleRate));
    w32(static_cast<uint32_t>(sampleRate * 2)); w16(2); w16(16);
    f.write("data", 4); w32(dataBytes);
    f.write(reinterpret_cast<const char*>(pcm.data()), dataBytes);
    return true;
}
