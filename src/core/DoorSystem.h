#pragma once

#include <vector>
#include <string>
#include <memory>
#include <map>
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

// Uso de cada puerta, como en el pabellón real: el estado inicial depende de quién ocupa el ambiente
enum class DoorPolicy
{
    KeepClosed,   // aula en clase, oficina ocupada o acceso secundario: cerrada; se abre solo para quien la cruza
    KeepOpen      // aula libre con la puerta abierta o acceso principal en horario: queda abierta
};

// Agente que puede necesitar una puerta: posición y tramo de su ruta A* que tiene por delante
struct DoorTraffic
{
    glm::vec3 position{0.0f};
    std::vector<glm::vec3> ahead;   // próximos waypoints de su ruta (vacío si está quieto)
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
    // Vano real (no la bisagra): centro, eje a lo ancho y semiancho, para saber quién lo cruza
    glm::vec3 doorwayCenter{0.0f};
    glm::vec3 doorwayAxis{1.0f, 0.0f, 0.0f};
    float halfWidth{0.47f};
    std::string roomId;          // ambiente al que da la puerta ("" = acceso o hall)
    std::string roomType;        // classroom, lab, office... (rooms.json)
    DoorPolicy policy{DoorPolicy::KeepClosed};
    std::string usage;           // "en clase", "libre", "ocupada", "acceso": se muestra al acercarse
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
    std::unique_ptr<Model> terraceGateModel;
    std::unique_ptr<Model> mainEntranceModel;

    int hoveredPortalIndex{-1};
    float hoveredDistance{999.0f};

    DoorSystem();
    ~DoorSystem();

    bool init(const std::string& doorsJsonPath, const std::string& roomsJsonPath);
    void update(float dt, const glm::vec3& playerEyePos, const glm::vec3& playerFront, PlayerCollision& playerCollision);
    void draw(const Shader& shader) const;
    void drawShadow(const Shader& shadowShader) const;
    void drawGlass(const Shader& shader, const glm::vec3& eye) const;

    bool toggleNearestPortal();
    bool togglePortal(int portalIndex);
    // Apertura automática al paso de los agentes simulados (las puertas de la malla son transitables)
    // holdOpen: durante una emergencia las puertas que se abrieron quedan abiertas (vía de evacuación despejada);
    // fuera de emergencia se cierran solas 3 s después del paso del último agente.
    // Solo se abre para quien la CRUZA: su ruta pasa por el vano en los próximos ~3 m, o está parado en el umbral.
    // Pasar al lado por el pasillo no la abre. El integrante en control manual no entra aquí: abre con [E].
    bool blocksAgentStep(const glm::vec3& from, const glm::vec3& to, float radius) const;
    void autoOpenForAgents(const std::vector<DoorTraffic>& traffic, float dt, bool holdOpen = false);
    // Estado inicial según la ocupación del escenario: aula con gente en clase -> cerrada; aula libre ->
    // abierta o cerrada (sorteo reproducible con la semilla); acceso principal abierto, secundarios cerrados.
    void applyOccupancy(const std::map<std::string, int>& occupantsByRoom, unsigned seed);
    bool setPortalLocked(const std::string& portalId, bool locked);
    int findPortal(const std::string& portalId) const;

    // Cuerpos (pies de integrantes y agentes) que la hoja no puede atravesar: si uno queda en su recorrido, la
    // hoja se detiene al tocarlo, como una puerta real, y sigue cuando la persona se aparta
    // 'people' (los integrantes) frenan la hoja al abrir y al cerrar; 'closeOnly' (agentes que la cruzan sin
    // esperar a que termine de abrirse) solo impiden que se cierre sobre ellos.
    void setBodies(std::vector<glm::vec3> people, std::vector<glm::vec3> closeOnly = {}, float radius = 0.22f,
                   float closeOnlyRadius = 0.22f)
    {
        bodies = std::move(people); bodiesCloseOnly = std::move(closeOnly); bodyRadius = radius; otherBodyRadius = closeOnlyRadius;
    }
    // Holgura mínima entre la hoja (con este ángulo) y los cuerpos; negativa = la atraviesa
    float leafBodyGap(const DoorLeaf& leaf, float angle, bool includeCloseOnly = true) const;

    bool hasHoveredPortal() const { return hoveredPortalIndex >= 0; }
    std::string getHoveredPortalPrompt() const;
    int getHoveredPortalIndex() const { return hoveredPortalIndex; }

private:
    const Model& modelForLeaf(const DoorLeaf& leaf) const;
    std::unique_ptr<Model> labDoorModel;
    std::unique_ptr<Model> secretariaDoorModel;
    std::unique_ptr<Model> postLabADoorModel;
    std::unique_ptr<Model> techniciansDoorModel;
    std::unique_ptr<Model> corridorFrameModel;
    std::unique_ptr<Model> labDoorGlassModel;
    std::unique_ptr<Model> corridorGlassModel;
    std::unique_ptr<Model> corridorFixedGlass;
    bool collidersDirty{false};   // el estado cambió sin animación (applyOccupancy)
    std::vector<glm::vec3> bodies, bodiesCloseOnly;
    float bodyRadius{0.22f};
    float otherBodyRadius{0.22f};
    void updateDynamicColliders(PlayerCollision& playerCollision) const;
};
