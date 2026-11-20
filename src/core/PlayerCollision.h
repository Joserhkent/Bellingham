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
    bool noclip{false};
    float playerRadius{0.28f}; // Radio cilíndrico del jugador (ancho de hombros ~56 cm)
    float playerHeight{1.75f}; // Altura anatómica completa
    float eyeHeight{1.65f};    // Nivel visual de ojos para cámara FPS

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
        while (std::getline(file, line))
        {
            size_t minPos = line.find("\"min\": [");
            size_t maxPos = line.find("\"max\": [");
            if (minPos != std::string::npos && maxPos != std::string::npos)
            {
                float x1, y1, z1, x2, y2, z2;
                if (std::sscanf(line.c_str() + minPos + 8, "%f, %f, %f", &x1, &y1, &z1) == 3 &&
                    std::sscanf(line.c_str() + maxPos + 8, "%f, %f, %f", &x2, &y2, &z2) == 3)
                {
                    wallColliders.push_back({
                        glm::vec3(std::min(x1, x2), std::min(y1, y2), std::min(z1, z2)),
                        glm::vec3(std::max(x1, x2), std::max(y1, y2), std::max(z1, z2))
                    });
                }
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
        return false;
    }

    float verticalVelocity{0.0f};

    glm::vec3 resolveMovement(const glm::vec3& currentEyePos, const glm::vec3& deltaMove,
                              const Entity* buildingEntity = nullptr, float deltaTime = 0.016f)
    {
        if (noclip)
        {
            return currentEyePos + deltaMove;
        }

        glm::vec3 footPos = currentEyePos - glm::vec3(0.0f, eyeHeight, 0.0f);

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

        // 3. Ascenso y descenso de escaleras y losas de piso mediante Ray Casting vertical
        if (buildingEntity)
        {
            float targetY = 0.0f;
            bool groundFound = false;

            // Probe primario vertical desde la cintura
            Ray downRay(footPos + glm::vec3(0.0f, 0.80f, 0.0f), glm::vec3(0.0f, -1.0f, 0.0f));
            float tHit = 0.0f;
            glm::vec3 hitPoint(0.0f);
            if (buildingEntity->intersectRay(downRay, tHit, hitPoint, true) && tHit < 15.0f)
            {
                targetY = hitPoint.y;
                groundFound = true;
            }

            // Probe secundario adelantado si nos estamos moviendo (para anticipar peldaños y no quedar flotando)
            if (glm::length(deltaMove) > 1e-4f)
            {
                glm::vec3 probePos = footPos + glm::normalize(deltaMove) * 0.18f + glm::vec3(0.0f, 0.80f, 0.0f);
                Ray probeRay(probePos, glm::vec3(0.0f, -1.0f, 0.0f));
                float tProbe = 0.0f;
                glm::vec3 hitProbe(0.0f);
                if (buildingEntity->intersectRay(probeRay, tProbe, hitProbe, true) && tProbe < 15.0f)
                {
                    float fDiff = hitProbe.y - footPos.y;
                    if (std::abs(fDiff) < 0.45f)
                    {
                        if (groundFound)
                        {
                            // Solo para subir escalones se anticipa con el probe frontal
                            if (fDiff > 0.0f && fDiff <= 0.35f)
                            {
                                targetY = std::max(targetY, hitProbe.y);
                            }
                        }
                        else
                        {
                            targetY = hitProbe.y;
                            groundFound = true;
                        }
                    }
                }
            }

            if (groundFound)
            {
                float diff = targetY - footPos.y;

                if (diff > 0.0f && diff <= 0.35f)
                {
                    // Subiendo peldaño de escalera o umbral
                    footPos.y = glm::mix(footPos.y, targetY, std::min(1.0f, deltaTime * 25.0f));
                    verticalVelocity = 0.0f;
                }
                else if (diff <= 0.0f && diff >= -0.45f)
                {
                    // Bajando peldaño de escalera: snap continuo inmediato para no flotar
                    footPos.y = targetY;
                    verticalVelocity = 0.0f;
                }
                else if (diff < -0.45f)
                {
                    // Caída libre / vacío: gravedad física acelerada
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

        return footPos + glm::vec3(0.0f, eyeHeight, 0.0f);
    }
};
