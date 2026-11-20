#include "SocialForce.h"
#include <cmath>
#include <algorithm>

namespace SFM
{
    glm::vec3 computeDesiredVelocityForce(float mass, const glm::vec3& currentVel,
                                          const glm::vec3& desiredDir, float desiredSpeed,
                                          float tau)
    {
        if (tau <= 1e-4f) tau = 0.5f;

        // Movimiento en plano XZ
        glm::vec3 v0 = desiredDir * desiredSpeed;
        v0.y = currentVel.y; // Preservar cota vertical de escaleras / desniveles

        glm::vec3 f0 = mass * (v0 - currentVel) / tau;
        f0.y = 0.0f; // Fuerza social aplicada puramente al desplazamiento horizontal
        return f0;
    }

    glm::vec3 computeAgentRepulsionForce(const glm::vec3& posI, const glm::vec3& velI, float radiusI,
                                         const glm::vec3& posJ, const glm::vec3& velJ, float radiusJ,
                                         const glm::vec3& desiredDirI,
                                         const Parameters& params)
    {
        // Solo interactúan peatones en el mismo nivel / piso (diferencia vertical < 1.2 m)
        if (std::abs(posI.y - posJ.y) > 1.2f)
        {
            return glm::vec3(0.0f);
        }

        // Vector relativo en plano XZ de j a i
        glm::vec3 diff = posI - posJ;
        diff.y = 0.0f;

        float dist = glm::length(diff);
        if (dist < 1e-4f)
        {
            // Posiciones prácticamente coincidentes: pequeña perturbación asimétrica
            return glm::vec3(params.A * 0.5f, 0.0f, params.A * 0.5f);
        }

        glm::vec3 n_ij = diff / dist; // Vector normal unitario de j hacia i
        float r_ij = radiusI + radiusJ;

        // Ponderación de anisotropía visual: mayor reacción ante obstáculos/personas en el cono visual frontal
        float cosPhi = -glm::dot(n_ij, desiredDirI);
        float w = params.lambda + (1.0f - params.lambda) * (0.5f * (1.0f + cosPhi));

        // Fuerza de repulsión psicológica/social (Helbing 1995)
        float f_social = params.A * std::exp((r_ij - dist) / params.B) * w;

        // Fuerzas físicas de contacto corporal y fricción si hay compresión (dist < r_ij)
        float f_contact = 0.0f;
        glm::vec3 f_friction(0.0f);

        if (dist < r_ij)
        {
            float compression = r_ij - dist;
            f_contact = params.k * compression;

            // Dirección tangencial perpendicular a n_ij
            glm::vec3 t_ij(-n_ij.z, 0.0f, n_ij.x);
            glm::vec3 deltaV = velJ - velI;
            float deltaVt = glm::dot(deltaV, t_ij);

            f_friction = params.kappa * compression * deltaVt * t_ij;
        }

        glm::vec3 totalForce = (f_social + f_contact) * n_ij + f_friction;
        totalForce.y = 0.0f;
        return totalForce;
    }

