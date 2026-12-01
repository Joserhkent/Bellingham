#pragma once

#include <string>
#include <vector>
#include <glm/glm.hpp>
#include "../nav/NavMesh.h"

enum class MobilityProfile
{
    NORMAL,   // v0 ~ N(1.34, 0.26) m/s, radio 0.25 m (Helbing et al. 2000)
    REDUCED   // v0 0.6-0.8 m/s, radio 0.35 m, mayor tiempo de pre-movimiento
};

// Máquina de estados del agente (enunciado 8: explorar, advertir, evacuar, auxiliar, esperar)
enum class AgentState
{
    Idle,          // en su ambiente, sin emergencia
    Explore,       // deambula dentro de su ambiente
    Warn,          // percibió la alarma; tiempo de pre-movimiento y aviso a vecinos
    Evacuate,      // sigue la ruta A* hacia la salida disponible más cercana
    Assist,        // integrante que va a auxiliar o escolta a un agente de movilidad reducida
    Wait,          // sin ruta disponible: espera y reintenta la planificación
    GoTo,          // orden explícita (voz / interfaz): ir a un ambiente
    Follow,        // orden explícita: seguir a otro agente
    Stopped,       // orden explícita: detenerse
    Evacuated,     // alcanzó una salida a nivel de suelo
    Incapacitated  // alcanzado por el núcleo del incendio
};

const char* agentStateName(AgentState s);

struct CrowdAgent
{
    int id{0};
    std::string name{"Agente"};
    std::string memberKey;          // "joserh", "jean"... solo integrantes
    bool isTeamMember{false};
    bool isManual{false};
    MobilityProfile mobility{MobilityProfile::NORMAL};
    AgentState state{AgentState::Idle};

    float mass{75.0f};
    float radius{0.25f};
    float desiredSpeed{1.34f};
    float preMovementTime{0.0f};    // tiempo de reacción tras la alarma (s)
    float stateTimer{0.0f};
    std::string homeRoom;

    glm::vec3 position{0.0f};
    glm::vec3 prevPosition{0.0f};   // para interpolar el render entre pasos fijos
    glm::vec3 velocity{0.0f};
    glm::vec3 desiredDirection{0.0f};

    NavPath path;
    size_t waypoint{0};
    float replanTimer{0.0f};
    bool needsReplan{false};
    float railWait{0.0f};
    float sweepPath{-1.0f};         // integrante: recorrido hasta la salida medido al empezar a esperar (< 0: sin medir)           // tiempo detenido por la fila de la escalera (anti-bloqueo)
    std::string targetRoom;
    int followTarget{-1};
    int assistTarget{-1};           // agente que este integrante auxilia
    int assistedBy{-1};             // integrante que escolta a este agente
    std::string exitId;

    // Métricas
    float evacuationTime{-1.0f};
    float distanceTravelled{0.0f};
    float plannedLength{0.0f};
    int replans{0};
    int agentContacts{0};
    int wallContacts{0};
    float smokeExposure{0.0f};      // integral de densidad de humo (s)
    float riskScore{0.0f};
    int localDensity{0};
    float stuckTimer{0.0f};
    float progressTimer{0.0f};              // ventana de 4 s para medir avance neto (detecta vaivenes sin progreso)
    glm::vec3 progressPos{0.0f};
    float unstickTimer{0.0f};               // > 0: tras un atasco se sigue el camino sin repulsión de muro
    bool onRail{false};
    bool wallImpact{false};         // el último paso terminó en contacto con un muro             // recorriendo una escalera sobre la polilínea 3D

    glm::vec3 color{0.2f, 0.6f, 0.85f};
    float height{1.75f};

    bool isActive() const
    {
        return state != AgentState::Evacuated && state != AgentState::Incapacitated;
    }
    glm::vec3 renderPosition(float alpha) const { return glm::mix(prevPosition, position, alpha); }
    glm::mat4 getModelMatrix(float alpha) const;
};
