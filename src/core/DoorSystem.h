#pragma once

#include <vector>
#include <string>
#include <memory>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include "Shader.h"
#include "Model.h"
#include "PlayerCollision.h"

enum class DoorState
{
    CLOSED,
    OPENING,
    OPEN,
    CLOSING
};

struct DoorLeaf
{
    std::string name;
    std::string portalId;
    int floor{1};
    glm::vec3 hinge{0.0f};      // Coordenadas OpenGL (Y up, -Z forward)
    float targetOpenAngle{1.50f}; // Radianes de apertura completa
    float currentAngle{0.0f};    // 0.0 = Cerrada
    float sign{1.0f};           // +1.0 o -1.0 según la hoja
    float width{0.938f};
    float height{2.55f};
    float initialYaw{0.0f};     // 0.0 para puertas en eje X, 1.570796f para puertas en eje Z
    bool isDouble{false};
};

struct DoorPortal
{
    std::string id;
    std::string displayName;
    int floor{1};
    glm::vec3 centerPos{0.0f};
    DoorState state{DoorState::CLOSED};
    float animProgress{0.0f};   // 0.0 = cerrada, 1.0 = abierta
    std::vector<size_t> leafIndices;
    glm::vec3 closedMin{0.0f};
    glm::vec3 closedMax{0.0f};
    bool locked{false};          // bloqueada por orden (voz/interfaz): cerrada y sin interacción
    float autoCloseTimer{0.0f};  // cierre automático tras el paso de agentes
    bool autoOpened{false};
};

/**
 * @brief Sistema interactivo de puertas arquitectónicas inspirado en mecánicas de videojuegos
 * (Resident Evil, Half-Life, Amnesia).
 *
 * Características:
 * 1. Todas las puertas inician CERRADAS por defecto.
 * 2. Detección en rango de interacción (radio ~2.8m y ángulo de vista).
 * 3. Apertura y cierre suave con interpolación easeInOut (cinemática realista de bisagra).
 * 4. Animación sincronizada para puertas de doble hoja (ambas hojas se abren en direcciones opuestas).
 * 5. Colisiones dinámicas: cuando están cerradas bloquean el paso físico del jugador;
 *    al abrirse liberan el umbral permitiendo el paso.
 */
class DoorSystem
{
public:
    std::vector<DoorLeaf> leaves;
    std::vector<DoorPortal> portals;
    std::unique_ptr<Model> doorModel;

    int hoveredPortalIndex{-1};
    float hoveredDistance{999.0f};

    DoorSystem();
    ~DoorSystem();

    bool init(const std::string& doorsJsonPath, const std::string& roomsJsonPath);
    void update(float dt, const glm::vec3& playerEyePos, const glm::vec3& playerFront, PlayerCollision& playerCollision);
    void draw(const Shader& shader) const;
    void drawShadow(const Shader& shadowShader) const;

    bool toggleNearestPortal();
    bool togglePortal(int portalIndex);
    // Apertura automática al paso de los agentes simulados (las puertas de la malla son transitables)
    // holdOpen: durante una emergencia las puertas que se abrieron quedan abiertas (vía de evacuación despejada);
    // fuera de emergencia se cierran solas 3 s después del paso del último agente.
    void autoOpenForAgents(const std::vector<glm::vec3>& agentPositions, float dt, float radius = 1.4f, bool holdOpen = false);
    bool setPortalLocked(const std::string& portalId, bool locked);
    int findPortal(const std::string& portalId) const;

    bool hasHoveredPortal() const { return hoveredPortalIndex >= 0; }
    std::string getHoveredPortalPrompt() const;
    int getHoveredPortalIndex() const { return hoveredPortalIndex; }

private:
    void updateDynamicColliders(PlayerCollision& playerCollision) const;
};
