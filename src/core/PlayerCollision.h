#pragma once

#include <vector>
#include <string>
#include <fstream>
#include <cmath>
#include <algorithm>
#include <iostream>
#include <glm/glm.hpp>
#include "Entity.h"
#include "Ray.h"

/**
 * @brief Estructura AABB para colisionador físico de muros, tabiques y columnas.
 */
struct ColliderAABB
{
    glm::vec3 minPoint;
    glm::vec3 maxPoint;

    bool intersects(const glm::vec3& boxMin, const glm::vec3& boxMax) const
    {
        return (minPoint.x <= boxMax.x && maxPoint.x >= boxMin.x) &&
               (minPoint.y <= boxMax.y && maxPoint.y >= boxMin.y) &&
               (minPoint.z <= boxMax.z && maxPoint.z >= boxMin.z);
    }
};

/**
 * @brief Controlador físico de colisiones y locomoción del jugador en Primera Persona (FPS).
 *
 * Implementa:
 * 1. Carga de los 212 prismas AABB de muros extraídos del modelo arquitectónico oficial.
 * 2. Deslizamiento continuo contra muros (wall-sliding) desacoplando ejes horizontales X y Z.
 * 3. Detección y ascenso/descenso automático de escaleras 3D mediante raycast vertical al suelo.
 * 4. Modo Noclip alternable para vuelo libre de inspección técnica.
 */
class PlayerCollision
{
public:
    std::vector<ColliderAABB> wallColliders;
    std::vector<ColliderAABB> dynamicColliders;
    bool noclip{false};
    float playerRadius{0.28f}; // Radio cilíndrico del jugador (ancho de hombros ~56 cm)
    float playerHeight{1.75f}; // Altura anatómica completa
    float eyeHeight{1.65f};    // Nivel visual de ojos para cámara FPS

    void clearDynamicColliders()
    {
        dynamicColliders.clear();
    }

    void addDynamicCollider(const glm::vec3& minPt, const glm::vec3& maxPt)
    {
        dynamicColliders.push_back({
            glm::vec3(std::min(minPt.x, maxPt.x), std::min(minPt.y, maxPt.y), std::min(minPt.z, maxPt.z)),
            glm::vec3(std::max(minPt.x, maxPt.x), std::max(minPt.y, maxPt.y), std::max(minPt.z, maxPt.z))
        });
    }

    bool loadColliders(const std::string& path)
    {
        std::ifstream file(path);
        if (!file.is_open())
        {
            std::string fallback = "../" + path;
            file.open(fallback);
            if (!file.is_open())
            {
                std::cerr << "[PlayerCollision] No se pudo abrir: " << path << std::endl;
                return false;
            }
        }

        wallColliders.clear();
        std::string line;
        glm::vec3 curMin(0.0f), curMax(0.0f);
        bool hasMin = false, hasMax = false;
        while (std::getline(file, line))
        {
            size_t minPos = line.find("\"min\": [");
            if (minPos != std::string::npos)
            {
                float x, y, z;
                if (std::sscanf(line.c_str() + minPos + 8, "%f, %f, %f", &x, &y, &z) == 3)
                {
                    curMin = glm::vec3(x, y, z);
                    hasMin = true;
                }
            }
            size_t maxPos = line.find("\"max\": [");
            if (maxPos != std::string::npos)
            {
                float x, y, z;
                if (std::sscanf(line.c_str() + maxPos + 8, "%f, %f, %f", &x, &y, &z) == 3)
                {
                    curMax = glm::vec3(x, y, z);
                    hasMax = true;
                }
            }
            if (hasMin && hasMax)
            {
                wallColliders.push_back({
                    glm::vec3(std::min(curMin.x, curMax.x), std::min(curMin.y, curMax.y), std::min(curMin.z, curMax.z)),
                    glm::vec3(std::max(curMin.x, curMax.x), std::max(curMin.y, curMax.y), std::max(curMin.z, curMax.z))
                });
                hasMin = false;
                hasMax = false;
            }
        }
        std::cout << "[PlayerCollision] Cargados exitosamente " << wallColliders.size()
                  << " colisionadores fisicos de muros y obstaculos." << std::endl;
        return !wallColliders.empty();
    }

    bool checkCollision(const glm::vec3& footPos) const
    {
        // Se evalúa desde y+0.20m hasta la cabeza para no bloquearse con zócalos o peldaños
        glm::vec3 boxMin = footPos + glm::vec3(-playerRadius, 0.20f, -playerRadius);
        glm::vec3 boxMax = footPos + glm::vec3(playerRadius, playerHeight - 0.10f, playerRadius);

        for (const auto& col : wallColliders)
        {
            if (col.intersects(boxMin, boxMax))
            {
                return true;
            }
        }
        for (const auto& col : dynamicColliders)
        {
            if (col.intersects(boxMin, boxMax))
            {
                return true;
            }
        }
        return false;
    }

