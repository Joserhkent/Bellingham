#pragma once

#include <string>
#include <vector>
#include <unordered_map>
#include <memory>
#include <chrono>
#include <glm/glm.hpp>

class Avatar;
class CrowdSimulator;
class DoorSystem;

struct VisemeKeyframe
{
    float timeMs;
    std::string viseme;
    float weight;
};

struct IntentResult
{
    std::string intentName;
    std::string actionSummary;
    std::string speechResponse;
    float confidence;
    float latencyMs;
    std::vector<VisemeKeyframe> visemes;
};

class VoiceSystem
{
public:
    VoiceSystem();
    ~VoiceSystem();

    void init();
    void update(float dt, Avatar* activeAvatar);

    // Procesar comando de voz (texto o transcripción STT)
    IntentResult processCommand(const std::string& transcript, Avatar* speaker,
                               CrowdSimulator* pCrowd, DoorSystem* pDoors,
                               bool& emergencyActive, bool& blackoutActive);

    // Repetir última respuesta hablada (exigido por Rúbrica 9.3)
    void repeatLastResponse(Avatar* speaker);

    // Interfaz gráfica ImGui para control multimodal y auditoría docente
    void renderImGui(Avatar* speaker, CrowdSimulator* pCrowd, DoorSystem* pDoors,
                     bool& emergencyActive, bool& blackoutActive);

    // Getters para métricas y experimentación
    bool isAudioPlaying() const { return m_isPlaying; }
    bool isLipSyncEnabled() const { return m_enableLipSync; }
    void setLipSyncEnabled(bool enable) { m_enableLipSync = enable; }
    const std::string& getLastTranscript() const { return m_lastTranscript; }
    const std::string& getLastResponse() const { return m_lastResponse; }

private:
    void synthesizeSpeech(const std::string& text, const std::string& memberKey, const std::string& intentName = "");
    std::vector<VisemeKeyframe> generateVisemeTimeline(const std::string& text);

    std::string m_lastTranscript;
    std::string m_lastIntent;
    std::string m_lastResponse;
    std::string m_lastMemberKey;
    float m_lastLatencyMs;
    float m_lastConfidence;

    bool m_enableLipSync;
    bool m_isPlaying;
    float m_playbackElapsedMs;
    float m_totalAudioDurationMs;
    std::vector<VisemeKeyframe> m_currentTimeline;

    // Buffer de entrada de texto manual / simulación de micrófono
    char m_inputBuffer[256];

    // Métricas de experimentación (Sección 9.2)
    int m_totalCommandsProcessed;
    int m_successfulIntents;
    int m_rejectedCommands;
    float m_averageLatencyMs;
};
