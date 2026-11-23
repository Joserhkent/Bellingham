#pragma once

#include "../voice/CommandSchema.h"
#include "../voice/VoiceContext.h"
#include "../nav/NavMesh.h"

#include <functional>
#include <map>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

class CrowdSimulator;

// Estado de iluminación que controlan la voz y la interfaz (lo consume el render)
struct LightingControl
{
    bool blackout{false};          // corte de la iluminación normal
    bool emergencyLights{false};   // luminarias de emergencia (autónomas, con batería)
    bool flashlight{false};
};

// Solicitud de cámara de inspección emitida por la orden "inspeccionar"
struct InspectRequest
{
    bool pending{false};
    glm::vec3 target{0.0f};
    float radius{6.0f};
    int agentIndex{-1};
    std::string label;
};

struct ExecResult
{
    bool ok{false};
    std::string code;              // "ok" o el motivo de rechazo ("ruta", "peligro", "precondicion"...)
    std::string response;          // respuesta en español construida SOLO con datos del motor
    nlohmann::json facts;          // datos usados (para el registro)
};

// Segunda barrera de validación (precondiciones contra el estado actual) y ejecución sobre el motor.
class CommandExecutor
{
public:
    CommandExecutor(NavMesh& nav, CrowdSimulator& sim, const VoiceContext& ctx, LightingControl& lights, InspectRequest& inspect);

    ExecResult execute(const Command& c, const std::string& activeAgent);
    std::string stateSummary(const std::string& activeAgent) const;   // contexto para la IA
    void onScenarioReset();            // olvida los bloqueos de usuario
    void rebuildObstacleBlocks();      // re-aplica salidas cerradas y obstáculos del docente

    std::function<void(const std::string& portalId, bool locked)> onDoorLock;
    std::vector<std::string> userBlocks() const;

private:
    ExecResult moveAgents(const Command& c);
    ExecResult stopAgents(const Command& c);
    ExecResult followAgent(const Command& c);
    ExecResult inspect(const Command& c, const std::string& activeAgent);
    ExecResult locate(const Command& c);
    ExecResult evacuate(const Command& c);
    ExecResult blockRoute(const Command& c);
    ExecResult lights(const Command& c);
    ExecResult status(const Command& c);
    ExecResult compare(const Command& c, const std::string& activeAgent);
    ExecResult simulateEmergency(const Command& c, const std::string& activeAgent);
    ExecResult cancelPrevious(const Command& c);
    ExecResult trappedReport();
    ExecResult riskReport();
    ExecResult visibilityReport(const std::string& activeAgent);

    // Riesgo por persona (0..100) con sus motivos, calculado del estado del motor
    struct Risk { int agent; float score; float exitDistance; std::string reasons; };
    std::vector<Risk> rankRisk() const;
    // Ids dinámicos (@mas_alejado, @yo, @cercano:X, @generica, @mayor_riesgo) -> ids concretos
    bool resolveDynamic(Command& c, const std::string& activeAgent, std::string& error);
    std::string resolveDynamicId(TargetKind k, const std::string& id, const std::string& who, const std::string& activeAgent, std::string& error);
    int agentIndex(const std::string& key) const;     // clave de integrante o "#<índice>" para cualquier persona
    std::string agentLabel(int i) const;
    glm::vec3 referencePosition(const std::string& who, const std::string& activeAgent) const;

    std::vector<int> resolveAgents(const std::vector<std::string>& keys) const;
    bool resolvePosition(TargetKind k, const std::string& id, int floorHint, const glm::vec3& from, glm::vec3& out, std::string& label) const;
    float maxSmokeAlong(const NavPath& p) const;
    float maxDensityAlong(const NavPath& p) const;
    int stairsUsed(const NavPath& p) const;
    int countReplans();

    NavMesh& m_nav;
    CrowdSimulator& m_sim;
    const VoiceContext& m_ctx;
    LightingControl& m_lights;
    InspectRequest& m_inspect;

    std::map<std::string, std::string> m_lastOrder;   // integrante -> descripción de su última orden de movimiento
    std::map<std::string, std::string> m_dynCache;    // resolución de ids dinámicos dentro de una misma frase
    float m_dynCacheTime{-1.0f};

    struct UserBlock { TargetKind kind; std::string id; };
    std::vector<UserBlock> m_blocks;
};

std::string formatMeters(float m);
std::string formatSeconds(float s);
