#pragma once

#include <vector>
#include <glm/glm.hpp>
#include "../core/Transform.h"
#include "../core/Camera.h"
#include "../core/Entity.h"
#include "../core/Ray.h"
#include "../core/Light.h"
#include "../core/Material.h"
#include "../core/ShadowMap.h"
#include "../core/Frustum.h"
#include "../nav/NavMesh.h"
#include "../nav/Avatar.h"
#include "../sim/Scenario.h"

#include <string>

struct GLFWwindow;
class Gizmo;
class CrowdSimulator;

// Estado de la sección de escenarios: el Inspector edita parámetros y emite solicitudes que main aplica
struct InspectorSim
{
    ScenarioParams edit;
    bool requestLoad{false};
    bool requestAlarm{false};
    bool requestExport{false};
    std::string exportStatus;
    std::vector<int> teamAgent;     // avatar i -> índice del agente en el simulador
    // Salida de color (sección 6): 1 = AgX, la transformada de vista con la que se modeló en Blender; 0 = gamma 2.2
    int toneMap{1};
    float exposureEV{1.3f};         // exposición en pasos (EV) como el panel Color Management de Blender
};

class Inspector
{
public:
    Inspector();
    ~Inspector();

    void init(GLFWwindow* window);
    void beginFrame();
    void render(std::vector<Entity*>& entities,
                int& selectedEntityIndex,
                Camera& camera,
                const glm::mat4& view,
                const glm::mat4& projection,
                int windowWidth,
                int windowHeight,
                double mouseX,
                double mouseY,
                const Ray& lastRay,
                bool lastRayHit,
                float lastHitDistance,
                const glm::vec3& lastHitPoint,
                bool& autoRotate,
                float& autoRotateSpeed,
                bool& showAABB,
                bool cursorCaptured,
                LightingModel& lightingModel,
                DirectionalLight& dirLight,
                std::vector<PointLight>& pointLights,
                SpotLight& spotLight,
                ShadowMap& shadowMap,
                EmergencyLighting& emergency,
                NavMesh* nav = nullptr,
                std::vector<Avatar>* avatars = nullptr,
                InspectorSim* simCtx = nullptr,
                float* flySpeedScale = nullptr,
                const char* navModeStr = nullptr,
                bool* showNavGraph = nullptr,
                Gizmo* gizmo = nullptr,
                bool* showSecondaryViewport = nullptr,
                bool* showNormals = nullptr,
                bool* showTangents = nullptr,
                bool* enableNormalMapping = nullptr,
                bool* enableRoughnessMapping = nullptr,
                bool* enableFrustumCulling = nullptr,
                const struct CullStatistics* cullStats = nullptr,
                bool* enableBlackout = nullptr,
                bool* enableGamma = nullptr,
                float* sceneVisibilityMetric = nullptr,
                CrowdSimulator* crowdSim = nullptr);
    void endFrame();
    void shutdown();

private:
    bool isInitialized;
    int selectedVertexIndex;
    glm::vec3 customVertex;
    bool useCustomVertex;
    bool useRayHitVertex;

    void drawMatrixTable(const char* label, const glm::mat4& mat);
};
