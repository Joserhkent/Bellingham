#pragma once

// Estado compartido de la aplicación. GLFW solo admite callbacks libres (sin objeto), así que lo que tocan los
// callbacks, el HUD y el bucle principal vive aquí, en un único sitio, en lugar de repartido por main.cpp.
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>

#include <functional>
#include <string>
#include <vector>

#include "../core/Camera.h"
#include "../core/DoorSystem.h"
#include "../core/Entity.h"
#include "../core/Light.h"
#include "../core/Material.h"
#include "../core/PlayerCollision.h"
#include "../core/Ray.h"
#include "../nav/Avatar.h"
#include "../nav/NavMesh.h"
#include "../sim/CrowdSimulator.h"
#include "../ui/Gizmo.h"
#include "../ui/Inspector.h"
#include "../voice/VoicePipeline.h"
#include "CommandExecutor.h"

namespace app
{
    inline constexpr unsigned int SCR_WIDTH = 1280;
    inline constexpr unsigned int SCR_HEIGHT = 720;
    inline constexpr double DRAG_THRESHOLD_PX = 4.0;
    inline constexpr float kEyeHeight = 1.60f;

    // ---------------------------------------------------------------- estado global (callbacks de GLFW)
    inline Camera camera(glm::vec3(43.0f, 28.0f, 30.0f), glm::vec3(0.0f, 1.0f, 0.0f), -90.0f, -30.0f);
    inline LightingModel lightingModel = LightingModel::BLINN_PHONG;
    inline DirectionalLight dirLight;
    inline std::vector<PointLight> pointLights;
    inline SpotLight spotLight;
    inline EmergencyLighting emergency;
    inline LightingControl lights;
    inline Gizmo gizmo;

    enum class NavMode { Idle, Look, Orbit, Pan, FPS, DraggingGizmo };
    inline NavMode navMode = NavMode::Idle;
    inline bool lmbDown = false, lmbDragging = false;
    inline double lmbPressX = 0.0, lmbPressY = 0.0;
    inline glm::vec3 orbitPivot(0.0f);
    inline float orbitDistance = 5.0f;
    inline float flySpeedScale = 1.0f;
    inline float lastX = SCR_WIDTH / 2.0f, lastY = SCR_HEIGHT / 2.0f;
    inline double currentMouseX = lastX, currentMouseY = lastY;
    inline bool firstMouse = true;
    inline bool cursorCaptured = false;
    inline float deltaTime = 0.0f;

    // Visualización
    inline bool showNav = false, showNavCells = false, showSecondaryViewport = true, showNormals = false, showTangents = false;
    inline bool enableNormalMapping = true, enableRoughnessMapping = true, enableVignette = true, enableFrustumCulling = true;
    inline bool showInspector = false, showGameHUD = true, showVoice = false, showHelp = false, showTeacher = false, hideRoof = false, showAABB = false, showCrowd = true;
    inline bool autoRotate = false;
    inline float autoRotateSpeed = 35.0f;
    inline int activeFloorView = 4;

    // Selección (ray casting)
    inline int selectedEntityIndex = -1;
    inline Ray lastRay;
    inline bool lastRayHit = false;
    inline float lastHitDistance = 0.0f;
    inline glm::vec3 lastHitPoint(0.0f);
    inline std::vector<Entity*> g_Entities;
    inline Entity::HitInfo g_pickHit;   // copia del triángulo elegido (lastHit lo sobrescriben otras consultas, p.ej. la cámara)
    inline Entity* g_pBuildingEntity = nullptr;

    // Integrantes
    inline std::vector<Avatar>* g_pAvatars = nullptr;
    inline std::vector<int> g_teamAgent;           // avatar i -> agente del simulador
    inline bool g_manualControl = false;           // el integrante seguido lo maneja el usuario (WASD)
    inline PlayerCollision g_PlayerCollision;
    inline CrowdSimulator* g_pSim = nullptr;
    inline NavMesh* g_pNav = nullptr;
    inline DoorSystem* g_pDoors = nullptr;
    inline VoicePipeline* g_pVoice = nullptr;
    inline bool g_requestChat = false;              // [H]: el integrante activo conversa con el más cercano
    inline GLFWwindow* g_Window = nullptr;

    // Prueba final: el docente coloca una emergencia "no anunciada" o modifica un obstáculo con un clic
    enum class PlaceMode { None, Fire, Earthquake, Obstacle, MoveObstacle };
    inline PlaceMode g_placeMode = PlaceMode::None;
    inline std::string g_placeMsg;
    inline std::function<void()> g_onObstaclesChanged;

    inline float g_bobPhase = 0.0f;

    struct SeatInfo
    {
        std::string name, type;          // type: desk | teacher | bench
        glm::vec3 pos{0.0f};             // centro de la superficie del asiento (mundo)
        float seatHeight{0.45f};
        bool hasFacing{false};
        glm::vec3 facing{0.0f, 0.0f, -1.0f};    // hacia el tablero (carpetas y escritorios)
        glm::vec3 benchAxis{1.0f, 0.0f, 0.0f};  // eje largo (bancas: el lado lo decide quien se sienta)
    };
    inline std::vector<SeatInfo> g_Seats;
    inline const InspectorSim* g_pDisplay = nullptr;   // salida de color (AgX / exposición) editada en el Inspector
    inline float g_fpsAvg = 0.0f;   // media móvil que ignora pausas > 0.25 s (carga de modelos, escritura de capturas)
    inline std::string g_notice;
    inline float g_noticeTimer = 0.0f;
}
