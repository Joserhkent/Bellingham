#pragma once

#include "AudioCapture.h"
#include "CommandValidator.h"
#include "InteractionLog.h"
#include "LlmInterpreter.h"
#include "RuleInterpreter.h"
#include "SpeechToText.h"
#include "TextToSpeech.h"
#include "Visemes.h"
#include "VoiceContext.h"

#include <chrono>
#include <future>
#include <memory>
#include <string>

class CommandTarget;

// Orquestador de la interfaz multimodal (sección 9):
//   micrófono -> VAD/turno -> Whisper (hilo) -> Claude con salida estructurada o reglas (hilo)
//   -> validación (esquema/catálogo/permisos) -> ejecución en el motor (hilo principal, con precondiciones)
//   -> respuesta construida con datos reales -> TTS cancelable + visemas por fonema.
// Todo lo que toca el motor ocurre en update(), llamado desde el bucle principal.
class VoicePipeline
{
public:
    enum class Stage { Idle, Listening, Transcribing, Interpreting, Speaking };

    struct Settings
    {
        bool consent{false};            // sin consentimiento explícito no se abre el micrófono
        bool offline{false};            // fuerza el intérprete local (sin red)
        bool saveRecordings{false};     // guarda los WAV de cada turno (solo con consentimiento)
        bool bargeIn{true};             // hablar encima corta la locución en curso
        float minSttConfidence{0.35f};
        float minNluConfidence{0.5f};
        LipSyncMode lipSync{LipSyncMode::Phoneme};
        double lipSyncOffsetMs{0.0};    // desfase adicional configurable (se suma a la latencia medida de salida)
        std::string modelPath{"models/whisper/ggml-small-q5_1.bin"};
        std::string logDir{"logs/voz"};
    };

    VoicePipeline(VoiceContext& ctx, CommandTarget& exec);
    ~VoicePipeline();

    void init();                                  // carga Whisper/TTS; los fallos dejan el resto funcionando
    void update(const std::string& activeAgent);  // hilo principal, una vez por fotograma
    void submitDemoAudio(std::vector<float> samples); // WAV de la demostración, mismo STT y motor
    void submitText(const std::string& text);     // entrada escrita (misma ruta desde la interpretación)
    void cancel();                                // corta STT, IA y TTS en curso
    void repeat();
    void setConsent(bool c);
    void pushToTalk(bool down);
    bool deleteRecordings();                      // WAV guardados
    bool deleteAllVoiceData();                    // WAV + transcripciones (CSV) + última respuesta en memoria (9.5)

    // Sincronía labial: pesos de morph para el integrante que está hablando (vacío si nadie habla)
    std::string speakingAgent() const;
    MorphWeights visemeWeights() const;
    Viseme currentViseme() const;
    double effectiveLipSyncOffsetMs() const;

    Stage stage() const { return m_stage; }
    bool interpretingDemoAudio() const { return m_turn.origin == "audio_demo" && m_stage != Stage::Idle; }
    const char* stageName() const;
    std::string lastTranscript() const { return m_lastTranscript; }
    std::string lastResponse() const { return m_lastResponse; }
    std::string statusLine() const;
    std::string sttStatus() const;
    std::string llmStatus() const;
    std::string ttsStatus() const;

    Settings settings;
    AudioCapture& capture() { return m_capture; }
    SpeechToText& stt() { return m_stt; }
    TextToSpeech& tts() { return m_tts; }
    LlmInterpreter& llm() { return m_llm; }
    CommandValidator& validator() { return m_validator; }
    InteractionLog& log() { return m_log; }

private:
    struct Turn
    {
        std::string origin;
        std::string transcript;
        float sttConfidence{0.0f};
        float snrDb{0.0f};
        double sttMs{0.0};
        bool hasEndOfSpeech{false};
        std::chrono::steady_clock::time_point endOfSpeech;
        std::string error;
    };

    void startAudioTurn(AudioCapture::Utterance utterance, const char* origin);
    void startInterpretation(Turn turn, const std::string& activeAgent);
    void finishInterpretation(Interpretation in, const std::string& activeAgent);
    void say(const std::string& text, const std::string& speaker);
    void logRejected(const std::string& code, const std::string& response, const Interpretation* in = nullptr);
    std::string responderFor(const Command& c, const std::string& activeAgent) const;

    VoiceContext& m_ctx;
    CommandTarget& m_exec;
    AudioCapture m_capture;
    std::future<bool> m_captureStart;   // abrir el dispositivo puede tardar cientos de ms: no en el hilo de render
    SpeechToText m_stt;
    TextToSpeech m_tts;
    LlmInterpreter m_llm;
    RuleInterpreter m_rules;
    CommandValidator m_validator;
    InteractionLog m_log;

    Stage m_stage{Stage::Idle};
    Turn m_turn;
    std::future<Interpretation> m_pending;
    bool m_interpreting{false};
    bool m_discardPending{false};   // cancelada mientras se interpretaba: el resultado se descarta sin ejecutarse
    uint64_t m_sttJob{0};
    int m_recordingIndex{0};
    bool m_pendingText{false};
    Turn m_textTurn;

    std::string m_lastTranscript;
    std::string m_lastResponse;
    std::string m_lastSpeaker;
    std::string m_status;

    // Pista de visemas del enunciado en curso
    mutable uint64_t m_trackId{0};
    mutable VisemeTrack m_track;
};
