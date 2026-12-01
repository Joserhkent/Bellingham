#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <glm/glm.hpp>
#include <nlohmann/json.hpp>

// Los tres escenarios parametrizables del enunciado (sección 8)
enum class ScenarioType
{
    Normal,        // sin emergencia: los agentes ocupan sus ambientes
    Fire,          // incendio con pérdida de visibilidad (humo)
    Earthquake,    // sismo con rutas bloqueadas por escombros
    Congestion     // evacuación con congestión y obstáculos dinámicos
};

const char* scenarioId(ScenarioType t);
const char* scenarioLabel(ScenarioType t);
ScenarioType scenarioFromId(const std::string& id);

struct ScenarioParams
{
    ScenarioType type{ScenarioType::Fire};
    uint32_t seed{42};
    int agentCount{60};                    // agentes de fondo (los 5 integrantes se añaden aparte)
    float reducedMobilityFraction{0.08f};
    float preMovementMean{6.0f};           // s, tiempo de reacción tras la alarma
    float preMovementStd{2.5f};
    float speedMean{1.34f};                // m/s (Weidmann 1993 / Helbing 2000)
    float speedStd{0.20f};
    bool startAlarmImmediately{true};

    // Incendio
    std::string fireRoom{"P3_LAB_A_REPLICA"};   // laboratorio sin integrantes asignados
    float fireInitialRadius{1.0f};          // m
    float fireSpreadRate{0.04f};            // m/s del núcleo no transitable
    float fireMaxRadius{5.0f};
    float smokeSpreadRate{0.35f};           // m/s del frente de humo
    float smokeMaxRadius{30.0f};
    float smokeVerticalSpread{0.02f};       // fracción por s que el humo invade pisos superiores/inferiores
    float smokeSpeedFactor{0.5f};           // reducción de velocidad máxima con humo denso (Jin 1978)
    float incapacitationDose{120.0f};       // s·densidad acumulada que incapacita

    // Sismo
    float shakeDuration{15.0f};             // s; los agentes se protegen ("agacharse, cubrirse, sujetarse")
    float shakeAmplitude{0.08f};            // m (sacudida de cámara)
    int blockedStair{1};                    // -1 ninguna, 0 principal, 1 posterior, 2 aleatoria
    int debrisCount{6};
    float debrisRadius{1.2f};
    bool powerOutage{true};

    // Congestión
    int dynamicObstacleCount{4};
    float obstacleSpeed{0.6f};              // m/s
    float obstacleRadius{0.6f};
    float densityCostWeight{0.6f};          // costo extra por persona/m² en A*
    std::string closedExit{"EXIT_P1_HALL_IZQUIERDO"};   // salida cerrada para forzar congestión ("" = ninguna)

    // Simulación
    float fixedDt{0.02f};                   // 50 Hz, independiente de la tasa de render
    float maxSimTime{600.0f};

    nlohmann::json toJson() const;
    static ScenarioParams fromJson(const nlohmann::json& j);
    static ScenarioParams defaults(ScenarioType t);
    bool save(const std::string& path) const;
    static bool load(const std::string& path, ScenarioParams& out);
};

struct DynamicObstacle
{
    glm::vec3 a{0.0f}, b{0.0f};            // vaivén entre dos puntos del pasillo
    glm::vec3 position{0.0f};
    glm::vec3 velocity{0.0f};
    float radius{0.6f};
    float phase{0.0f};
};

struct DebrisPile
{
    glm::vec3 position{0.0f};
    float radius{1.2f};
};

// Estado dinámico de los peligros del escenario en curso
struct HazardState
{
    bool fireActive{false};
    glm::vec3 fireOrigin{0.0f};
    float fireRadius{0.0f};
    float smokeRadius{0.0f};
    float smokeOtherFloors{0.0f};           // 0..1 invasión vertical
    bool shaking{false};
    float shakeTimeLeft{0.0f};
    std::vector<DebrisPile> debris;
    std::vector<DynamicObstacle> obstacles;
    bool powerOut{false};

    // Densidad de humo 0..1 en un punto (para visibilidad, velocidad y dosis)
    float smokeAt(const glm::vec3& p) const;
};
