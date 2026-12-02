#include <string_view>
#include "VoicePipeline.h"

#include <cstdio>
#include "AudioUtil.h"
#include "CommandTarget.h"

#include <filesystem>
#include <iostream>

namespace
{
    double msSince(std::chrono::steady_clock::time_point t)
    {
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count();
    }
}

VoicePipeline::VoicePipeline(VoiceContext& ctx, CommandTarget& exec)
    : m_ctx(ctx), m_exec(exec), m_llm(ctx), m_rules(ctx), m_validator(ctx)
{
}

VoicePipeline::~VoicePipeline()
{
    m_llm.cancel();
    m_stt.cancel();
    if (m_captureStart.valid()) m_captureStart.wait();
    m_capture.stop();
    if (m_pending.valid()) m_pending.wait();
}

void VoicePipeline::init()
{
    if (!m_log.open(settings.logDir)) std::cerr << "[Voz] No se pudo abrir el registro en " << settings.logDir << "\n";

    // Cada componente puede fallar de forma independiente: el sistema sigue con lo disponible
    if (std::filesystem::exists(settings.modelPath) && m_stt.load(settings.modelPath))
    {
        m_stt.setPrompt(m_ctx.whisperPrompt());
    }
    else
    {
        // Respaldo: modelo base si el small no está descargado
        const std::string alt = "models/whisper/ggml-base-q5_1.bin";
        if (std::filesystem::exists(alt) && m_stt.load(alt)) m_stt.setPrompt(m_ctx.whisperPrompt());
        else std::cerr << "[Voz] Whisper no disponible (" << m_stt.lastError() << "): solo entrada escrita\n";
    }
    if (!m_tts.init()) std::cerr << "[Voz] TTS no disponible (" << m_tts.lastError() << "): respuestas solo en texto\n";

    // Perfiles de voz por integrante (tono y velocidad distintos para distinguir quién responde)
    m_tts.setProfile("joserh", { "es-419", 139, 42, 55 });
    m_tts.setProfile("jean", { "es-419", 145, 50, 60 });
    m_tts.setProfile("joaquin", { "es-419", 136, 36, 50 });
    m_tts.setProfile("alex", { "es-419", 147, 55, 60 });
    m_tts.setProfile("arnold", { "es-419", 140, 40, 45 });
    m_tts.setProfile("sistema", { "es-419", 143, 50, 40 });

    m_capture.setEnabled(false);   // hasta que el usuario dé su consentimiento
    m_status = "listo";
}

void VoicePipeline::setConsent(bool c)
{
    settings.consent = c;
    if (m_captureStart.valid()) m_captureStart.wait();   // solo si se cambia de opinión mientras se abre
    m_capture.setEnabled(c);
    if (c && !m_capture.isRunning())
    {
        m_status = "abriendo microfono";
        m_captureStart = std::async(std::launch::async, [this]() { return m_capture.start(); });
    }
    if (!c)
    {
        m_capture.cancelTurn();
        m_capture.stop();
        m_status = "microfono desactivado";
    }
}

void VoicePipeline::pushToTalk(bool down)
{
    if (!settings.consent) return;
    if (down)
    {
        if (settings.bargeIn && m_tts.isSpeaking()) m_tts.cancel();   // interrumpir al asistente
        if (!m_capture.isRunning()) { m_status = "el microfono aun se esta abriendo"; return; }
        m_capture.beginTurn();
    }
    else
    {
        m_capture.endTurn();
    }
}

void VoicePipeline::cancel()
{
    m_capture.cancelTurn();
    m_stt.cancel();
    m_llm.cancel();
    m_tts.cancel();
    m_sttJob = 0;
    m_pendingText = false;
    m_discardPending = m_interpreting;
    m_stage = Stage::Idle;
    m_status = "cancelado";
}

void VoicePipeline::repeat()
{
    if (m_lastResponse.empty()) say("Todavia no hay ninguna respuesta que repetir.", "sistema");
    else say(m_lastResponse, m_lastSpeaker.empty() ? "sistema" : m_lastSpeaker);
}

bool VoicePipeline::deleteRecordings()
{
    std::error_code ec;
    const auto dir = std::filesystem::path(settings.logDir) / "audio";
    std::filesystem::remove_all(dir, ec);
    m_recordingIndex = 0;
    return !ec;
}

bool VoicePipeline::deleteAllVoiceData()
{
    cancel();
    const bool a = deleteRecordings();
    const bool b = m_log.eraseAll();
    m_lastTranscript.clear();
    m_lastResponse.clear();
    return a && b;
}

void VoicePipeline::submitText(const std::string& text)
{
    if (text.empty()) return;
    Turn t;
    t.origin = "texto";
    t.transcript = text;
    t.sttConfidence = 1.0f;
    m_pendingText = true;
    m_textTurn = t;
}

