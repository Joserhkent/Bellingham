#include "AudioCapture.h"
#include "miniaudio.h"

#include <algorithm>
#include <cmath>
#include <iostream>

struct AudioCapture::Impl
{
    ma_context context{};
    ma_device device{};
    bool contextReady{false};
    bool deviceReady{false};
};

AudioCapture::AudioCapture() : m_impl(std::make_unique<Impl>()) {}

AudioCapture::~AudioCapture() { stop(); }

std::vector<std::string> AudioCapture::listDevices()
{
    std::vector<std::string> names;
    ma_context ctx;
    if (ma_context_init(nullptr, 0, nullptr, &ctx) != MA_SUCCESS) return names;
    ma_device_info* playback = nullptr;
    ma_device_info* capture = nullptr;
    ma_uint32 nPlay = 0, nCap = 0;
    if (ma_context_get_devices(&ctx, &playback, &nPlay, &capture, &nCap) == MA_SUCCESS)
    {
        for (ma_uint32 i = 0; i < nCap; ++i) names.emplace_back(capture[i].name);
    }
    ma_context_uninit(&ctx);
    return names;
}

void AudioCapture::dataCallback(void* devicePtr, void* /*output*/, const void* input, unsigned int frameCount)
{
    auto* device = static_cast<ma_device*>(devicePtr);
    auto* self = static_cast<AudioCapture*>(device->pUserData);
    if (self && input) self->feed(static_cast<const float*>(input), frameCount);
}

bool AudioCapture::start(int deviceIndex)
{
    if (m_running) return true;
    m_error.clear();
    if (!m_impl->contextReady)
    {
        if (ma_context_init(nullptr, 0, nullptr, &m_impl->context) != MA_SUCCESS)
        {
            m_error = "No se pudo inicializar el backend de audio";
            return false;
        }
        m_impl->contextReady = true;
    }

    ma_device_config cfg = ma_device_config_init(ma_device_type_capture);
    cfg.capture.format = ma_format_f32;
    cfg.capture.channels = 1;
    cfg.sampleRate = static_cast<ma_uint32>(config.sampleRate);
    cfg.periodSizeInMilliseconds = 20;
    cfg.dataCallback = [](ma_device* d, void* o, const void* i, ma_uint32 n) { dataCallback(d, o, i, n); };
    cfg.pUserData = this;

    ma_device_info* playback = nullptr;
    ma_device_info* capture = nullptr;
    ma_uint32 nPlay = 0, nCap = 0;
    if (deviceIndex >= 0 &&
        ma_context_get_devices(&m_impl->context, &playback, &nPlay, &capture, &nCap) == MA_SUCCESS &&
        deviceIndex < static_cast<int>(nCap))
    {
        cfg.capture.pDeviceID = &capture[deviceIndex].id;
    }

    if (ma_device_init(&m_impl->context, &cfg, &m_impl->device) != MA_SUCCESS)
    {
        m_error = "No se pudo abrir el microfono (¿hay un dispositivo de captura?)";
        return false;
    }
    m_impl->deviceReady = true;
    char name[256] = {0};
    ma_device_get_name(&m_impl->device, ma_device_type_capture, name, sizeof(name), nullptr);
    m_deviceName = name;

    if (ma_device_start(&m_impl->device) != MA_SUCCESS)
    {
        m_error = "No se pudo iniciar la captura";
        ma_device_uninit(&m_impl->device);
        m_impl->deviceReady = false;
        return false;
    }
    m_running = true;
    m_state = State::Listening;
    std::cout << "[Audio] Captura activa en '" << m_deviceName << "' a " << config.sampleRate << " Hz\n";
    return true;
}

void AudioCapture::stop()
{
    if (m_impl->deviceReady)
    {
        ma_device_uninit(&m_impl->device);
        m_impl->deviceReady = false;
    }
    if (m_impl->contextReady)
    {
        ma_context_uninit(&m_impl->context);
        m_impl->contextReady = false;
    }
    m_running = false;
    m_state = State::Stopped;
}

void AudioCapture::setEnabled(bool enabled)
{
    m_enabled = enabled;
    if (!enabled) cancelTurn();
}

float AudioCapture::threshold() const
{
    return std::max(config.minAbsThreshold, m_noise.load() * config.startThresholdFactor);
}

void AudioCapture::beginTurn()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_enabled) return;
    m_pttHeld = true;
    m_turn.assign(m_preRoll.begin(), m_preRoll.end());
    m_speechMs = 0.0f;
    m_silenceMs = 0.0f;
    m_peak = 0.0f;
    m_state = State::Speaking;
}

void AudioCapture::endTurn()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_pttHeld) return;
    m_pttHeld = false;
    closeTurn(false);
}

