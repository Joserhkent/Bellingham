#pragma once

#include <glm/glm.hpp>
#include <vector>
#include "../core/AABB.h"

namespace SFM
{
    // Parámetros canónicos del modelo de Helbing-Molnár (1995) y Helbing-Farkas-Vicsek (2000)
    struct Parameters
    {
        float tau{0.5f};              // Tiempo de relajación hacia velocidad deseada (s)
        float A{2000.0f};             // Fuerza repulsiva social/psicológica (N)
        float B{0.08f};               // Rango característico del espacio personal (m)
        float k{120000.0f};           // Rigidez elástica de contacto corporal (kg/s^2)
        float kappa{240000.0f};       // Coeficiente de fricción tangencial por deslizamiento (kg/(m*s))
        float lambda{0.5f};           // Anisotropía visual (mayor peso a peatones al frente)
        float A_wall{2000.0f};        // Fuerza de repulsión de obstáculos y muros (N)
        float B_wall{0.08f};          // Rango de influencia de muros (m)
    };

    // 1. Fuerza impulsora hacia la velocidad deseada: f_i^0 = m_i * (v_i^0 * e_i^0 - v_i) / tau
    glm::vec3 computeDesiredVelocityForce(float mass, const glm::vec3& currentVel,
                                          const glm::vec3& desiredDir, float desiredSpeed,
                                          float tau = 0.5f);

    // 2. Fuerza de interacción entre dos peatones (repulsión social + cuerpo elástico + fricción)
    glm::vec3 computeAgentRepulsionForce(const glm::vec3& posI, const glm::vec3& velI, float radiusI,
                                         const glm::vec3& posJ, const glm::vec3& velJ, float radiusJ,
                                         const glm::vec3& desiredDirI,
                                         const Parameters& params);

    // 3. Fuerza de repulsión de un obstáculo arquitectónico / muro hacia el agente
    glm::vec3 computeWallRepulsionForce(const glm::vec3& posI, const glm::vec3& velI, float radiusI,
                                        const AABB& wallAABB,
                                        const Parameters& params);

    // 4. Resolución rígida de colisión Círculo-AABB (LearnOpenGL)
    // Previene solapamiento o atravesamiento de paredes bajo alta densidad o pánico
    bool resolveCircleAABBHardCollision(glm::vec3& agentPos, glm::vec3& agentVel,
                                        float agentRadius, const AABB& wallAABB);
}