void VoicePipeline::say(const std::string& text, const std::string& speaker)
{
    m_lastResponse = text;
    m_lastSpeaker = speaker;
    if (m_tts.isReady()) m_tts.speak(text, speaker);
}

void VoicePipeline::logRejected(const std::string& code, const std::string& response, const Interpretation* in)
{
    InteractionEntry e;
    e.timestamp = InteractionLog::nowIso();
    e.origin = m_turn.origin;
    e.transcript = m_turn.transcript;
    e.sttConfidence = m_turn.sttConfidence;
    e.snrDb = m_turn.snrDb;
    e.sttMs = m_turn.sttMs;
    e.validation = code;
    e.response = response;
    e.error = m_turn.error;
    if (in)
    {
        e.interpreter = in->source;
        e.model = in->model;
        e.nluMs = in->latencyMs;
        if (!in->error.empty()) e.error += (e.error.empty() ? "" : "; ") + in->error;
        if (!in->commands.empty())
        {
            e.intent = intentId(in->commands.front().intent);
            e.params = toJson(in->commands.front()).dump();
        }
    }
    if (m_turn.hasEndOfSpeech) e.endOfSpeechToActionMs = msSince(m_turn.endOfSpeech);
    m_log.add(e);
}

std::string VoicePipeline::responderFor(const Command& c, const std::string& activeAgent) const
{
    // Responde el integrante al que se le dio la orden; si es grupal o una consulta, el integrante activo
    if (c.agents.size() == 1 && c.agents[0] != "todos") return c.agents[0];
    if (!activeAgent.empty()) return activeAgent;
    return "sistema";
}

void VoicePipeline::startInterpretation(Turn turn, const std::string& activeAgent)
{
    m_turn = std::move(turn);
    m_lastTranscript = m_turn.transcript;
    m_stage = Stage::Interpreting;
    m_interpreting = true;
    const std::string transcript = m_turn.transcript;
    const std::string state = m_exec.stateSummary(activeAgent);   // instantánea tomada en el hilo principal
    const bool useLlm = !settings.offline && m_llm.available();
    const bool budgetHit = !settings.offline && m_llm.hasKey() && m_llm.enabled() && m_llm.budgetExhausted();
    m_pending = std::async(std::launch::async, [this, transcript, state, useLlm, budgetHit]() {
        if (useLlm)
        {
            Interpretation in = m_llm.interpret(transcript, state);
            if (in.error.empty()) return in;
            // Continuidad: si la IA o la red fallan se interpreta localmente y se deja constancia del error
            Interpretation local = m_rules.interpret(transcript);
            local.error = "IA no disponible (" + in.error + "), se uso el interprete local";
            local.latencyMs += in.latencyMs;
            return local;
        }
        Interpretation local = m_rules.interpret(transcript);
        if (budgetHit) local.error = "tope de costo de la IA alcanzado, se uso el interprete local";
        return local;
    });
}

void VoicePipeline::finishInterpretation(Interpretation in, const std::string& activeAgent)
{
    m_interpreting = false;
    m_stage = Stage::Idle;

    if (in.needsClarification)
    {
        const std::string q = in.clarification.empty() ? "La orden es ambigua. ¿Puede precisarla?" : in.clarification;
        say(q, "sistema");
        logRejected("ambigua", q, &in);
        return;
    }
    if (in.commands.empty() || (in.commands.size() == 1 && in.commands[0].intent == Intent::Desconocido))
    {
        const std::string r = "No reconoci una orden. Puede pedir: moverse, detenerse, seguir, inspeccionar, localizar, "
                              "evacuar, bloquear una ruta, activar luces, consultar el estado o comparar rutas.";
        say(r, "sistema");
        logRejected("desconocida", r, &in);
        return;
    }
    if (in.confidence < settings.minNluConfidence && m_turn.origin != "texto")
    {
        const std::string r = "No estoy seguro de haber entendido: " + describe(in.commands.front()) + ". Repita la orden, por favor.";
        say(r, "sistema");
        logRejected("baja_confianza", r, &in);
        return;
    }

    std::string response;
    std::string speaker = "sistema";
    for (Command c : in.commands)
    {
        InteractionEntry e;
        e.timestamp = InteractionLog::nowIso();
        e.origin = m_turn.origin;
        e.transcript = m_turn.transcript;
        e.sttConfidence = m_turn.sttConfidence;
        e.snrDb = m_turn.snrDb;
        e.sttMs = m_turn.sttMs;
        e.interpreter = in.source;
        e.model = in.model;
        e.nluMs = in.latencyMs;
        e.error = m_turn.error.empty() ? in.error : m_turn.error + "; " + in.error;
        e.intent = intentId(c.intent);

        if (c.intent == Intent::Cancelar && c.query != "orden_anterior")
        {
            cancel();
            e.validation = "ok";
            e.executed = true;
            e.response = "Cancelado.";
            m_log.add(e);
            say("Cancelado.", "sistema");
            return;
        }
        if (c.intent == Intent::Repetir)
        {
            e.validation = "ok";
            e.executed = true;
            e.response = m_lastResponse;
            m_log.add(e);
            repeat();
            return;
        }

        const ValidationResult v = m_validator.validate(c, activeAgent);
        e.params = toJson(c).dump();
        if (!v.ok)
        {
            e.validation = v.code;
            e.response = v.reason;
            if (m_turn.hasEndOfSpeech) e.endOfSpeechToActionMs = msSince(m_turn.endOfSpeech);
            m_log.add(e);
            response += (response.empty() ? "" : " ") + v.reason;
            break;   // las órdenes siguientes pueden depender de esta: no se ejecutan
        }

        const auto t0 = std::chrono::steady_clock::now();
        const ExecResult r = m_exec.execute(c, activeAgent);
        e.execMs = msSince(t0);
        if (m_turn.hasEndOfSpeech) e.endOfSpeechToActionMs = msSince(m_turn.endOfSpeech);
        e.validation = r.ok ? "ok" : r.code;
        e.executed = r.ok;
        e.response = r.response;
        if (!r.facts.is_null() && !r.facts.empty()) e.params += " | hechos=" + r.facts.dump();
        m_log.add(e);
        response += (response.empty() ? "" : " ") + r.response;
        if (speaker == "sistema") speaker = responderFor(c, activeAgent);
        if (!r.ok) break;
    }
    say(response, speaker);
}