void AudioCapture::cancelTurn()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_pttHeld = false;
    m_turn.clear();
    m_speechMs = m_silenceMs = 0.0f;
    m_loudFrames = 0;
    if (m_state != State::Stopped) m_state = State::Listening;
}

bool AudioCapture::popUtterance(Utterance& out)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_ready.empty()) return false;
    out = std::move(m_ready.front());
    m_ready.pop_front();
    return true;
}

void AudioCapture::feed(const float* samples, size_t count)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_enabled) return;
    if (m_state == State::Stopped) m_state = State::Listening;   // audio inyectado sin dispositivo
    const size_t frameLen = static_cast<size_t>(config.sampleRate * config.frameMs / 1000.0f);
    m_pending.insert(m_pending.end(), samples, samples + count);
    size_t offset = 0;
    while (m_pending.size() - offset >= frameLen)
    {
        processFrame(m_pending.data() + offset, frameLen);
        offset += frameLen;
    }
    m_pending.erase(m_pending.begin(), m_pending.begin() + static_cast<long>(offset));
}

void AudioCapture::processFrame(const float* frame, size_t n)
{
    double acc = 0.0;
    for (size_t i = 0; i < n; ++i) acc += static_cast<double>(frame[i]) * frame[i];
    const float rms = static_cast<float>(std::sqrt(acc / static_cast<double>(n)));
    m_level = rms;
    const float thr = threshold();
    const bool loud = rms > thr;

    // Pre-roll: conserva los últimos ms para no cortar el ataque de la primera sílaba
    const size_t preRollLen = static_cast<size_t>(config.sampleRate * config.preRollMs / 1000.0f);

    if (m_state == State::Speaking)
    {
        m_turn.insert(m_turn.end(), frame, frame + n);
        m_peak = std::max(m_peak, rms);
        if (loud) { m_speechMs += config.frameMs; m_silenceMs = 0.0f; }
        else m_silenceMs += config.frameMs;

        const float durSec = static_cast<float>(m_turn.size()) / static_cast<float>(config.sampleRate);
        if (durSec >= config.maxUtteranceSec)
        {
            m_pttHeld = false;
            closeTurn(true);
        }
        else if (m_mode == Mode::HandsFree && !m_pttHeld && m_silenceMs >= config.endSilenceMs)
        {
            closeTurn(false);
        }
        return;
    }

    // Escuchando: actualizar el piso de ruido solo con bloques silenciosos (seguimiento asimétrico)
    if (!loud)
    {
        const float a = rms < m_noise ? 0.90f : 0.995f;
        m_noise = std::clamp(a * m_noise + (1.0f - a) * rms, 0.0005f, 0.2f);
    }

    for (size_t i = 0; i < n; ++i) m_preRoll.push_back(frame[i]);
    while (m_preRoll.size() > preRollLen) m_preRoll.pop_front();

    if (m_mode == Mode::HandsFree && m_state == State::Listening)
    {
        m_loudFrames = loud ? m_loudFrames + 1 : 0;
        if (m_loudFrames >= 3)  // 60 ms sostenidos sobre el umbral inician el turno
        {
            m_turn.assign(m_preRoll.begin(), m_preRoll.end());
            m_speechMs = 3 * config.frameMs;
            m_silenceMs = 0.0f;
            m_peak = rms;
            m_loudFrames = 0;
            m_state = State::Speaking;
        }
    }
}

void AudioCapture::closeTurn(bool truncated)
{
    m_state = State::Listening;
    m_loudFrames = 0;
    if (m_turn.empty()) return;
    if (m_speechMs < config.minSpeechMs)
    {
        m_discardedShort++;
        m_turn.clear();
        return;
    }
    Utterance u;
    // Recorta el silencio de cola (deja 150 ms) para no hacer trabajar a Whisper en vano
    const size_t keepTail = static_cast<size_t>(config.sampleRate * 0.15f);
    const size_t silentTail = static_cast<size_t>(m_silenceMs / 1000.0f * config.sampleRate);
    if (silentTail > keepTail && silentTail < m_turn.size()) m_turn.resize(m_turn.size() - (silentTail - keepTail));
    u.samples = std::move(m_turn);
    u.durationSec = static_cast<float>(u.samples.size()) / static_cast<float>(config.sampleRate);
    u.peakRms = m_peak;
    u.noiseFloor = m_noise;
    u.snrDb = 20.0f * std::log10(std::max(m_peak, 1e-6f) / std::max(m_noise.load(), 1e-6f));
    // El fin del habla ocurrió hace m_silenceMs (manos libres) o ahora (pulsar-para-hablar)
    u.endOfSpeech = std::chrono::steady_clock::now() -
                    std::chrono::milliseconds(static_cast<int>(m_mode == Mode::HandsFree ? m_silenceMs : 0.0f));
    u.truncated = truncated;
    m_turn.clear();
    m_ready.push_back(std::move(u));
}
