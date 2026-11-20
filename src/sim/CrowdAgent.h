#pragma once

#include <string>
#include <vector>
#include <glm/glm.hpp>
#include "../core/Transform.h"

enum class MobilityProfile
{
    NORMAL,   // Peatón estándar: v0 ~ 1.25 - 1.40 m/s, radio 0.25 m, reacción rápida
    REDUCED   // Movilidad reducida (lesionado, edad avanzada): v0 ~ 0.60 - 0.70 m/s, radio 0.35 m, reacción lenta
};

struct CrowdAgent
{
    int id{0};
    std::string name{"Agente"};
    bool isTeamMember{false};
    bool isManual{false};
    MobilityProfile mobility{MobilityProfile::NORMAL};

    float mass{75.0f};             // Masa corporal en kg
    float radius{0.25f};           // Radio físico en metros
    float desiredSpeed{1.30f};     // Velocidad deseada v0 (m/s)
    float reactionDelay{0.0f};     // Retardo de reacción (s)
    float activeTimer{0.0f};

    glm::vec3 position{0.0f};
    glm::vec3 velocity{0.0f};
    glm::vec3 desiredDirection{0.0f};

    std::vector<glm::vec3> path;
    size_t currentWaypointIndex{0};
    std::string exitName{"Salida Principal"};
    float distanceToExit{0.0f};

    bool isEvacuated{false};
    bool isTrapped{false};
    float trappedTimer{0.0f};
    float riskScore{0.0f};         // Puntaje dinámico de riesgo (0 - 100)
    int localDensity{0};           // Número de peatones vecinos a < 1.5 m

    glm::vec3 color{0.2f, 0.7f, 0.9f};
    float height{1.75f};

    // Obtener la matriz de modelo para renderizado
    glm::mat4 getModelMatrix() const
    {
        // La cápsula canónica tiene radio 0.22m y altura 1.65m con base en y = 0
        // Escalamos para conservar dimensiones antropomórficas reales (altura ~1.75m, hombros ~0.50m)
        float scaleX = (radius > 0.0f) ? (radius / 0.22f) : 1.0f;
        float scaleY = (height > 0.0f) ? (height / 1.65f) : 1.0f;
        float scaleZ = scaleX;

        Transform t(position, glm::vec3(0.0f), glm::vec3(scaleX, scaleY, scaleZ));
        // Orientar hacia la velocidad si está en movimiento
        if (glm::length(glm::vec2(velocity.x, velocity.z)) > 0.05f)
        {
            float yaw = glm::degrees(std::atan2(velocity.x, velocity.z));
            t.Rotation.y = yaw;
        }
        return t.getModelMatrix();
    }
};