void VoicePipeline::submitDemoAudio(std::vector<float> samples)
{
    AudioCapture::Utterance utterance;
    utterance.samples = std::move(samples);
    utterance.endOfSpeech = std::chrono::steady_clock::now();
    startAudioTurn(std::move(utterance), "audio_demo");
}

void VoicePipeline::startAudioTurn(AudioCapture::Utterance utterance, const char* origin)
{
    if (!m_stt.isLoaded())
    {
        m_status = "Whisper no disponible: use la entrada escrita";
        say("El reconocimiento de voz no esta disponible. Puede escribir la orden.", "sistema");
        return;
    }
    if (settings.saveRecordings && settings.consent && std::string_view(origin) == "voz")
    {
        const auto dir = std::filesystem::path(settings.logDir) / "audio";
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
        audio::saveWav16((dir / ("turno_" + std::to_string(++m_recordingIndex) + ".wav")).string(), utterance.samples, 16000);
    }
    if (m_sttJob) m_stt.cancel();
    m_turn = Turn{};
    m_turn.origin = origin;
    m_turn.snrDb = utterance.snrDb;
    m_turn.hasEndOfSpeech = true;
    m_turn.endOfSpeech = utterance.endOfSpeech;
    if (utterance.truncated) m_turn.error = "turno truncado a " + std::to_string(static_cast<int>(m_capture.config.maxUtteranceSec)) + " s";
    m_sttJob = m_stt.submit(std::move(utterance.samples));
    m_stage = Stage::Transcribing;
}

