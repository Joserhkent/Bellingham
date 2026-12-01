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
    bool noStep{false};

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

private:
    const glm::vec3* m_moveFrom{nullptr};   // origen del paso en curso (solo durante resolveFootMovement)
    static float overlapXZ(const ColliderAABB& c, const glm::vec3& bMin, const glm::vec3& bMax)
    {
        const float ox = std::min(c.maxPoint.x, bMax.x) - std::max(c.minPoint.x, bMin.x);
        const float oz = std::min(c.maxPoint.z, bMax.z) - std::max(c.minPoint.z, bMin.z);
        return std::max(0.0f, ox) * std::max(0.0f, oz);
    }

public:
    bool noclip{false};
    float playerRadius{0.22f}; // Radio cilíndrico del jugador optimizado para paso libre por puertas (GTA/Source style)
    float avatarBodyRadius{0.36f}; // Integrante con cuerpo visible: cubre manos y brazos (medido en test_avatar_pose); 0.6 m < puertas de 0.9 m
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
                    glm::vec3(std::max(curMin.x, curMax.x), std::max(curMin.y, curMax.y), std::max(curMin.z, curMax.z)),
                    line.find("\"no_step\": true") != std::string::npos
                });
                hasMin = false;
                hasMax = false;
            }
        }
        std::cout << "[PlayerCollision] Cargados exitosamente " << wallColliders.size()
                  << " colisionadores fisicos de muros y obstaculos." << std::endl;
        return !wallColliders.empty();
    }

    bool checkCollision(const glm::vec3& footPos, float bottomClearance = 0.28f, float stepLift = 0.0f) const
    {
        // Se evalúa desde y + bottomClearance hasta la cabeza para no bloquearse con zócalos o peldaños
        glm::vec3 boxMin = footPos + glm::vec3(-playerRadius, bottomClearance, -playerRadius);
        glm::vec3 boxMax = footPos + glm::vec3(playerRadius, playerHeight - 0.08f, playerRadius);
        // Si el movimiento parte de una posición que YA solapa un colisionador (p. ej. el integrante aparece pegado
        // a un marco de puerta con su caja de 0.36 m), ese colisionador solo bloquea si el paso lo hunde más:
        // se puede salir del solape pero no entrar más. Sin esto el integrante quedaba inmóvil con WASD.
        auto blocks = [&](const ColliderAABB& col) {
            const glm::vec3 lift(0.0f, col.noStep ? stepLift : 0.0f, 0.0f);
            const glm::vec3 targetMin = boxMin - lift;
            const glm::vec3 targetMax = boxMax - lift;
            if (!col.intersects(targetMin, targetMax)) return false;
            if (!m_moveFrom) return true;
            const glm::vec3 fMin = *m_moveFrom + glm::vec3(-playerRadius, bottomClearance, -playerRadius);
            const glm::vec3 fMax = *m_moveFrom + glm::vec3(playerRadius, playerHeight - 0.08f, playerRadius);
            if (!col.intersects(fMin, fMax)) return true;
            return overlapXZ(col, targetMin, targetMax) > overlapXZ(col, fMin, fMax) + 1e-7f;
        };
        for (const auto& col : wallColliders)
            if (blocks(col)) return true;
        for (const auto& col : dynamicColliders)
            if (blocks(col)) return true;
        return false;
    }

    float verticalVelocity{0.0f};
    bool isGrounded{true};
    bool isCrouched{false};
    float standingEyeHeight{1.65f};
    float crouchingEyeHeight{0.95f};
    float currentEyeHeight{1.65f};
    float standingPlayerHeight{1.75f};
    float crouchingPlayerHeight{1.05f};
    float jumpImpulse{3.0f}; // v0 = sqrt(2 g h) con h ≈ 0.46 m (salto vertical de una persona promedio)

    void jump(float impulse = -1.0f)
    {
        if (isGrounded && !noclip)
        {
            verticalVelocity = (impulse > 0.0f) ? impulse : jumpImpulse;
            isGrounded = false;
        }
    }

    void setCrouch(bool crouch)
    {
        isCrouched = crouch;
    }

    void toggleCrouch()
    {
        isCrouched = !isCrouched;
    }

    /**
     * @brief Resuelve el movimiento de una entidad a nivel de pies (suelo).
     * Aplica física estilo videojuego AAA (GTA Vice City / Quake): auto step-up para umbrales y desniveles,
     * deslizamiento continuo sobre muros (wall-sliding) y snap continuo a rasante de escaleras.
     */
    glm::vec3 resolveFootMovement(const glm::vec3& currentFootPos, const glm::vec3& deltaMove,
                                  const Entity* buildingEntity = nullptr, float deltaTime = 0.016f)
    {
        if (noclip)
        {
            return currentFootPos + deltaMove;
        }

        // Altura y AABB según estado de agachado
        playerHeight = isCrouched ? crouchingPlayerHeight : standingPlayerHeight;

        // Las pruebas de colisión de este paso toleran el solape que ya existía en el punto de partida
        struct MoveFromGuard { const glm::vec3*& r; ~MoveFromGuard() { r = nullptr; } } guard{ m_moveFrom };
        m_moveFrom = &currentFootPos;

        glm::vec3 footPos = currentFootPos;
        const float stepUpHeight = 0.38f; // Capacidad de superar umbrales y peldaños sin requerir salto

        // 1. Intento de desplazamiento horizontal directo completo
        glm::vec3 targetFull = footPos + glm::vec3(deltaMove.x, 0.0f, deltaMove.z);
        if (!checkCollision(targetFull))
        {
            footPos.x = targetFull.x;
            footPos.z = targetFull.z;
        }
        else
        {
            // Auto Step-Up si hay un obstáculo bajo en la dirección de avance
            glm::vec3 stepTarget = targetFull + glm::vec3(0.0f, stepUpHeight, 0.0f);
            bool canStepUp = false;
            if (!checkCollision(stepTarget, 0.10f, stepUpHeight))
            {
                if (buildingEntity)
                {
                    Ray probeRay(stepTarget + glm::vec3(0.0f, 0.40f, 0.0f), glm::vec3(0.0f, -1.0f, 0.0f));
                    float tHit = 0.0f;
                    glm::vec3 hitPoint(0.0f);
                    if (buildingEntity->intersectRay(probeRay, tHit, hitPoint, true) && tHit < 1.5f)
                    {
                        float diff = hitPoint.y - footPos.y;
                        if (diff >= -0.15f && diff <= stepUpHeight)
                        {
                            footPos.x = targetFull.x;
                            footPos.z = targetFull.z;
                            footPos.y = hitPoint.y;
                            canStepUp = true;
                        }
                    }
                }
            }

            if (!canStepUp)
            {
                // 2. Deslizamiento horizontal independiente en X (Wall-Sliding)
                if (std::abs(deltaMove.x) > 1e-5f)
                {
                    glm::vec3 testX = footPos + glm::vec3(deltaMove.x, 0.0f, 0.0f);
                    if (!checkCollision(testX))
                    {
                        footPos.x = testX.x;
                    }
                    else
                    {
                        // Step-up asistido en X
                        glm::vec3 testXUp = testX + glm::vec3(0.0f, stepUpHeight, 0.0f);
                        if (!checkCollision(testXUp, 0.10f, stepUpHeight))
                        {
                            footPos.x = testX.x;
                        }
                    }
                }

                // 3. Deslizamiento horizontal independiente en Z (Wall-Sliding)
                if (std::abs(deltaMove.z) > 1e-5f)
                {
                    glm::vec3 testZ = footPos + glm::vec3(0.0f, 0.0f, deltaMove.z);
                    if (!checkCollision(testZ))
                    {
                        footPos.z = testZ.z;
                    }
                    else
                    {
                        // Step-up asistido en Z
                        glm::vec3 testZUp = testZ + glm::vec3(0.0f, stepUpHeight, 0.0f);
                        if (!checkCollision(testZUp, 0.10f, stepUpHeight))
                        {
                            footPos.z = testZ.z;
                        }
                    }
                }
            }
        }

        // 3. Salto, Gravedad y Detección de Suelo
        if (buildingEntity)
        {
            float targetY = 0.0f;
            bool groundFound = false;

            // Probe vertical bajo los pies (desde 0.80m de altura)
            Ray downRay(footPos + glm::vec3(0.0f, 0.80f, 0.0f), glm::vec3(0.0f, -1.0f, 0.0f));
            float tHit = 0.0f;
            glm::vec3 hitPoint(0.0f);
            if (buildingEntity->intersectRay(downRay, tHit, hitPoint, true) && tHit < 20.0f)
            {
                targetY = hitPoint.y;
                groundFound = true;
            }

            if (groundFound)
            {
                // Si estamos en el aire (saltando con impulso vertical o cayendo al vacío)
                if (!isGrounded)
                {
                    verticalVelocity -= 9.81f * deltaTime; // Gravedad terrestre g = 9.81 m/s^2
                    footPos.y += verticalVelocity * deltaTime;

                    // Si está cayendo y alcanza o supera la cota de suelo, aterriza
                    if (verticalVelocity <= 0.0f && footPos.y <= targetY)
                    {
                        footPos.y = targetY;
                        verticalVelocity = 0.0f;
                        isGrounded = true;
                    }
                }
                else
                {
                    // En suelo firme: subir/bajar peldaños suavemente
                    float diff = targetY - footPos.y;
                    if (diff > 0.0f && diff <= 0.25f)
                    {
                        // Subiendo peldaño de escalera o umbral
                        footPos.y = targetY;
                        verticalVelocity = 0.0f;
                        isGrounded = true;
                    }
                    else if (diff > 0.25f && diff <= 0.40f)
                    {
                        // Desnivel mayor (rampa o umbral alto)
                        footPos.y = glm::mix(footPos.y, targetY, std::min(1.0f, deltaTime * 50.0f));
                        verticalVelocity = 0.0f;
                        isGrounded = true;
                    }
                    else if (diff <= 0.0f && diff >= -0.70f)
                    {
                        // Bajando peldaño de escalera: snap continuo inmediato para que los pies NUNCA floten
                        footPos.y = targetY;
                        verticalVelocity = 0.0f;
                        isGrounded = true;
                    }
                    else if (diff < -0.70f)
                    {
                        // Caída al vacío desde cornisa
                        isGrounded = false;
                        verticalVelocity = -1.5f;
                    }
                }
            }
        }

        if (footPos.y < 0.0f)
        {
            footPos.y = 0.0f;
            verticalVelocity = 0.0f;
            isGrounded = true;
        }

        return footPos;
    }

    /**
     * @brief Resuelve el movimiento de la cámara FPS a nivel de ojos con transición suave de agachado.
     */
    glm::vec3 resolveMovement(const glm::vec3& currentEyePos, const glm::vec3& deltaMove,
                              const Entity* buildingEntity = nullptr, float deltaTime = 0.016f)
    {
        if (noclip)
        {
            return currentEyePos + deltaMove;
        }

        float targetEyeHeight = isCrouched ? crouchingEyeHeight : standingEyeHeight;
        currentEyeHeight = glm::mix(currentEyeHeight, targetEyeHeight, std::min(1.0f, deltaTime * 18.0f));

        glm::vec3 footPos = currentEyePos - glm::vec3(0.0f, currentEyeHeight, 0.0f);
        glm::vec3 resolvedFoot = resolveFootMovement(footPos, deltaMove, buildingEntity, deltaTime);
        return resolvedFoot + glm::vec3(0.0f, currentEyeHeight, 0.0f);
    }
};
