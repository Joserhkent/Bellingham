#pragma once

#include "CrowdAgent.h"
#include "Scenario.h"
#include "SocialForce.h"
#include "MetricsRecorder.h"
#include "../nav/NavMesh.h"

#include <memory>
#include <random>
#include <string>
#include <vector>

class Shader;
class CapsuleMesh;

struct TeamMemberSpec
{
    std::string key;
    std::string name;
    std::string homeRoom;
    glm::vec3 color;
    float speed;
};

// Simulador de evacuación con fuerzas sociales (Helbing-Molnár / Helbing-Farkas-Vicsek) sobre la malla de
// navegación de Blender. El paso de simulación es fijo (acumulador) e independiente de la tasa de render.
class DoorSystem;

class CrowdSimulator
{
public:
    CrowdSimulator();
    ~CrowdSimulator();
    void setDoorSystem(const DoorSystem* doors) { m_doors = doors; }

    void init(NavMesh* nav, const std::vector<TeamMemberSpec>& team);
    void loadScenario(const ScenarioParams& params);   // reinicia agentes y peligros
    void reset() { loadScenario(m_params); }
    void triggerAlarm();                               // inicia la emergencia del escenario cargado
    bool alarmActive() const { return m_alarm; }
    // Emergencia en un lugar arbitrario (prueba final: "activar una emergencia en una ubicación no anunciada").
    // Si no hay alarma, la dispara; si ya hay otra emergencia, el foco se suma a la existente.
    void igniteAt(const glm::vec3& p, const std::string& label);
    void earthquakeAt(const glm::vec3& p, const std::string& label);   // sacudida + escombros en ese punto
    // Obstáculo colocado por el docente: bloquea la malla (BLOCK_OBSTACLE) y fuerza la replanificación
    void placeObstacle(const glm::vec3& p, float radius);
    void clearPlacedObstacles();
    void applyPlacedObstacleBlocks();
    bool moveLastObstacle(const glm::vec3& p);   // "modificar al menos un obstáculo" (prueba final)
    const std::vector<DebrisPile>& placedObstacles() const { return m_placed; }
    bool finished() const { return m_finished; }

    // Avanza 'frameDt' de tiempo real × timeScale usando pasos fijos. Devuelve los pasos ejecutados.
    int update(float frameDt);
    void stepOnce();                                   // un paso fijo (pruebas / experimentos sin render)
    float interpolationAlpha() const { return m_alpha; }
    void setPaused(bool p) { m_paused = p; }
    bool paused() const { return m_paused; }
    float timeScale{1.0f};

    // Órdenes (voz / interfaz). Devuelven false con 'reason' si no se pueden cumplir.
    bool commandGoTo(int agent, const glm::vec3& target, const std::string& label, std::string* reason, NavPath* outPath = nullptr);
    bool commandEvacuate(int agent, const std::string& exitId, std::string* reason, NavPath* outPath = nullptr);
    bool commandFollow(int agent, int leader, std::string* reason);
    void commandStop(int agent);
    void setManual(int agent, bool manual);
    void setManualPosition(int agent, const glm::vec3& pos, float dt);

    int findAgentByKey(const std::string& memberKey) const;
    const std::vector<CrowdAgent>& agents() const { return m_agents; }
    std::vector<CrowdAgent>& agents() { return m_agents; }
    const HazardState& hazards() const { return m_hazards; }
    const ScenarioParams& params() const { return m_params; }
    NavMesh* nav() const { return m_nav; }
    float simTime() const { return m_time; }
    int scenarioBlockedStair() const { return m_scenarioStair; }   // -1 si el escenario no bloquea escaleras
    float alarmTime() const { return m_alarmTime; }
    const MetricsRecorder& metrics() const { return m_metrics; }
    MetricsRecorder& metrics() { return m_metrics; }

    // Estadísticas instantáneas
    struct Stats
    {
        int total{0}, evacuated{0}, evacuating{0}, waiting{0}, warned{0}, incapacitated{0}, idle{0};
        float meanSpeed{0.0f};
        float maxDensity{0.0f};        // personas/m² en la ventana de 1 m² más cargada
        int congestedCells{0};         // celdas con densidad > 2 p/m²
        int agentContacts{0};
        int wallContacts{0};
        int replans{0};
    };
    Stats stats() const;
    std::string describeAgent(int i) const;

    // Rutas activas a dibujar (las de los integrantes + la del agente seleccionado)
    std::vector<const NavPath*> activePaths() const;

    // Multitud con cuerpos humanoides (CrowdRenderer); el color del estado va en un disco a los pies.
    // shadow = pase de sombras (sin discos ni materiales)
    void draw(const Shader& shader, bool includeTeam, bool shadow = false) const;
    void animateCrowd(float dt) const;   // avanza los ciclos de caminar/reposo (tiempo real de render)
    void drawHazards(const Shader& shader) const;
    // Libera los buffers GL mientras el contexto sigue vivo (llamar antes de destruir la ventana)
    void releaseGL();

    SFM::Parameters sfm;

private:
    const DoorSystem* m_doors = nullptr;
    void spawnAgents();
    void updateHazards(float dt);
    void updateDensity();
    void stepAgent(CrowdAgent& a, size_t index, float dt);
    void applyForces(float dt);
    void separateAgents();
    glm::vec3 laneWaypoint(const CrowdAgent& a, size_t k) const;
    float remainingPathLength(const CrowdAgent& a) const;   // metros que faltan de la ruta (orden de la fila)
    // Mayor recorrido pendiente entre los ocupantes que no son del equipo (se calcula una vez por paso): los 5
    // integrantes son brigadistas y salen después del último ocupante
    float civilRemaining();
    float m_civilRest{0.0f};
    float m_civilRestTime{-1.0f};
    float m_lastCivilExit{0.0f};   // instante en que salió el último ocupante (no integrante)
    bool planEvacuation(CrowdAgent& a);
    bool followPath(CrowdAgent& a, glm::vec3& desiredDir, float& speedFactor, bool& onStairs);
    void enterState(CrowdAgent& a, AgentState s, const std::string& detail = "");
    glm::vec3 randomCellInRoom(const NavRoom& room, int attempts = 30);
    float sampleNormal(float mean, float std, float lo, float hi);
    glm::vec3 wallForce(const CrowdAgent& a) const;

    NavMesh* m_nav{nullptr};
    std::vector<TeamMemberSpec> m_team;
    ScenarioParams m_params;
    HazardState m_hazards;
    std::vector<CrowdAgent> m_agents;
    std::mt19937 m_rng;
    MetricsRecorder m_metrics;

    float m_time{0.0f};
    float m_alarmTime{-1.0f};
    float m_accumulator{0.0f};
    float m_alpha{1.0f};
    float m_densityTimer{0.0f};
    float m_hazardNavTimer{0.0f};
    float m_sampleTimer{0.0f};
    bool m_alarm{false};
    bool m_paused{false};
    bool m_finished{false};
    uint64_t m_lastBlockRevision{0};
    std::vector<float> m_density;     // personas/m² por nodo (suavizado)
    int m_collisionPairsPrev{0};
    std::vector<uint8_t> m_contactPrev;   // matriz triangular de contactos del paso anterior

    mutable std::unique_ptr<CapsuleMesh> m_capsule;
    mutable std::unique_ptr<class CrowdRenderer> m_bodies;
    mutable bool m_bodiesTried{false};
    float m_lastFireBlockRadius{-1.0f};
    int m_scenarioStair{-1};
    std::vector<DebrisPile> m_placed;   // obstáculos del docente
    void forceReplanAll();
};