void VoicePipeline::update(const std::string& activeAgent)
{
    if (m_captureStart.valid() && m_captureStart.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
    {
        const bool ok = m_captureStart.get();
        if (settings.consent)
            m_status = ok ? "microfono: " + m_capture.deviceName() : "sin microfono: " + m_capture.lastError();
    }

    // 1) Entrada escrita pendiente
    if (m_pendingText && !m_interpreting)
    {
        m_pendingText = false;
        startInterpretation(m_textTurn, activeAgent);
    }

    // 2) Semidúplex en manos libres: mientras el asistente habla no se abre turno (evita que se escuche a sí mismo)
    if (m_capture.mode() == AudioCapture::Mode::HandsFree && m_tts.isSpeaking() && m_capture.state() == AudioCapture::State::Speaking)
    {
        if (settings.bargeIn && m_capture.level() > m_capture.threshold() * 3.0f) m_tts.cancel();   // voz fuerte = interrupción
        else m_capture.cancelTurn();
    }

    // 3) Turno de voz terminado -> Whisper
    AudioCapture::Utterance utterance;
    if (m_capture.popUtterance(utterance)) startAudioTurn(std::move(utterance), "voz");

    // 4) Resultado de Whisper
    SpeechToText::Result r;
    while (m_stt.poll(r))
    {
        if (r.id != m_sttJob) continue;   // resultado de un turno ya reemplazado o cancelado
        m_sttJob = 0;
        m_turn.sttMs = r.processingMs;
        m_turn.sttConfidence = r.confidence;
        m_turn.transcript = r.text;
        if (r.cancelled) { m_stage = Stage::Idle; continue; }
        if (!r.ok || r.text.empty())
        {
            m_stage = Stage::Idle;
            m_turn.error = r.error.empty() ? "sin habla reconocible" : r.error;
            if (!r.ok) logRejected("stt", "No se pudo transcribir: " + m_turn.error);
            continue;   // ruido o silencio: no se responde para no interrumpir
        }
        if (r.confidence < settings.minSttConfidence)
        {
            m_stage = Stage::Idle;
            const std::string msg = "No le entendi bien. ¿Puede repetir?";
            m_lastTranscript = r.text;
            say(msg, "sistema");
            logRejected("stt_baja_confianza", msg);
            continue;
        }
        if (m_interpreting) { m_llm.cancel(); m_pending.wait(); m_interpreting = false; m_discardPending = false; }
        startInterpretation(m_turn, activeAgent);
    }

    // 5) Interpretación lista -> validar y ejecutar en el hilo principal
    if (m_interpreting && m_pending.valid() &&
        m_pending.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
    {
        Interpretation in = m_pending.get();
        if (m_discardPending)
        {
            m_discardPending = false;
            m_interpreting = false;
        }
        else finishInterpretation(std::move(in), activeAgent);
    }

    if (!m_interpreting && m_stage != Stage::Transcribing)
    {
        if (m_tts.isSpeaking()) m_stage = Stage::Speaking;
        else if (m_capture.state() == AudioCapture::State::Speaking) m_stage = Stage::Listening;
        else m_stage = Stage::Idle;
    }
}

double VoicePipeline::effectiveLipSyncOffsetMs() const
{
    // El cursor de reproducción va por delante de lo que se oye en la latencia del dispositivo de salida
    return settings.lipSyncOffsetMs - m_tts.outputLatencyMs();
}

std::string VoicePipeline::speakingAgent() const
{
    return m_tts.isSpeaking() ? m_tts.currentSpeaker() : std::string();
}

MorphWeights VoicePipeline::visemeWeights() const
{
    MorphWeights none{};
    if (!m_tts.isSpeaking() || settings.lipSync == LipSyncMode::Off) return none;
    const uint64_t id = m_tts.currentId();
    if (id != m_trackId)
    {
        m_trackId = id;
        if (settings.lipSync == LipSyncMode::Naive) m_track.setNaiveFromText(m_tts.currentText());
        else m_track.setFromPhonemes(m_tts.currentPhonemes(), m_tts.currentDurationMs());
    }
    return m_track.sample(m_tts.playbackMs() + effectiveLipSyncOffsetMs());
}

Viseme VoicePipeline::currentViseme() const
{
    if (!m_tts.isSpeaking() || settings.lipSync == LipSyncMode::Off) return Viseme::Rest;
    visemeWeights();   // asegura que la pista corresponde a la locución actual
    return m_track.dominantAt(m_tts.playbackMs() + effectiveLipSyncOffsetMs());
}

const char* VoicePipeline::stageName() const
{
    switch (m_stage)
    {
    case Stage::Idle: return "en espera";
    case Stage::Listening: return "escuchando";
    case Stage::Transcribing: return "transcribiendo";
    case Stage::Interpreting: return "interpretando";
    case Stage::Speaking: return "respondiendo";
    }
    return "?";
}

std::string VoicePipeline::statusLine() const { return m_status; }

std::string VoicePipeline::sttStatus() const
{
    return m_stt.isLoaded() ? "Whisper " + m_stt.modelName() : "Whisper no cargado (" + m_stt.lastError() + ")";
}

std::string VoicePipeline::llmStatus() const
{
    if (settings.offline) return "sin conexion: interprete local";
    if (!m_llm.hasKey()) return "sin ANTHROPIC_API_KEY: interprete local";
    char cost[96];
    std::snprintf(cost, sizeof cost, ", %.3f de %.2f USD", m_llm.costUsd(), m_llm.config.maxUsdPerSession);
    std::string s = "Claude " + m_llm.config.model + " (" + std::to_string(m_llm.calls()) + "/" +
                    std::to_string(m_llm.config.maxCallsPerSession) + " llamadas, " + std::to_string(m_llm.failures()) +
                    " fallos" + cost + ")";
    if (m_llm.budgetExhausted()) s += " TOPE ALCANZADO: interprete local";
    if (!m_llm.lastError().empty()) s += ", ultimo error: " + m_llm.lastError();
    return s;
}

std::string VoicePipeline::ttsStatus() const
{
    if (!m_tts.isReady()) return "TTS no disponible: respuestas solo en texto";
    return std::string("Voz local") + (m_tts.audioOutputAvailable() ? "" : " (sin salida de audio)") + ", latencia de salida " +
           std::to_string(static_cast<int>(m_tts.outputLatencyMs())) + " ms";
}