    glm::vec3 computeWallRepulsionForce(const glm::vec3& posI, const glm::vec3& velI, float radiusI,
                                        const AABB& wallAABB,
                                        const Parameters& params)
    {
        // Verificar si la cota vertical del agente interseca la altura del muro
        if (posI.y + 1.8f < wallAABB.min.y || posI.y > wallAABB.max.y)
        {
            return glm::vec3(0.0f);
        }

        // Punto más cercano en el volumen AABB al centro del agente en el plano horizontal
        glm::vec3 closest(
            std::clamp(posI.x, wallAABB.min.x, wallAABB.max.x),
            posI.y,
            std::clamp(posI.z, wallAABB.min.z, wallAABB.max.z)
        );

        glm::vec3 diff = posI - closest;
        diff.y = 0.0f;

        float dist = glm::length(diff);
        if (dist < 1e-4f)
        {
            // El agente está dentro o en la cara del AABB: empujar perpendicular a la cara más cercana
            glm::vec3 outDir(0.0f);
            float dMinX = std::abs(posI.x - wallAABB.min.x);
            float dMaxX = std::abs(posI.x - wallAABB.max.x);
            float dMinZ = std::abs(posI.z - wallAABB.min.z);
            float dMaxZ = std::abs(posI.z - wallAABB.max.z);

            float minDist = std::min({dMinX, dMaxX, dMinZ, dMaxZ});
            if (minDist == dMinX) outDir = glm::vec3(-1.0f, 0.0f, 0.0f);
            else if (minDist == dMaxX) outDir = glm::vec3(1.0f, 0.0f, 0.0f);
            else if (minDist == dMinZ) outDir = glm::vec3(0.0f, 0.0f, -1.0f);
            else outDir = glm::vec3(0.0f, 0.0f, 1.0f);

            return outDir * (params.A_wall + params.k * radiusI);
        }

        // Solo influye si la pared está dentro del rango de acción
        if (dist > radiusI + params.B_wall * 5.0f)
        {
            return glm::vec3(0.0f);
        }

        glm::vec3 n_iW = diff / dist;

        // Repulsión psicológica del muro
        float f_social = params.A_wall * std::exp((radiusI - dist) / params.B_wall);

        // Contacto físico y fricción tangencial si roza la pared
        float f_contact = 0.0f;
        glm::vec3 f_friction(0.0f);

        if (dist < radiusI)
        {
            float compression = radiusI - dist;
            f_contact = params.k * compression;

            glm::vec3 t_iW(-n_iW.z, 0.0f, n_iW.x);
            float vt = glm::dot(velI, t_iW);
            f_friction = -params.kappa * compression * vt * t_iW;
        }

        glm::vec3 totalForce = (f_social + f_contact) * n_iW + f_friction;
        totalForce.y = 0.0f;
        return totalForce;
    }

    bool resolveCircleAABBHardCollision(glm::vec3& agentPos, glm::vec3& agentVel,
                                        float agentRadius, const AABB& wallAABB)
    {
        // Chequeo de cota vertical del cuerpo cilíndrico
        if (agentPos.y + 1.8f < wallAABB.min.y || agentPos.y > wallAABB.max.y)
        {
            return false;
        }

        // Resolución LearnOpenGL (In-Practice/2D-Game/Collisions/Collision-resolution)
        // Punto más cercano de la AABB al centro del círculo
        glm::vec2 circleCenter(agentPos.x, agentPos.z);
        glm::vec2 aabbMin(wallAABB.min.x, wallAABB.max.x < wallAABB.min.x ? wallAABB.min.x : wallAABB.min.x);
        glm::vec2 aabbMax(wallAABB.max.x, wallAABB.max.z);

        glm::vec2 closestPoint(
            std::clamp(circleCenter.x, wallAABB.min.x, wallAABB.max.x),
            std::clamp(circleCenter.y, wallAABB.min.z, wallAABB.max.z)
        );

        glm::vec2 diff = circleCenter - closestPoint;
        float dist = glm::length(diff);

        if (dist < agentRadius)
        {
            glm::vec2 n(0.0f, 1.0f);
            float penetration = 0.0f;
            if (dist > 1e-4f)
            {
                n = diff / dist;
                penetration = agentRadius - dist;
            }
            else
            {
                // Dentro de la caja: hallar el eje con menor penetración para expulsar
                float dMinX = std::abs(circleCenter.x - wallAABB.min.x);
                float dMaxX = std::abs(circleCenter.x - wallAABB.max.x);
                float dMinZ = std::abs(circleCenter.y - wallAABB.min.z);
                float dMaxZ = std::abs(circleCenter.y - wallAABB.max.z);
                float m = std::min({dMinX, dMaxX, dMinZ, dMaxZ});
                if (m == dMinX) n = glm::vec2(-1.0f, 0.0f);
                else if (m == dMaxX) n = glm::vec2(1.0f, 0.0f);
                else if (m == dMinZ) n = glm::vec2(0.0f, -1.0f);
                else n = glm::vec2(0.0f, 1.0f);

                penetration = m + agentRadius;
            }

            agentPos.x += n.x * penetration;
            agentPos.z += n.y * penetration;

            // Anular la componente de velocidad hacia adentro de la pared
            glm::vec2 velXZ(agentVel.x, agentVel.z);
            float vDotN = glm::dot(velXZ, n);
            if (vDotN < 0.0f)
            {
                velXZ -= vDotN * n;
                agentVel.x = velXZ.x;
                agentVel.z = velXZ.y;
            }
            return true;
        }
        return false;
    }
}