    float verticalVelocity{0.0f};

    /**
     * @brief Resuelve el movimiento de una entidad a nivel de pies (suelo).
     * Aplica deslizamiento sobre muros (wall-sliding) y snap continuo a rasante de escaleras y losas.
     */
    glm::vec3 resolveFootMovement(const glm::vec3& currentFootPos, const glm::vec3& deltaMove,
                                  const Entity* buildingEntity = nullptr, float deltaTime = 0.016f)
    {
        if (noclip)
        {
            return currentFootPos + deltaMove;
        }

        glm::vec3 footPos = currentFootPos;

        // 1. Deslizamiento horizontal independiente en X (Wall-Sliding)
        if (std::abs(deltaMove.x) > 1e-5f)
        {
            glm::vec3 testX = footPos + glm::vec3(deltaMove.x, 0.0f, 0.0f);
            if (!checkCollision(testX))
            {
                footPos.x = testX.x;
            }
        }

        // 2. Deslizamiento horizontal independiente en Z (Wall-Sliding)
        if (std::abs(deltaMove.z) > 1e-5f)
        {
            glm::vec3 testZ = footPos + glm::vec3(0.0f, 0.0f, deltaMove.z);
            if (!checkCollision(testZ))
            {
                footPos.z = testZ.z;
            }
        }

        // 3. Ascenso y descenso de escaleras y losas de piso mediante Ray Casting vertical continuo
        if (buildingEntity)
        {
            float targetY = 0.0f;
            bool groundFound = false;

            // Probe vertical directo bajo los pies
            Ray downRay(footPos + glm::vec3(0.0f, 0.80f, 0.0f), glm::vec3(0.0f, -1.0f, 0.0f));
            float tHit = 0.0f;
            glm::vec3 hitPoint(0.0f);
            if (buildingEntity->intersectRay(downRay, tHit, hitPoint, true) && tHit < 15.0f)
            {
                targetY = hitPoint.y;
                groundFound = true;
            }

            if (groundFound)
            {
                float diff = targetY - footPos.y;

                if (diff > 0.0f && diff <= 0.25f)
                {
                    // Subiendo peldaño de escalera o umbral: snap continuo inmediato
                    footPos.y = targetY;
                    verticalVelocity = 0.0f;
                }
                else if (diff > 0.25f && diff <= 0.40f)
                {
                    // Desnivel mayor (rampa o umbral alto): ascenso rápido
                    footPos.y = glm::mix(footPos.y, targetY, std::min(1.0f, deltaTime * 50.0f));
                    verticalVelocity = 0.0f;
                }
                else if (diff <= 0.0f && diff >= -0.70f)
                {
                    // Bajando peldaño de escalera: snap continuo inmediato para que los pies NUNCA floten
                    footPos.y = targetY;
                    verticalVelocity = 0.0f;
                }
                else if (diff < -0.70f)
                {
                    // Caída libre / vacío: gravedad física acelerada con velocidad descendente inicial
                    if (verticalVelocity >= 0.0f) verticalVelocity = -2.5f;
                    verticalVelocity -= 9.8f * deltaTime;
                    footPos.y += verticalVelocity * deltaTime;
                    if (footPos.y <= targetY)
                    {
                        footPos.y = targetY;
                        verticalVelocity = 0.0f;
                    }
                }
            }
        }

        // Límite inferior absoluto en Planta Baja (y = 0.0 m)
        if (footPos.y < 0.0f)
        {
            footPos.y = 0.0f;
        }

        return footPos;
    }

    /**
     * @brief Resuelve el movimiento de la cámara FPS a nivel de ojos.
     */
    glm::vec3 resolveMovement(const glm::vec3& currentEyePos, const glm::vec3& deltaMove,
                              const Entity* buildingEntity = nullptr, float deltaTime = 0.016f)
    {
        if (noclip)
        {
            return currentEyePos + deltaMove;
        }

        glm::vec3 footPos = currentEyePos - glm::vec3(0.0f, eyeHeight, 0.0f);
        glm::vec3 resolvedFoot = resolveFootMovement(footPos, deltaMove, buildingEntity, deltaTime);
        return resolvedFoot + glm::vec3(0.0f, eyeHeight, 0.0f);
    }
};
