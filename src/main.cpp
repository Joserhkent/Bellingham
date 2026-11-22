#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <memory>
#include <cmath>
#include <imgui.h>

#include "core/Shader.h"
#include "core/Camera.h"
#include "core/Transform.h"
#include "core/CubeMesh.h"
#include "core/Model.h"
#include "core/Entity.h"
#include "core/Ray.h"
#include "core/AABBRenderer.h"
#include "core/Light.h"
#include "core/Material.h"
#include "core/ShadowMap.h"
#include "core/TextureGenerator.h"
#include "core/MathPipeline.h"
#include "nav/NavGraph.h"
#include "nav/Avatar.h"
#include "sim/CrowdSimulator.h"
#include "ui/Inspector.h"
#include "ui/Gizmo.h"
#include "core/Frustum.h"
#include "core/PlayerCollision.h"
#include "core/DoorSystem.h"
#include "core/ParticleSystem.h"
#include "core/VoiceSystem.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb/stb_image_write.h>

// Dimensiones iniciales de la ventana
const unsigned int SCR_WIDTH = 1280;
const unsigned int SCR_HEIGHT = 720;

// Estado global de la cámara
Camera camera(glm::vec3(0.0f, 16.0f, 32.0f), glm::vec3(0.0f, 1.0f, 0.0f), -90.0f, -25.0f);

// Estado del Sistema de Iluminación y Sombras (Etapa 5 / Fase 1)
LightingModel lightingModel = LightingModel::BLINN_PHONG;
DirectionalLight dirLight;
std::vector<PointLight> pointLights;
SpotLight spotLight;
EmergencyLighting emergency;
bool showNavGraph = true;
static std::vector<Avatar>* g_pAvatars = nullptr;
static CrowdSimulator* g_pCrowdSim = nullptr;
static NavGraph* g_pNavGraph = nullptr;
static DoorSystem* g_pDoorSystem = nullptr;
static ParticleSystem* g_pParticleSystem = nullptr;
static VoiceSystem* g_pVoiceSystem = nullptr;
static GLFWwindow* g_Window = nullptr;

// Opciones de visualización y depuración de la Fase 2
bool showSecondaryViewport = true;
bool showNormals = false;
bool showTangents = false;
bool enableNormalMapping = true;
bool enableRoughnessMapping = true;
bool enableVignette = true;
bool flashlightOn = false;

// Estado del Game HUD y Corte Arquitectónico (Requerimiento de usuario)
bool showInspector = false;      // Oculto por defecto para vista limpia; F1 para docente
bool showGameHUD = true;         // Interfaz de juego limpia y moderna
bool hideRoof = false;           // Modo corte de azotea (permite ver interiores desde arriba); tecla T
bool enableBlackout = false;     // Corte de energía; tecla B
bool enableFrustumCulling = true;
int activeFloorView = 4;         // 1: Piso 1, 2: Piso 2, 3: Piso 3, 4: Exterior

// Instancia de Gizmos Propios 3D (Fase 2.d)
Gizmo gizmo;

// =============================================================================
// SISTEMA DE NAVEGACIÓN Y CONTROL 3D PROFESIONAL (ETAPA 6 / FASE 1 & 2)
// =============================================================================
enum class NavMode { Idle, Look, Orbit, Pan, FPS, DraggingGizmo };
static NavMode navMode = NavMode::Idle;
static bool lmbDown = false, lmbDragging = false;
static double lmbPressX = 0.0, lmbPressY = 0.0;
static glm::vec3 orbitPivot(0.0f);
static float orbitDistance = 5.0f;
static float flySpeedScale = 1.0f;
constexpr double DRAG_THRESHOLD_PX = 4.0;

static const char* getNavModeName(NavMode m)
{
    switch (m)
    {
    case NavMode::Idle: return "Idle (Seleccion / Orbitar)";
    case NavMode::Look: return "Look (Fly-Look)";
    case NavMode::Orbit: return "Orbit (Orbitando Objeto)";
    case NavMode::Pan: return "Pan (Desplazamiento Lateral)";
    case NavMode::FPS: return "FPS (Camara Primera Persona)";
    case NavMode::DraggingGizmo: return "Gizmo Drag (Transformando Objeto)";
    default: return "Desconocido";
    }
}

// Control de entrada del ratón
float lastX = SCR_WIDTH / 2.0f;
float lastY = SCR_HEIGHT / 2.0f;
double currentMouseX = lastX;
double currentMouseY = lastY;
bool firstMouse = true;
bool cursorCaptured = false;

// Estado de selección y Ray Casting
int selectedEntityIndex = -1; // -1: Sin seleccion por defecto (elimina resaltados amarillos indeseados)
Ray lastRay;
bool lastRayHit = false;
float lastHitDistance = 0.0f;
glm::vec3 lastHitPoint(0.0f);
bool showAABB = false;        // F2: Cajas AABB ocultas por defecto para estetica limpia

// Controlador de colisiones físicas de jugador y locomoción arquitectónica
static PlayerCollision g_PlayerCollision;
static Entity* g_pBuildingEntity = nullptr;

struct SeatInfo {
    std::string name;
    std::string type;
    glm::vec3 pos{0.0f};
    float yaw{0.0f};
    float seatHeight{0.45f};
};
static std::vector<SeatInfo> g_Seats;
static std::string g_seatNotification = "";
static float g_seatNotificationTimer = 0.0f;

static void loadSeats(const std::string& path)
{
    g_Seats.clear();
    std::ifstream f(path);
    if (!f.is_open()) f.open("../" + path);
    if (!f.is_open()) return;

    std::stringstream buffer;
    buffer << f.rdbuf();
    std::string content = buffer.str();

    size_t pos = 0;
    while ((pos = content.find('{', pos)) != std::string::npos)
    {
        size_t endObj = content.find('}', pos);
        if (endObj == std::string::npos) break;
        std::string objStr = content.substr(pos, endObj - pos + 1);

        SeatInfo seat;
        size_t nPos = objStr.find("\"name\":");
        if (nPos != std::string::npos)
        {
            size_t q1 = objStr.find('"', nPos + 7);
            if (q1 != std::string::npos)
            {
                size_t q2 = objStr.find('"', q1 + 1);
                if (q2 != std::string::npos) seat.name = objStr.substr(q1 + 1, q2 - q1 - 1);
            }
        }
        size_t tPos = objStr.find("\"type\":");
        if (tPos != std::string::npos)
        {
            size_t q1 = objStr.find('"', tPos + 7);
            if (q1 != std::string::npos)
            {
                size_t q2 = objStr.find('"', q1 + 1);
                if (q2 != std::string::npos) seat.type = objStr.substr(q1 + 1, q2 - q1 - 1);
            }
        }
        size_t yPos = objStr.find("\"yaw\":");
        if (yPos != std::string::npos)
        {
            seat.yaw = static_cast<float>(std::atof(objStr.c_str() + yPos + 6));
        }
        size_t pPos = objStr.find("\"pos\":");
        if (pPos != std::string::npos)
        {
            size_t bOpen = objStr.find('[', pPos);
            size_t bClose = objStr.find(']', bOpen);
            if (bOpen != std::string::npos && bClose != std::string::npos)
            {
                std::string arr = objStr.substr(bOpen + 1, bClose - bOpen - 1);
                for (char& c : arr) if (c == ',' || c == '\n' || c == '\r') c = ' ';
                std::stringstream ss(arr);
                float px = 0.0f, py = 0.0f, pz = 0.0f;
                if (ss >> px >> py >> pz)
                {
                    seat.pos = glm::vec3(px, py, pz);
                    if (!seat.name.empty()) g_Seats.push_back(seat);
                }
            }
        }
        pos = endObj + 1;
    }
    std::cout << "[Seats] Cargados " << g_Seats.size() << " asientos interactivos (bancas y carpetas).\n";
}

// Control de animación
bool autoRotate = false;
float autoRotateSpeed = 35.0f; // grados por segundo

// Control de tiempo entre fotogramas
float deltaTime = 0.0f;
float lastFrame = 0.0f;

// Puntero global a las entidades para el callback de click
std::vector<Entity*> g_Entities;

// Prototipos de funciones
void framebuffer_size_callback(GLFWwindow* window, int width, int height);
void window_focus_callback(GLFWwindow* window, int focused);
void mouse_callback(GLFWwindow* window, double xpos, double ypos);
void mouse_button_callback(GLFWwindow* window, int button, int action, int mods);
void scroll_callback(GLFWwindow* window, double xoffset, double yoffset);
void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods);
void processInput(GLFWwindow* window);
void performRaycastSelection(int windowWidth, int windowHeight, const glm::mat4& view, const glm::mat4& projection);
void glfw_error_callback(int error, const char* description);
static void setCursorMode(GLFWwindow* window, bool captured);
static void setNavMode(GLFWwindow* w, NavMode m);
static void captureScreenshot(const std::string& path, int width, int height);
static float normalizeAngle(float angle);
static void drawFrustumWireframe(const std::vector<glm::vec3>& corners, const glm::vec3& camPos, const glm::mat4& view, const glm::mat4& proj, const Shader& lineShader);
static void drawEntityNormalsAndTangents(const Entity* entity, const glm::mat4& view, const glm::mat4& proj, const Shader& lineShader, bool drawNormals, bool drawTangents);

void glfw_error_callback(int error, const char* description)
{
    std::cerr << "[GLFW Error " << error << "]: " << description << std::endl;
}

static void captureScreenshot(const std::string& path, int width, int height)
{
    std::vector<unsigned char> pixels(width * height * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());

    std::vector<unsigned char> flipped(width * height * 3);
    for (int y = 0; y < height; ++y)
    {
        memcpy(&flipped[y * width * 3], &pixels[(height - 1 - y) * width * 3], width * 3);
    }
    stbi_write_png(path.c_str(), width, height, 3, flipped.data(), width * 3);
    std::cout << "[Screenshot] Captura guardada exitosamente: " << path << std::endl;
}

static void setCursorMode(GLFWwindow* window, bool captured)
{
    if (captured)
    {
        glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
        if (glfwRawMouseMotionSupported())
        {
            glfwSetInputMode(window, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);
        }
    }
    else
    {
        if (glfwRawMouseMotionSupported())
        {
            glfwSetInputMode(window, GLFW_RAW_MOUSE_MOTION, GLFW_FALSE);
        }
        glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
    }
}

static float normalizeAngle(float angle)
{
    angle = std::fmod(angle, 360.0f);
    if (angle < 0.0f)
    {
        angle += 360.0f;
    }
    return angle;
}

// Renderiza el frustum 3D de la cámara principal en líneas
static void drawFrustumWireframe(const std::vector<glm::vec3>& corners,
                                 const glm::vec3& camPos,
                                 const glm::mat4& view,
                                 const glm::mat4& proj,
                                 const Shader& lineShader)
{
    if (corners.size() < 8) return;

    static unsigned int fVAO = 0, fVBO = 0;
    if (fVAO == 0)
    {
        glGenVertexArrays(1, &fVAO);
        glGenBuffers(1, &fVBO);
        glBindVertexArray(fVAO);
        glBindBuffer(GL_ARRAY_BUFFER, fVBO);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(glm::vec3), (void*)0);
        glBindVertexArray(0);
    }

    lineShader.use();
    lineShader.setMat4("view", view);
    lineShader.setMat4("projection", proj);
    lineShader.setMat4("model", glm::mat4(1.0f));

    glBindVertexArray(fVAO);
    glBindBuffer(GL_ARRAY_BUFFER, fVBO);

    // 1. Plano Cercano (Near Plane) - Cian
    glm::vec3 nearLines[] = {
        corners[0], corners[1],
        corners[1], corners[2],
        corners[2], corners[3],
        corners[3], corners[0]
    };
    lineShader.setVec3("lineColor", glm::vec3(0.0f, 1.0f, 1.0f));
    glBufferData(GL_ARRAY_BUFFER, sizeof(nearLines), nearLines, GL_DYNAMIC_DRAW);
    glDrawArrays(GL_LINES, 0, 8);

    // 2. Plano Lejano (Far Plane) - Magenta
    glm::vec3 farLines[] = {
        corners[4], corners[5],
        corners[5], corners[6],
        corners[6], corners[7],
        corners[7], corners[4]
    };
    lineShader.setVec3("lineColor", glm::vec3(1.0f, 0.2f, 1.0f));
    glBufferData(GL_ARRAY_BUFFER, sizeof(farLines), farLines, GL_DYNAMIC_DRAW);
    glDrawArrays(GL_LINES, 0, 8);

    // 3. Aristas Conectoras (Near a Far) y Rayos desde el ojo - Amarillo
    glm::vec3 sideLines[] = {
        corners[0], corners[4],
        corners[1], corners[5],
        corners[2], corners[6],
        corners[3], corners[7],
        camPos, corners[0],
        camPos, corners[1],
        camPos, corners[2],
        camPos, corners[3]
    };
    lineShader.setVec3("lineColor", glm::vec3(1.0f, 0.95f, 0.15f));
    glBufferData(GL_ARRAY_BUFFER, sizeof(sideLines), sideLines, GL_DYNAMIC_DRAW);
    glDrawArrays(GL_LINES, 0, 16);

    glBindVertexArray(0);
}

// Renderiza líneas de normales (cian) y tangentes (naranja) del objeto
static void drawEntityNormalsAndTangents(const Entity* entity,
                                        const glm::mat4& view,
                                        const glm::mat4& proj,
                                        const Shader& lineShader,
                                        bool drawNormals,
                                        bool drawTangents)
{
    if (!entity) return;

    static unsigned int ntVAO = 0, ntVBO = 0;
    if (ntVAO == 0)
    {
        glGenVertexArrays(1, &ntVAO);
        glGenBuffers(1, &ntVBO);
        glBindVertexArray(ntVAO);
        glBindBuffer(GL_ARRAY_BUFFER, ntVBO);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(glm::vec3), (void*)0);
        glBindVertexArray(0);
    }

    glm::mat4 modelMat = entity->transform.getModelMatrix();
    glm::mat3 normalMat = glm::mat3(glm::transpose(glm::inverse(modelMat)));

    std::vector<glm::vec3> normalLines;
    std::vector<glm::vec3> tangentLines;

    if (entity->cubeMesh)
    {
        const auto& vertices = CubeMesh::getUniqueVertices();
        for (const auto& v : vertices)
        {
            glm::vec3 pWorld = glm::vec3(modelMat * glm::vec4(v, 1.0f));
            glm::vec3 nWorld = glm::normalize(normalMat * glm::normalize(v));
            glm::vec3 tWorld = glm::normalize(glm::vec3(modelMat * glm::vec4(1.0f, 0.0f, 0.0f, 0.0f)));

            if (drawNormals)
            {
                normalLines.push_back(pWorld);
                normalLines.push_back(pWorld + nWorld * 0.45f);
            }
            if (drawTangents)
            {
                tangentLines.push_back(pWorld);
                tangentLines.push_back(pWorld + tWorld * 0.45f);
            }
        }
    }
    else if (entity->model)
    {
        for (const auto& mesh : entity->model->meshes)
        {
            size_t step = std::max(size_t(1), mesh.vertices.size() / 40);
            for (size_t i = 0; i < mesh.vertices.size(); i += step)
            {
                const auto& v = mesh.vertices[i];
                glm::vec3 pWorld = glm::vec3(modelMat * glm::vec4(v.Position, 1.0f));
                glm::vec3 nWorld = glm::normalize(normalMat * v.Normal);
                glm::vec3 tWorld = glm::normalize(glm::vec3(modelMat * glm::vec4(v.Tangent, 0.0f)));

                if (drawNormals)
                {
                    normalLines.push_back(pWorld);
                    normalLines.push_back(pWorld + nWorld * 0.45f);
                }
                if (drawTangents)
                {
                    tangentLines.push_back(pWorld);
                    tangentLines.push_back(pWorld + tWorld * 0.45f);
                }
            }
        }
    }

    lineShader.use();
    lineShader.setMat4("view", view);
    lineShader.setMat4("projection", proj);
    lineShader.setMat4("model", glm::mat4(1.0f));

    glBindVertexArray(ntVAO);
    glBindBuffer(GL_ARRAY_BUFFER, ntVBO);

    if (drawNormals && !normalLines.empty())
    {
        lineShader.setVec3("lineColor", glm::vec3(0.1f, 0.95f, 0.95f)); // Cian
        glBufferData(GL_ARRAY_BUFFER, normalLines.size() * sizeof(glm::vec3), normalLines.data(), GL_DYNAMIC_DRAW);
        glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(normalLines.size()));
    }

    if (drawTangents && !tangentLines.empty())
    {
        lineShader.setVec3("lineColor", glm::vec3(1.0f, 0.55f, 0.1f)); // Naranja
        glBufferData(GL_ARRAY_BUFFER, tangentLines.size() * sizeof(glm::vec3), tangentLines.data(), GL_DYNAMIC_DRAW);
        glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(tangentLines.size()));
    }

    glBindVertexArray(0);
}

// Transferencia de control dinámico entre los 5 integrantes del equipo (Estilo GTA V Character Switcher)
static void switchActiveAvatar(int newIdx, std::vector<Avatar>& avatars, Camera& cam,
                               CrowdSimulator* pCrowdSim, NavGraph* pNavGraph, const Entity* buildingEntity)
{
    if (avatars.empty()) return;
    if (newIdx < 0 || newIdx >= static_cast<int>(avatars.size())) return;

    int oldIdx = cam.followAvatarIndex;
    if (oldIdx >= 0 && oldIdx < static_cast<int>(avatars.size()) && oldIdx != newIdx)
    {
        // El personaje anterior pasa a modo autónomo / reposo
        avatars[oldIdx].isManualControlled = false;
        avatars[oldIdx].setAnimationState(AvatarAnimState::Idle);
    }

    cam.followAvatarIndex = newIdx;
    cam.mode = CameraMode::SEGUIMIENTO;
    avatars[newIdx].isManualControlled = true;
    avatars[newIdx].pauseNavigation();

    if (pCrowdSim)
    {
        pCrowdSim->replanAgent(newIdx, avatars[newIdx].transform.Position);
    }

    cam.currentFollowDistance = 3.5f;
    auto obsQuery = [buildingEntity](const Ray& ray, float& tHit, glm::vec3& hitPt) -> bool {
        if (!buildingEntity) return false;
        return buildingEntity->intersectRay(ray, tHit, hitPt, true);
    };
    cam.updateFollow(avatars[newIdx].transform.Position, 3.5f, 2.0f, obsQuery, 0.016f);

    cursorCaptured = true;
    if (g_Window) setCursorMode(g_Window, true);
    firstMouse = true;

    std::cout << "[Avatar] Control transferido a integrante: " << avatars[newIdx].name
              << " (" << (newIdx + 1) << "/5) - Meta de evacuacion: " << avatars[newIdx].exitName << std::endl;
}

static void renderGameHUD(GLFWwindow* window, int winW, int winH, float fps, EmergencyLighting& emergency,
                          bool& hideRoof, bool& showNavGraph, bool& enableBlackout, bool& showInspector,
                          int& activeFloorView, NavMode currentNavMode, std::vector<Avatar>* avatars,
                          DoorSystem* doorSystem = nullptr)
{
    // 1. Barra Superior Moderna Translúcida (HUD Principal)
    ImGuiWindowFlags topBarFlags = ImGuiWindowFlags_NoDecoration |
                                   ImGuiWindowFlags_AlwaysAutoResize |
                                   ImGuiWindowFlags_NoSavedSettings |
                                   ImGuiWindowFlags_NoFocusOnAppearing |
                                   ImGuiWindowFlags_NoNav |
                                   ImGuiWindowFlags_NoMove;

    ImGui::SetNextWindowPos(ImVec2(16.0f, 16.0f), ImGuiCond_Always);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 8.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f, 10.0f));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.06f, 0.08f, 0.12f, 0.88f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.18f, 0.35f, 0.55f, 0.90f));

    if (ImGui::Begin("GameHUD_TopBar", nullptr, topBarFlags))
    {
        ImGui::TextColored(ImVec4(0.20f, 0.85f, 1.0f, 1.0f), "GEMELO DIGITAL UNT - PABELLÓN INFORMÁTICA");
        ImGui::SameLine();
        ImGui::TextDisabled("| Ing. J. L. Peralta Lujan");
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(0.6f, 0.9f, 0.6f, 1.0f), "[%.0f FPS]", fps);

        ImGui::Separator();

        // Botones de Teletransporte Directo a cada Piso
        ImGui::Text("Entrar a Piso:");
        ImGui::SameLine();
        if (ImGui::Button(" 1: Piso 1 (PB) ") || (ImGui::IsKeyPressed(ImGuiKey_1) && !ImGui::GetIO().WantTextInput))
        {
            camera.Position = glm::vec3(0.0f, 1.60f, 0.0f);
            camera.Yaw = -90.0f;
            camera.Pitch = 0.0f;
            camera.updateCameraVectors();
            setNavMode(window, NavMode::FPS);
            activeFloorView = 1;
        }
        ImGui::SameLine();
        if (ImGui::Button(" 2: Piso 2 ") || (ImGui::IsKeyPressed(ImGuiKey_2) && !ImGui::GetIO().WantTextInput))
        {
            camera.Position = glm::vec3(0.0f, 4.60f, 0.0f);
            camera.Yaw = -90.0f;
            camera.Pitch = 0.0f;
            camera.updateCameraVectors();
            setNavMode(window, NavMode::FPS);
            activeFloorView = 2;
        }
        ImGui::SameLine();
        if (ImGui::Button(" 3: Piso 3 ") || (ImGui::IsKeyPressed(ImGuiKey_3) && !ImGui::GetIO().WantTextInput))
        {
            camera.Position = glm::vec3(0.0f, 7.60f, 0.0f);
            camera.Yaw = -90.0f;
            camera.Pitch = 0.0f;
            camera.updateCameraVectors();
            setNavMode(window, NavMode::FPS);
            activeFloorView = 3;
        }
        ImGui::SameLine();
        if (ImGui::Button(" 4: Exterior ") || (ImGui::IsKeyPressed(ImGuiKey_4) && !ImGui::GetIO().WantTextInput))
        {
            camera.Position = glm::vec3(0.0f, 18.0f, 32.0f);
            camera.Yaw = -90.0f;
            camera.Pitch = -25.0f;
            camera.updateCameraVectors();
            setNavMode(window, NavMode::Idle);
            activeFloorView = 4;
        }

        ImGui::Spacing();

        // Conmutadores de Estado Rápido
        const char* floorNames[] = { "", "Piso 1 (PB - Auditorio/Labs)", "Piso 2 (Aulas)", "Piso 3 (Labs/Servidores)", "Exterior Aereo" };
        ImGui::Text("Ubicacion Actual: ");
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.20f, 1.0f), "%s", (activeFloorView >= 1 && activeFloorView <= 4) ? floorNames[activeFloorView] : "Libre");

        ImGui::SameLine();
        ImGui::TextDisabled(" | Modo: ");
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(0.3f, 0.9f, 0.9f, 1.0f), "%s", (currentNavMode == NavMode::FPS ? "FPS (Caminar)" : "Orbit / Fly"));

        // Acciones interactivas en botones
        if (ImGui::Button(hideRoof ? "[T] Poner Techo" : "[T] Quitar Techo (Corte 3D)"))
        {
            hideRoof = !hideRoof;
        }
        ImGui::SameLine();

        if (emergency.state == EmergencyState::NORMAL)
        {
            if (ImGui::Button("[F] Evacuacion: Iniciar"))
            {
                emergency.state = EmergencyState::EVACUACION;
                emergency.active = true;
                if (avatars) { for (auto& av : *avatars) av.startNavigation(); }
            }
        }
        else
        {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.8f, 0.2f, 0.2f, 0.9f));
            if (ImGui::Button("[F] Emergencia Activa (Restablecer)"))
            {
                emergency.state = EmergencyState::NORMAL;
                emergency.active = false;
                if (avatars) { for (auto& av : *avatars) av.resetToStart(); }
            }
            ImGui::PopStyleColor();
        }

        ImGui::SameLine();
        if (ImGui::Button(enableBlackout ? "[B] Luz: Encender" : "[B] Luz: Apagon"))
        {
            enableBlackout = !enableBlackout;
        }

        ImGui::SameLine();
        if (ImGui::Button(showNavGraph ? "[G] Ocultar Grafo" : "[G] Ver Grafo"))
        {
            showNavGraph = !showNavGraph;
        }

        ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Button, !g_PlayerCollision.noclip ? ImVec4(0.18f, 0.55f, 0.28f, 0.9f) : ImVec4(0.65f, 0.25f, 0.20f, 0.9f));
        if (ImGui::Button(!g_PlayerCollision.noclip ? "[V] Muros: COLISION ON" : "[V] Muros: NOCLIP"))
        {
            g_PlayerCollision.noclip = !g_PlayerCollision.noclip;
        }
        ImGui::PopStyleColor();

        ImGui::SameLine();
        if (ImGui::Button(showAABB ? "[F2] Cajas AABB: ON" : "[F2] Cajas AABB: OFF"))
        {
            showAABB = !showAABB;
        }

        ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Button, showInspector ? ImVec4(0.2f, 0.5f, 0.8f, 0.9f) : ImVec4(0.2f, 0.2f, 0.25f, 0.9f));
        if (ImGui::Button("[F1] Inspector Docente"))
        {
            showInspector = !showInspector;
        }
        ImGui::PopStyleColor();
    }
    ImGui::End();
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar(2);

    // 2. Barra Inferior de Comandos y Atajos de Teclado
    ImGuiWindowFlags btmFlags = ImGuiWindowFlags_NoDecoration |
                                ImGuiWindowFlags_AlwaysAutoResize |
                                ImGuiWindowFlags_NoSavedSettings |
                                ImGuiWindowFlags_NoFocusOnAppearing |
                                ImGuiWindowFlags_NoNav |
                                ImGuiWindowFlags_NoMove;

    ImGui::SetNextWindowPos(ImVec2(16.0f, static_cast<float>(winH) - 48.0f), ImGuiCond_Always);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 6.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 6.0f));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.04f, 0.05f, 0.08f, 0.82f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.20f, 0.25f, 0.35f, 0.70f));

    if (ImGui::Begin("GameHUD_BottomBar", nullptr, btmFlags))
    {
        ImGui::TextColored(ImVec4(0.92f, 0.92f, 0.95f, 1.0f),
            "[WASD] Caminar  |  [ESPACIO] Saltar  |  [Q] Sentarse/Levantarse  |  [CTRL] Agacharse  |  [SHIFT] Correr  |  [E] Puertas  |  [TAB] Liberar Raton  |  [C] Manual/Auto  |  [5-9]/[X] Integrantes  |  [1-3] Pisos  |  [4] Exterior  |  [T] Techo  |  [F] Alarma  |  [F1] Inspector");
    }
    ImGui::End();
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar(2);

    // 3. Panel de Animación Esquelética y Control de Avatares (Fase 4 / Requisitos 4.3 y 4.4)
    if (avatars && !avatars->empty())
    {
        ImGuiWindowFlags animFlags = ImGuiWindowFlags_NoDecoration |
                                     ImGuiWindowFlags_AlwaysAutoResize |
                                     ImGuiWindowFlags_NoSavedSettings |
                                     ImGuiWindowFlags_NoFocusOnAppearing |
                                     ImGuiWindowFlags_NoMove;
        ImGui::SetNextWindowPos(ImVec2(16.0f, 100.0f), ImGuiCond_Always);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.04f, 0.05f, 0.08f, 0.88f));
        ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.18f, 0.70f, 0.85f, 0.70f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 6.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 8.0f));

        if (ImGui::Begin("Fase4_AnimHUD", nullptr, animFlags))
        {
            ImGui::TextColored(ImVec4(0.10f, 0.85f, 0.95f, 1.0f), "Fase 4: GPU Skinning (22 Huesos / Articulaciones)");
            ImGui::Separator();
            int pIdx = (camera.mode == CameraMode::SEGUIMIENTO) ? camera.followAvatarIndex : 0;
            if (pIdx < 0 || pIdx >= static_cast<int>(avatars->size())) pIdx = 0;
            Avatar& av = (*avatars)[pIdx];

            ImGui::Text("Avatar: ");
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(0.3f, 0.9f, 0.9f, 1.0f), "%s", av.name.c_str());

            ImGui::Text("Clip Activo: ");
            ImGui::SameLine();
            const char* clipName = (av.getAnimationState() == AvatarAnimState::Idle) ? "Idle (Reposo)" :
                                   (av.getAnimationState() == AvatarAnimState::Walk) ? "Walk (Marcha)" :
                                   (av.getAnimationState() == AvatarAnimState::Turn) ? "Turn (Giro)" :
                                   (av.getAnimationState() == AvatarAnimState::Alert) ? "Alert (Reaccion)" : "Sit (Sentado)";
            ImGui::TextColored(ImVec4(0.95f, 0.85f, 0.20f, 1.0f), "%s", clipName);

            ImGui::Text("Modo: ");
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(0.2f, 0.8f, 0.4f, 1.0f), "%s",
                av.isManualControlled ? "MANUAL (WASD / Flechas)" : "AUTONOMO (A* Evacuacion)");

            if (ImGui::Button("[C] Control Manual / Autonomo"))
            {
                if (av.isManualControlled)
                {
                    // Cambiar a AUTONOMO con replanning dinámico desde la posición física actual
                    av.isManualControlled = false;
                    if (g_pNavGraph)
                    {
                        int nearNode = g_pNavGraph->findClosestNode(av.transform.Position);
                        if (nearNode >= 0)
                        {
                            auto p = g_pNavGraph->findPathAStar(nearNode, av.goalNodeId);
                            if (!p.empty())
                            {
                                av.replanPath(g_pNavGraph->getPathWaypoints(p));
                                av.startNavigation();
                            }
                        }
                    }
                    if (g_pCrowdSim)
                    {
                        g_pCrowdSim->replanAgent(pIdx, av.transform.Position);
                    }
                }
                else
                {
                    // Cambiar a MANUAL y asegurar cámara en 3ra Persona
                    av.isManualControlled = true;
                    av.pauseNavigation();
                    camera.mode = CameraMode::SEGUIMIENTO;
                    camera.followAvatarIndex = pIdx;
                    cursorCaptured = true;
                    if (g_Window) setCursorMode(g_Window, true);
                    firstMouse = true;
                }
            }

            ImGui::SameLine();
            if (ImGui::Button(camera.mode == CameraMode::SEGUIMIENTO ? "Camara Libre" : "Camara 3ra Persona"))
            {
                if (camera.mode == CameraMode::SEGUIMIENTO)
                {
                    camera.mode = CameraMode::LIBRE;
                }
                else
                {
                    camera.mode = CameraMode::SEGUIMIENTO;
                    camera.followAvatarIndex = pIdx;
                    cursorCaptured = true;
                    if (g_Window) setCursorMode(g_Window, true);
                    firstMouse = true;
                }
            }

            ImGui::SameLine();
            if (ImGui::Button("Reposo")) av.setAnimationState(AvatarAnimState::Idle);
            ImGui::SameLine();
            if (ImGui::Button("Marcha")) av.setAnimationState(AvatarAnimState::Walk);
            ImGui::SameLine();
            if (ImGui::Button("Giro")) av.setAnimationState(AvatarAnimState::Turn);
            ImGui::SameLine();
            if (ImGui::Button("Alerta")) av.setAnimationState(AvatarAnimState::Alert);
            ImGui::SameLine();
            if (ImGui::Button(av.isSitting ? "Levantarse [Q]" : "Sentarse [Q]"))
            {
                if (av.isSitting)
                {
                    av.standUp();
                }
                else
                {
                    float bestDist = 2.0f;
                    int bestSeat = -1;
                    for (size_t s = 0; s < g_Seats.size(); ++s)
                    {
                        float d = glm::distance(av.transform.Position, g_Seats[s].pos);
                        if (d < bestDist)
                        {
                            bestDist = d;
                            bestSeat = static_cast<int>(s);
                        }
                    }
                    if (bestSeat >= 0)
                    {
                        av.sitOnSeat(g_Seats[bestSeat].pos, g_Seats[bestSeat].yaw);
                        g_seatNotification = "Sentado en: " + g_Seats[bestSeat].name;
                        g_seatNotificationTimer = 2.5f;
                    }
                    else
                    {
                        g_seatNotification = "No hay sillas o carpetas cercanas (< 2.0 m). Acercate a un asiento.";
                        g_seatNotificationTimer = 3.5f;
                    }
                }
            }

            if (g_seatNotificationTimer > 0.0f)
            {
                g_seatNotificationTimer -= deltaTime;
                ImGui::TextColored(ImVec4(1.0f, 0.40f, 0.20f, 1.0f), "[AVISO] %s", g_seatNotification.c_str());
            }

            ImGui::Separator();
            ImGui::TextColored(ImVec4(0.85f, 0.90f, 0.95f, 1.0f), "Seleccionar Integrante ([5]-[9] o [X]):");
            for (int i = 0; i < static_cast<int>(avatars->size()); ++i)
            {
                ImGui::PushID(i);
                bool isCurrent = (pIdx == i && camera.mode == CameraMode::SEGUIMIENTO);
                if (isCurrent)
                {
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.12f, 0.65f, 0.85f, 1.0f));
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
                }
                else
                {
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.20f, 0.22f, 0.26f, 0.9f));
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.85f, 0.85f, 0.85f, 1.0f));
                }

                char btnText[64];
                snprintf(btnText, sizeof(btnText), "[%d] %s", i + 5, (*avatars)[i].name.c_str());
                if (ImGui::Button(btnText))
                {
                    switchActiveAvatar(i, *avatars, camera, g_pCrowdSim, g_pNavGraph, g_pBuildingEntity);
                }
                ImGui::PopStyleColor(2);
                if (i < static_cast<int>(avatars->size()) - 1) ImGui::SameLine();
                ImGui::PopID();
            }

            if (g_pCrowdSim)
            {
                bool showCrowd = g_pCrowdSim->getShowBackgroundCrowd();
                if (ImGui::Checkbox("Ver Multitud de Fondo (N=35)", &showCrowd))
                {
                    g_pCrowdSim->setShowBackgroundCrowd(showCrowd);
                }
                ImGui::SameLine();
                ImGui::TextDisabled("| SpringArm GTA V: %.2fm (Sin Oclusion)", camera.currentFollowDistance);
            }
        }
        ImGui::End();
        ImGui::PopStyleVar(2);
        ImGui::PopStyleColor(2);
    }

    // 5. Prompt flotante interactivo de Puertas (Estilo Videojuegos Modernos / Resident Evil)
    if (doorSystem && doorSystem->hasHoveredPortal())
    {
        std::string prompt = doorSystem->getHoveredPortalPrompt();
        ImVec2 pSize = ImGui::CalcTextSize(prompt.c_str());
        float pWidth = pSize.x + 40.0f;
        float pHeight = 44.0f;
        ImVec2 badgePos(static_cast<float>(winW - pWidth) * 0.5f, static_cast<float>(winH) * 0.72f);

        ImGuiWindowFlags badgeFlags = ImGuiWindowFlags_NoDecoration |
                                      ImGuiWindowFlags_AlwaysAutoResize |
                                      ImGuiWindowFlags_NoSavedSettings |
                                      ImGuiWindowFlags_NoFocusOnAppearing |
                                      ImGuiWindowFlags_NoNav |
                                      ImGuiWindowFlags_NoMove;

        ImGui::SetNextWindowPos(badgePos, ImGuiCond_Always);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 8.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(18.0f, 10.0f));
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.06f, 0.10f, 0.16f, 0.94f));
        ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.20f, 0.85f, 1.0f, 0.95f));

        if (ImGui::Begin("GameHUD_DoorPrompt", nullptr, badgeFlags))
        {
            ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.20f, 1.0f), "[ E ]");
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(0.95f, 0.95f, 0.95f, 1.0f), "%s", prompt.substr(6).c_str());
        }
        ImGui::End();
        ImGui::PopStyleColor(2);
        ImGui::PopStyleVar(2);
    }

    // 6. Retícula táctica central (Crosshair) en modo FPS
    if (currentNavMode == NavMode::FPS)
    {
        ImDrawList* drawList = ImGui::GetForegroundDrawList();
        ImVec2 center(winW * 0.5f, winH * 0.5f);
        bool hasDoor = (doorSystem && doorSystem->hasHoveredPortal());
        ImU32 reticleColor = hasDoor ? IM_COL32(50, 255, 200, 230) : IM_COL32(255, 255, 255, 175);
        float r = hasDoor ? 5.0f : 2.5f;
        drawList->AddCircleFilled(center, r, reticleColor);
        if (hasDoor)
        {
            drawList->AddCircle(center, 9.5f, reticleColor, 16, 1.6f);
        }
    }
}

int main()
{
    glfwSetErrorCallback(glfw_error_callback);

    // 1. Inicialización de GLFW
    if (!glfwInit())
    {
        std::cerr << "Error crítico: no se pudo inicializar GLFW." << std::endl;
        return -1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES, 4); // Anti-Aliasing por hardware 4x MSAA

    // 2. Creación de la ventana
    GLFWwindow* window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT,
                                          "Gemelo Digital - Motor Grafico (OpenGL 3.3 Core + Assimp)",
                                          nullptr, nullptr);
    if (!window)
    {
        std::cerr << "Error crítico: no se pudo crear la ventana GLFW." << std::endl;
        glfwTerminate();
        return -1;
    }
    g_Window = window;

    // 3. Activar contexto OpenGL y sincronización vertical (vsync)
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    // 4. Inicialización de GLAD (Glad 2)
    int version = gladLoadGL((GLADloadfunc)glfwGetProcAddress);
    if (version == 0)
    {
        std::cerr << "Error crítico: no se pudo inicializar GLAD." << std::endl;
        glfwDestroyWindow(window);
        glfwTerminate();
        return -1;
    }

    std::cout << "========================================================\n"
              << "[Motor Grafico] OpenGL version cargada: "
              << GLAD_VERSION_MAJOR(version) << "."
              << GLAD_VERSION_MINOR(version) << "\n"
              << "[Motor Grafico] GPU:  " << glGetString(GL_RENDERER) << "\n"
              << "[Motor Grafico] GLSL: " << glGetString(GL_SHADING_LANGUAGE_VERSION) << "\n"
              << "========================================================" << std::endl;

    // 5. Registro de callbacks propios antes de ImGui para permitir el encadenamiento correcto
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetWindowFocusCallback(window, window_focus_callback);
    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetMouseButtonCallback(window, mouse_button_callback);
    glfwSetScrollCallback(window, scroll_callback);
    glfwSetKeyCallback(window, key_callback);

    setCursorMode(window, false);

    // 6. Configuración de estados de OpenGL
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glEnable(GL_MULTISAMPLE); // Activar muestreo múltiple 4x MSAA

    // Scope interno RAII: asegura que todos los recursos OpenGL se destruyan antes de destruir el contexto
    {
        Inspector inspector;
        inspector.init(window);

        // Compilar shaders del motor
        Shader modelShader("shaders/model.vert", "shaders/model.frag");
        Shader lineShader("shaders/line.vert", "shaders/line.frag");
        Shader shadowDepthShader("shaders/shadow_depth.vert", "shaders/shadow_depth.frag");

        // Inicializar Framebuffer para Shadow Mapping optimizado (2048x2048)
        ShadowMap shadowMap(2048, 2048);
        if (!shadowMap.init())
        {
            std::cerr << "[ShadowMap WARN] No se pudo inicializar el mapa de sombras. Continuando sin sombras.\n";
        }

        // Generar texturas de apoyo procedimentales (difusas, franjas de peligro, especular, normal y rugosidad)
        unsigned int floorTex = TextureGenerator::createCheckerboard(512, 512, 32,
                                                                     glm::vec3(0.82f, 0.83f, 0.86f),
                                                                     glm::vec3(0.68f, 0.69f, 0.72f));
        unsigned int hazardTex = TextureGenerator::createHazardStripes(512, 512, 40,
                                                                       glm::vec3(0.95f, 0.75f, 0.05f),
                                                                       glm::vec3(0.12f, 0.12f, 0.12f));
        unsigned int specGridTex = TextureGenerator::createSpecularGrid(512, 512, 32);
        unsigned int tileNormalMap = TextureGenerator::createTileNormalMap(512, 512, 32);
        unsigned int roughnessMap = TextureGenerator::createRoughnessMap(512, 512, 32);

        // Cargar modelos 3D y geometrías
        CubeMesh cubeMesh;
        AABB cubeAABB(glm::vec3(-0.5f), glm::vec3(0.5f));

        Model buildingModel("assets/models/pabellon_informatica_p3.obj");
        Model obstacleModel("assets/models/obstacle.obj");

        AABBRenderer aabbRenderer;

        // Construir entidades de la escena
        std::vector<Entity*> entities;

        Entity buildingEntity(0, "Pabellón Informática UNT (Piso 3)", &buildingModel);
        Transform buildingTransform(glm::vec3(0.0f, 0.0f, 0.0f));
        buildingEntity.setInitialTransform(buildingTransform);
        buildingEntity.tintColor = glm::vec3(0.92f, 0.94f, 0.98f);
        buildingEntity.material.ambient = glm::vec3(0.20f);
        buildingEntity.material.diffuse = glm::vec3(0.85f);
        buildingEntity.material.specular = glm::vec3(0.35f);
        buildingEntity.material.shininess = 32.0f;
        entities.push_back(&buildingEntity);

        Entity obstacleEntity(1, "Obstáculo / Zona de Derrumbe", &obstacleModel);
        Transform obstacleTransform(glm::vec3(35.0f, 8.00f, -11.0f));
        obstacleEntity.setInitialTransform(obstacleTransform);
        obstacleEntity.tintColor = glm::vec3(0.95f, 0.50f, 0.20f);
        obstacleEntity.material.ambient = glm::vec3(0.25f);
        obstacleEntity.material.diffuse = glm::vec3(0.90f);
        obstacleEntity.material.specular = glm::vec3(0.60f);
        obstacleEntity.material.shininess = 64.0f;
        obstacleEntity.material.diffuseMap = hazardTex;
        obstacleEntity.material.hasDiffuseMap = true;
        obstacleEntity.material.normalMap = tileNormalMap;
        obstacleEntity.material.hasNormalMap = true;
        // NOTA: No se añade obstacleEntity a entities para no obstruir el pasillo en modo normal

        // Cubo de Calibración ubicado en pedestal de pruebas exterior (fuera de pasillos interiores)
        Entity calibrationCube(2, "Cubo de Calibración 3D", &cubeMesh, cubeAABB);
        Transform cubeTransformObj(glm::vec3(43.0f, 0.5f, 15.0f), glm::vec3(15.0f, 25.0f, 0.0f), glm::vec3(0.8f));
        calibrationCube.setInitialTransform(cubeTransformObj);
        calibrationCube.tintColor = glm::vec3(1.0f);
        calibrationCube.material.ambient = glm::vec3(0.30f);
        calibrationCube.material.diffuse = glm::vec3(0.80f);
        calibrationCube.material.specular = glm::vec3(1.0f);
        calibrationCube.material.shininess = 128.0f;
        calibrationCube.material.diffuseMap = floorTex;
        calibrationCube.material.hasDiffuseMap = true;
        calibrationCube.material.specularMap = specGridTex;
        calibrationCube.material.hasSpecularMap = true;
        calibrationCube.material.normalMap = tileNormalMap;
        calibrationCube.material.hasNormalMap = true;
        calibrationCube.material.roughnessMap = roughnessMap;
        calibrationCube.material.hasRoughnessMap = true;
        entities.push_back(&calibrationCube);

        // Integración de Grafo de Escena (Scene Graph): Jerarquía de Nodos
        buildingEntity.addChild(&calibrationCube);

        g_Entities = entities;
        g_pBuildingEntity = &buildingEntity;
        if (selectedEntityIndex >= 0 && selectedEntityIndex < static_cast<int>(entities.size()))
        {
            entities[selectedEntityIndex]->isSelected = true;
        }

        // Cargar colisionadores físicos de muros y tabiques para locomoción del jugador
        g_PlayerCollision.loadColliders("assets/data/wall_colliders.json");

        // Inicializar Sistema de Puertas Interactivas (Cerradas por defecto, mecánicas estilo videojuego)
        DoorSystem doorSystem;
        doorSystem.init("assets/data/doors.json", "assets/data/rooms.json");
        g_pDoorSystem = &doorSystem;

        // Cargar asientos arquitectónicos interactivos (bancas de pasillo y carpetas de aulas)
        loadSeats("assets/data/seats.json");

        // Inicializar Sistema de Partículas Ambientales y de Emergencia (Polvo atmosférico, chispas y humo)
        ParticleSystem particleSystem;
        particleSystem.init(1500);
        g_pParticleSystem = &particleSystem;

        // Calibrar dirección solar según acimut de orientación del pabellón (130 grados respecto al Norte)
        dirLight.direction = glm::normalize(glm::vec3(std::cos(glm::radians(130.0f)), -1.2f, std::sin(glm::radians(130.0f))));

        // Configuración de array de luces puntuales para los 3 pisos del Pabellón (P1=2.5m, P2=6.5m, P3=10.5m)
        PointLight lightPiso1;
        lightPiso1.position = glm::vec3(43.0f, 2.50f, -11.0f);
        lightPiso1.color = glm::vec3(1.0f, 0.92f, 0.82f); // Tono cálido hall/pasillo P1
        lightPiso1.radius = 28.0f;
        pointLights.push_back(lightPiso1);

        PointLight lightPiso2;
        lightPiso2.position = glm::vec3(43.0f, 6.50f, -11.0f);
        lightPiso2.color = glm::vec3(0.92f, 0.96f, 1.0f); // Tono neutro pasillo P2
        lightPiso2.radius = 28.0f;
        pointLights.push_back(lightPiso2);

        PointLight lightPiso3Oeste;
        lightPiso3Oeste.position = glm::vec3(22.0f, 10.50f, -11.0f);
        lightPiso3Oeste.color = glm::vec3(1.0f, 0.85f, 0.65f); // Tono cálido Labs P3
        lightPiso3Oeste.radius = 28.0f;
        pointLights.push_back(lightPiso3Oeste);

        PointLight lightPiso3Este;
        lightPiso3Este.position = glm::vec3(64.0f, 10.50f, -11.0f);
        lightPiso3Este.color = glm::vec3(0.85f, 0.95f, 1.0f); // Tono frío Servidores/Magna P3
        lightPiso3Este.radius = 28.0f;
        pointLights.push_back(lightPiso3Este);

        // Inicializar Grafo de Navegación A* del Pabellón (Piso 3 + Escaleras a Planta Baja) y Multitud de Avatares
        NavGraph navGraph(true);
        g_pNavGraph = &navGraph;
        navGraph.validateEdgesAgainstBuilding(buildingEntity);

        std::vector<int> activePath = navGraph.findPathAStar(15, 35);

        // Los 5 avatares del equipo ubicados en sus salas reales del Piso 3, con meta en la Zona Segura de Planta Baja
        std::vector<Avatar> avatars = {
            // 1. Joserh Kent (Líder): sale de Lab C (Informatica, Nodo 15), rumbo a Zona Segura Oeste (Nodo 35), desfase 0.4s
            Avatar("Joserh Kent (Líder)", glm::vec3(0.10f, 0.85f, 0.70f), 3.2f, 0.4f, 15, 35, "Zona Segura Oeste (Planta Baja)"),
            // 2. Jean Pierre: sale de Dpto Academico (Nodo 17), rumbo a Zona Segura Oeste (Nodo 35), desfase 0.9s
            Avatar("Jean Pierre", glm::vec3(0.95f, 0.55f, 0.15f), 2.9f, 0.9f, 17, 35, "Zona Segura Oeste (Planta Baja)"),
            // 3. Joaquin Charcape: sale de Sala de Profesores (Nodo 23), rumbo a Zona Segura Oeste (Nodo 35), desfase 1.4s
            Avatar("Joaquin Charcape", glm::vec3(0.85f, 0.30f, 0.85f), 2.7f, 1.4f, 23, 35, "Zona Segura Oeste (Planta Baja)"),
            // 4. Alex Velasquez: sale de Lab A (Informatica, Nodo 19), rumbo a Zona Segura Este (Nodo 45), desfase 1.8s
            Avatar("Alex Velasquez", glm::vec3(0.35f, 0.90f, 0.20f), 3.0f, 1.8f, 19, 45, "Zona Segura Este (Planta Baja)"),
            // 5. Arnold Vasquez: sale de Aula Info 5 (Nodo 25), rumbo a Zona Segura Este (Nodo 45), desfase 2.2s
            Avatar("Arnold Vasquez", glm::vec3(0.95f, 0.85f, 0.20f), 2.6f, 2.2f, 25, 45, "Zona Segura Este (Planta Baja)")
        };

        for (size_t i = 0; i < avatars.size(); ++i)
        {
            std::vector<int> path = navGraph.findPathAStar(avatars[i].startNodeId, avatars[i].goalNodeId);
            avatars[i].setPath(navGraph.getPathWaypoints(path));
            avatars[i].transform.Position.x += (static_cast<float>(i % 3) - 1.0f) * 0.25f;
            avatars[i].transform.Position.z += (i % 2 == 0 ? 0.2f : -0.2f);
        }
        g_pAvatars = &avatars;

        // Iniciar directamente en vista de Tercera Persona sobre el avatar líder (Joserh Kent) en Piso 3
        camera.mode = CameraMode::SEGUIMIENTO;
        camera.followAvatarIndex = 0;
        avatars[0].isManualControlled = true;
        cursorCaptured = true;
        setCursorMode(window, true);
        firstMouse = true;
        camera.Yaw = -90.0f;
        camera.Pitch = -15.0f;
        auto initialObsQuery = [&buildingEntity](const Ray& ray, float& tHit, glm::vec3& hitPt) -> bool {
            return buildingEntity.intersectRay(ray, tHit, hitPt, true);
        };
        camera.updateFollow(avatars[0].transform.Position, 3.8f, 2.0f, initialObsQuery, 0.016f);
        activeFloorView = 3;

        // Inicializar Simulador de Multitudes de Fuerzas Sociales (Fase 5 - Helbing et al.)
        CrowdSimulator crowdSim;
        crowdSim.init(&navGraph, 35);
        g_pCrowdSim = &crowdSim;

        // Inicializar Sistema Multimodal de Voz (Fase 6 - STT, NLU, TTS espeak-ng, 8 Visemas)
        VoiceSystem voiceSystem;
        voiceSystem.init();
        g_pVoiceSystem = &voiceSystem;

        // Inicializar tiempo
        lastFrame = static_cast<float>(glfwGetTime());

        // Parámetros de aceleración, corte de energía y corrección gamma (Fase 3b)
        CullStatistics cullStats;
        bool enableGamma = true;
        float sceneVisibility = 1.0f;

        // 7. Ciclo principal de renderizado
        while (!glfwWindowShouldClose(window))
        {
            float currentFrame = static_cast<float>(glfwGetTime());
            deltaTime = std::min(currentFrame - lastFrame, 0.1f);
            lastFrame = currentFrame;

            glfwPollEvents();
            processInput(window);

            // Replanning dinámico para la multitud de 5 avatares individuales
            bool emergencyActive = (emergency.state == EmergencyState::EVACUACION);
            AABB dynamicObstacleAABB = emergencyActive ? obstacleEntity.getWorldAABB() : AABB(glm::vec3(-999.0f), glm::vec3(-999.0f));

            // Actualización dinámica del grafo con AABB del obstáculo solo si hay emergencia activa
            static std::vector<bool> previousEdgeBlocks;
            if (previousEdgeBlocks.empty())
            {
                previousEdgeBlocks.resize(navGraph.edges.size(), false);
            }

            navGraph.updateDynamicObstacle(dynamicObstacleAABB, 0.35f, 2.0f);
            bool blockChanged = false;
            for (size_t i = 0; i < navGraph.edges.size(); ++i)
            {
                if (navGraph.edges[i].isBlocked != previousEdgeBlocks[i])
                {
                    blockChanged = true;
                    previousEdgeBlocks[i] = navGraph.edges[i].isBlocked;
                }
            }

            activePath = navGraph.findPathAStar(19, 35);

            if (emergencyActive)
            {
                if (blockChanged)
                {
                    for (size_t i = 0; i < avatars.size(); ++i)
                    {
                        auto& av = avatars[i];
                        if (av.isMoving && !av.isEvacuated)
                        {
                            int closestNode = navGraph.findClosestReachableNode(av.transform.Position, dynamicObstacleAABB, 0.35f);
                            if (closestNode >= 0)
                            {
                                std::vector<int> replannedNodePath = navGraph.findPathAStar(closestNode, av.goalNodeId);
                                if (!replannedNodePath.empty())
                                {
                                    std::vector<glm::vec3> newWps = navGraph.getPathWaypoints(replannedNodePath);
                                    av.replanPath(newWps);
                                    crowdSim.replanAgent(i, av.transform.Position);
                                }
                            }
                        }
                    }
                }

                // Actualizar simulación de fuerzas sociales (SFM) y sincronizar agentes autónomos
                crowdSim.update(deltaTime);
                crowdSim.syncWithTeamAvatars(avatars);
            }
            else
            {
                // En modo normal (sin emergencia), actualizar avatares autónomos
                for (auto& av : avatars)
                {
                    if (!av.isManualControlled)
                    {
                        av.update(deltaTime, false, &buildingEntity);
                    }
                }
            }

            // Prevención de solapamiento físico entre los 5 integrantes del equipo (repulsión elástica entre cápsulas)
            for (size_t i = 0; i < avatars.size(); ++i)
            {
                for (size_t j = i + 1; j < avatars.size(); ++j)
                {
                    glm::vec3 diff = avatars[i].transform.Position - avatars[j].transform.Position;
                    diff.y = 0.0f; // Exclusión estricta en el plano horizontal
                    float dist = glm::length(diff);
                    const float minClearance = 0.85f; // Radio combinado de 0.425m por avatar
                    if (dist < minClearance)
                    {
                        float push = minClearance - dist;
                        glm::vec3 pushDir = (dist > 1e-4f) ? (diff / dist) : glm::vec3(1.0f, 0.0f, 0.0f);
                        if (avatars[i].isManualControlled)
                        {
                            avatars[i].transform.Position += pushDir * (push * 0.70f);
                            avatars[j].transform.Position -= pushDir * (push * 0.30f);
                        }
                        else if (avatars[j].isManualControlled)
                        {
                            avatars[i].transform.Position += pushDir * (push * 0.30f);
                            avatars[j].transform.Position -= pushDir * (push * 0.70f);
                        }
                        else
                        {
                            avatars[i].transform.Position += pushDir * (push * 0.50f);
                            avatars[j].transform.Position -= pushDir * (push * 0.50f);
                        }
                    }
                }
            }

            // Actualizar cámara según su modo activo
            if (camera.mode == CameraMode::SEGUIMIENTO && !avatars.empty())
            {
                int fIdx = camera.followAvatarIndex;
                if (fIdx >= 0 && fIdx < static_cast<int>(avatars.size()))
                {
                    auto obsQuery = [&buildingEntity](const Ray& ray, float& tHit, glm::vec3& hitPt) -> bool {
                        return buildingEntity.intersectRay(ray, tHit, hitPt, true);
                    };
                    camera.updateFollow(avatars[fIdx].transform.Position, 3.8f, 2.0f, obsQuery, deltaTime);
                }
            }
            else if (camera.mode == CameraMode::ORBITAL && selectedEntityIndex >= 0 && selectedEntityIndex < static_cast<int>(entities.size()))
            {
                camera.updateOrbital(entities[selectedEntityIndex]->transform.Position, camera.orbitDistance);
            }
            else if (camera.mode == CameraMode::INSPECCION && selectedEntityIndex >= 0 && selectedEntityIndex < static_cast<int>(entities.size()))
            {
                camera.setInspection(entities[selectedEntityIndex]->transform.Position, 6.0f);
            }

            // Rotación automática si está activa sobre la entidad seleccionada
            if (autoRotate && selectedEntityIndex >= 0 && selectedEntityIndex < static_cast<int>(entities.size()))
            {
                entities[selectedEntityIndex]->transform.Rotation.y += autoRotateSpeed * deltaTime;
                entities[selectedEntityIndex]->transform.Rotation.y = normalizeAngle(entities[selectedEntityIndex]->transform.Rotation.y);
            }

            // Aplicar toggles globales de mapeo de texturas a entidades
            for (auto* e : entities)
            {
                if (e)
                {
                    e->material.hasNormalMap = enableNormalMapping && (e->material.normalMap != 0);
                    e->material.hasRoughnessMap = enableRoughnessMapping && (e->material.roughnessMap != 0);
                }
            }

            // Dimensiones de ventana (coordenadas de pantalla del SO) y framebuffer (píxeles reales de OpenGL)
            int win_w, win_h;
            glfwGetWindowSize(window, &win_w, &win_h);

            int display_w, display_h;
            glfwGetFramebufferSize(window, &display_w, &display_h);
            float aspectRatio = (display_h > 0) ? (static_cast<float>(display_w) / static_cast<float>(display_h)) : 1.0f;

            // Matrices reales de Vista y Proyección de la cámara principal
            glm::mat4 view = camera.getViewMatrix();
            glm::mat4 projection = camera.getProjectionMatrix(aspectRatio);

            // Matriz en espacio de luz para cálculo de sombras (cobertura completa de pabellón y explanada)
            glm::mat4 lightSpaceMatrix = shadowMap.computeLightSpaceMatrixRect(dirLight.direction, glm::vec3(43.0f, 6.0f, -11.0f), -55.0f, 55.0f, -30.0f, 30.0f);

            // Actualizar Sistema de Puertas Interactivas y cinemática de apertura/cierre
            glm::vec3 interactOrigin = camera.Position;
            glm::vec3 interactDir = camera.Front;
            if (camera.mode == CameraMode::SEGUIMIENTO && g_pAvatars && !g_pAvatars->empty())
            {
                int fIdx = camera.followAvatarIndex;
                if (fIdx < 0 || fIdx >= static_cast<int>(g_pAvatars->size())) fIdx = 0;
                interactOrigin = (*g_pAvatars)[fIdx].transform.Position + glm::vec3(0.0f, 1.4f, 0.0f);
                float rad = glm::radians((*g_pAvatars)[fIdx].transform.Rotation.y);
                interactDir = glm::vec3(-std::sin(rad), 0.0f, -std::cos(rad));
            }
            doorSystem.update(deltaTime, interactOrigin, interactDir, g_PlayerCollision);

            // Actualizar Sistema de Partículas Ambientales y de Emergencia (Polvo en suspensión, chispas y humo)
            particleSystem.update(deltaTime, emergency.active, glm::vec3(35.0f, 8.2f, -11.0f));

            // Actualizar Sistema Multimodal de Voz y animación de visemas faciales
            Avatar* pActiveSpeaker = nullptr;
            if (camera.followAvatarIndex >= 0 && camera.followAvatarIndex < static_cast<int>(avatars.size()))
            {
                pActiveSpeaker = &avatars[camera.followAvatarIndex];
            }
            else if (!avatars.empty())
            {
                pActiveSpeaker = &avatars[0];
            }
            voiceSystem.update(deltaTime, pActiveSpeaker);

            // =====================================================================
            // PASE 1: RENDERIZADO DEL MAPA DE PROFUNDIDAD PARA SOMBRAS DINÁMICAS
            // =====================================================================
            if (shadowMap.enabled)
            {
                shadowMap.bindForWriting();
                shadowDepthShader.use();
                shadowDepthShader.setMat4("lightSpaceMatrix", lightSpaceMatrix);
                shadowDepthShader.setBool("u_HasAnimation", false);

                for (auto* entity : entities)
                {
                    if (entity)
                    {
                        shadowDepthShader.setMat4("model", entity->getWorldMatrix());
                        if (entity->model)
                        {
                            entity->model->draw(shadowDepthShader);
                        }
                        else if (entity->cubeMesh)
                        {
                            entity->cubeMesh->draw();
                        }
                    }
                }

                for (const auto& av : avatars)
                {
                    av.drawShadow(shadowDepthShader);
                }
                crowdSim.draw(shadowDepthShader);
                doorSystem.drawShadow(shadowDepthShader);

                shadowMap.unbindWriting(display_w, display_h);
            }

            // =====================================================================
            // PASE 2: RENDERIZADO PRINCIPAL CON ILUMINACIÓN Y MATERIALES
            // =====================================================================
            glViewport(0, 0, display_w, display_h);
            glClearColor(0.08f, 0.10f, 0.14f, 1.0f); // Azul grisáceo profundo
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

            modelShader.use();
            modelShader.setMat4("view", view);
            modelShader.setMat4("projection", projection);
            modelShader.setVec3("viewPos", camera.Position);
            modelShader.setMat4("lightSpaceMatrix", lightSpaceMatrix);
            modelShader.setBool("u_HideRoof", hideRoof);

            // Parámetros de modelo de iluminación
            modelShader.setInt("u_LightingModel", (lightingModel == LightingModel::PHONG) ? 0 : 1);
            modelShader.setBool("u_ShadowsEnabled", shadowMap.enabled);
            modelShader.setFloat("u_ShadowBias", shadowMap.bias);
            modelShader.setBool("u_Blackout", enableBlackout);
            modelShader.setBool("u_GammaCorrection", enableGamma);

            // Parámetros de emergencia dinámica
            modelShader.setBool("u_EmergencyActive", emergency.active);
            modelShader.setVec3("u_EmergencyColor", emergency.color);
            modelShader.setFloat("u_EmergencyStrobeFreq", emergency.strobeFrequency);
            modelShader.setFloat("u_EmergencyIntensity", emergency.intensity);
            modelShader.setFloat("u_Time", currentFrame);

            // Uniforms de Luz Direccional
            modelShader.setVec3("dirLight.direction", dirLight.direction);
            modelShader.setVec3("dirLight.color", dirLight.color);
            modelShader.setFloat("dirLight.ambientIntensity", dirLight.ambientIntensity);
            modelShader.setFloat("dirLight.diffuseIntensity", dirLight.diffuseIntensity);
            modelShader.setFloat("dirLight.specularIntensity", dirLight.specularIntensity);
            modelShader.setBool("dirLight.enabled", dirLight.enabled);

            // Uniforms de Luces Puntuales (Array de hasta 4 luces)
            modelShader.setInt("u_NumPointLights", static_cast<int>(pointLights.size()));
            for (size_t i = 0; i < pointLights.size() && i < 4; ++i)
            {
                std::string base = "pointLights[" + std::to_string(i) + "].";
                modelShader.setVec3(base + "position", pointLights[i].position);
                modelShader.setVec3(base + "color", pointLights[i].color);
                modelShader.setFloat(base + "constant", pointLights[i].constant);
                modelShader.setFloat(base + "linear", pointLights[i].linear);
                modelShader.setFloat(base + "quadratic", pointLights[i].quadratic);
                modelShader.setFloat(base + "radius", pointLights[i].radius);
                modelShader.setFloat(base + "ambientIntensity", pointLights[i].ambientIntensity);
                modelShader.setFloat(base + "diffuseIntensity", pointLights[i].diffuseIntensity);
                modelShader.setFloat(base + "specularIntensity", pointLights[i].specularIntensity);
                modelShader.setBool(base + "enabled", pointLights[i].enabled);
            }

            // Parámetros de efectos de post-procesamiento (Viñeta Cinemática)
            modelShader.setVec2("u_Resolution", glm::vec2(static_cast<float>(display_w), static_cast<float>(display_h)));
            modelShader.setBool("u_VignetteEnabled", enableVignette);

            // Uniforms de Luz Focal / Linterna Táctica (Spotlight)
            spotLight.enabled = flashlightOn;
            if (flashlightOn)
            {
                spotLight.position = camera.Position;
                spotLight.direction = camera.Front;
                spotLight.color = glm::vec3(1.0f, 0.98f, 0.92f);
                spotLight.cutOff = glm::cos(glm::radians(15.0f));
                spotLight.outerCutOff = glm::cos(glm::radians(22.0f));
                spotLight.constant = 1.0f;
                spotLight.linear = 0.045f;
                spotLight.quadratic = 0.0075f;
                spotLight.ambientIntensity = 0.05f;
                spotLight.diffuseIntensity = 4.2f;
                spotLight.specularIntensity = 2.5f;
            }
            modelShader.setVec3("spotLight.position", spotLight.position);
            modelShader.setVec3("spotLight.direction", spotLight.direction);
            modelShader.setVec3("spotLight.color", spotLight.color);
            modelShader.setFloat("spotLight.cutOff", spotLight.cutOff);
            modelShader.setFloat("spotLight.outerCutOff", spotLight.outerCutOff);
            modelShader.setFloat("spotLight.constant", spotLight.constant);
            modelShader.setFloat("spotLight.linear", spotLight.linear);
            modelShader.setFloat("spotLight.quadratic", spotLight.quadratic);
            modelShader.setFloat("spotLight.ambientIntensity", spotLight.ambientIntensity);
            modelShader.setFloat("spotLight.diffuseIntensity", spotLight.diffuseIntensity);
            modelShader.setFloat("spotLight.specularIntensity", spotLight.specularIntensity);
            modelShader.setBool("spotLight.enabled", spotLight.enabled);

            // Vincular textura del mapa de sombras en GL_TEXTURE2
            shadowMap.bindForReading(GL_TEXTURE2);
            modelShader.setInt("shadowMap", 2);

            // Renderizar entidades aplicando Frustum Culling (Gribb-Hartmann)
            modelShader.setBool("u_HasAnimation", false);
            Frustum camFrustum = Frustum::createFrustumFromMatrix(projection * view);
            cullStats = CullStatistics();

            for (auto* entity : entities)
            {
                if (!entity) continue;
                cullStats.processedCPU++;

                if (enableFrustumCulling)
                {
                    if (camFrustum.isBoxVisible(entity->getWorldAABB()))
                    {
                        entity->draw(modelShader);
                        cullStats.sentToGPU++;
                    }
                    else
                    {
                        cullStats.culledEntities++;
                    }
                }
                else
                {
                    entity->draw(modelShader);
                    cullStats.sentToGPU++;
                }
            }

            // Renderizar la Multitud de Avatares (Integrantes y Multitud SFM)
            for (const auto& av : avatars)
            {
                av.draw(modelShader);
            }
            crowdSim.draw(modelShader);

            // Renderizar Puertas Arquitectónicas Interactivas
            doorSystem.draw(modelShader);

            // Renderizar Sistema de Partículas Atmosféricas y de Emergencia (Dust Motes, Chispas y Humo)
            particleSystem.draw(view, projection);

            // Renderizar Grafo de Navegación 3D si está activo
            if (showNavGraph)
            {
                navGraph.draw(view, projection, lineShader, activePath);
            }

            // Renderizar Cajas Delimitadoras (AABB)
            if (showAABB)
            {
                lineShader.use();
                lineShader.setMat4("view", view);
                lineShader.setMat4("projection", projection);

                for (size_t i = 0; i < entities.size(); ++i)
                {
                    bool isCurSelected = (static_cast<int>(i) == selectedEntityIndex);
                    glm::vec3 boxColor = isCurSelected ? glm::vec3(1.0f, 0.85f, 0.20f) : glm::vec3(0.20f, 0.70f, 0.90f);
                    aabbRenderer.draw(entities[i]->getWorldAABB(), lineShader, boxColor);
                }
            }

            // Renderizar Normales y Tangentes de depuración (Fase 2.c)
            if (showNormals || showTangents)
            {
                if (selectedEntityIndex >= 0 && selectedEntityIndex < static_cast<int>(entities.size()))
                {
                    drawEntityNormalsAndTangents(entities[selectedEntityIndex], view, projection, lineShader, showNormals, showTangents);
                }
            }

            // Renderizar Gizmo Propio 3D en la posición del objeto seleccionado (Fase 2.d)
            if (selectedEntityIndex >= 0 && selectedEntityIndex < static_cast<int>(entities.size()) && gizmo.type != GizmoType::None)
            {
                glm::vec3 pivot = entities[selectedEntityIndex]->transform.Position;
                gizmo.draw(view, projection, pivot, lineShader);
            }

            // =====================================================================
            // PASE 3: VIEWPORT SECUNDARIO CENITAL (PICTURE-IN-PICTURE CON FRUSTUM) (Fase 2.c)
            // =====================================================================
            if (showSecondaryViewport)
            {
                int pipW = display_w / 3;
                int pipH = display_h / 3;
                int pipX = display_w - pipW - 20;
                int pipY = display_h - pipH - 20;

                glEnable(GL_SCISSOR_TEST);
                glScissor(pipX, pipY, pipW, pipH);
                glViewport(pipX, pipY, pipW, pipH);

                glClearColor(0.04f, 0.05f, 0.08f, 1.0f);
                glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

                float pipAspect = (pipH > 0) ? (static_cast<float>(pipW) / static_cast<float>(pipH)) : 1.0f;
                glm::mat4 cenView = glm::lookAt(glm::vec3(0.0f, 45.0f, 0.0f), glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(0.0f, 0.0f, -1.0f));
                glm::mat4 cenProj = glm::ortho(-40.0f * pipAspect, 40.0f * pipAspect, -16.0f, 16.0f, 0.1f, 120.0f);

                // Renderizar geometría del edificio y entidades desde arriba
                modelShader.use();
                modelShader.setMat4("view", cenView);
                modelShader.setMat4("projection", cenProj);
                modelShader.setVec3("viewPos", glm::vec3(0.0f, 35.0f, 0.0f));

                for (auto* entity : entities)
                {
                    if (entity) entity->draw(modelShader);
                }
                for (const auto& av : avatars)
                {
                    av.draw(modelShader);
                }

                // Renderizar el Frustum de la cámara principal en 3D
                std::vector<glm::vec3> frustumCorners = MathPipeline::computeFrustumCorners(view, projection);
                drawFrustumWireframe(frustumCorners, camera.Position, cenView, cenProj, lineShader);

                glDisable(GL_SCISSOR_TEST);
                glViewport(0, 0, display_w, display_h);
            }

            // =====================================================================
            // PASE 4: RENDERIZADO DEL INSPECTOR UI
            // =====================================================================
            inspector.beginFrame();

            if (navMode == NavMode::FPS)
            {
                ImVec2 c(ImGui::GetIO().DisplaySize.x * 0.5f, ImGui::GetIO().DisplaySize.y * 0.5f);
                ImGui::GetForegroundDrawList()->AddCircle(c, 5.0f, IM_COL32(255, 255, 255, 200), 16, 1.5f);
            }

            sceneVisibility = enableBlackout ? 0.225f : 1.0f;

            // Dibujar etiquetas flotantes 3D sobre las cabezas de los avatares e integrantes (Fase 4b)
            ImDrawList* drawList = ImGui::GetForegroundDrawList();
            for (const auto& av : avatars)
            {
                glm::vec3 headWorld = av.transform.Position + glm::vec3(0.0f, 1.95f, 0.0f);
                glm::vec4 clip = projection * view * glm::vec4(headWorld, 1.0f);
                if (clip.w > 0.1f)
                {
                    glm::vec3 ndc = glm::vec3(clip) / clip.w;
                    if (ndc.x >= -1.0f && ndc.x <= 1.0f && ndc.y >= -1.0f && ndc.y <= 1.0f && ndc.z >= -1.0f && ndc.z <= 1.0f)
                    {
                        float screenX = (ndc.x * 0.5f + 0.5f) * display_w;
                        float screenY = (1.0f - (ndc.y * 0.5f + 0.5f)) * display_h;

                        std::string label = av.getDisplayName();
                        ImVec2 textSize = ImGui::CalcTextSize(label.c_str());
                        ImVec2 pos(screenX - textSize.x * 0.5f, screenY - textSize.y * 0.5f);

                        drawList->AddRectFilled(ImVec2(pos.x - 4, pos.y - 2), ImVec2(pos.x + textSize.x + 4, pos.y + textSize.y + 2),
                                                IM_COL32(20, 25, 35, 200), 4.0f);
                        ImU32 borderColor = IM_COL32(static_cast<int>(av.color.r * 255),
                                                     static_cast<int>(av.color.g * 255),
                                                     static_cast<int>(av.color.b * 255), 255);
                        drawList->AddRect(ImVec2(pos.x - 4, pos.y - 2), ImVec2(pos.x + textSize.x + 4, pos.y + textSize.y + 2),
                                          borderColor, 4.0f, 0, 1.5f);
                        drawList->AddText(pos, IM_COL32(255, 255, 255, 255), label.c_str());
                    }
                }
            }

            // Renderizado de Game HUD limpio y minimalista (siempre activo para navegación directa)
            if (showGameHUD)
            {
                float fps = ImGui::GetIO().Framerate;
                renderGameHUD(window, win_w, win_h, fps, emergency,
                              hideRoof, showNavGraph, enableBlackout, showInspector,
                              activeFloorView, navMode, &avatars, &doorSystem);
                voiceSystem.renderImGui(pActiveSpeaker, &crowdSim, &doorSystem, emergency.active, enableBlackout);
            }

            // El Inspector Gráfico Técnico solo se dibuja si el usuario o docente lo activa explícitamente con F1
            if (showInspector)
            {
                inspector.render(entities, selectedEntityIndex, camera, view, projection,
                                 win_w, win_h, currentMouseX, currentMouseY,
                                 lastRay, lastRayHit, lastHitDistance, lastHitPoint,
                                 autoRotate, autoRotateSpeed, showAABB, cursorCaptured,
                                 lightingModel, dirLight, pointLights, spotLight, shadowMap, emergency,
                                 &navGraph, &avatars, &activePath, &flySpeedScale, getNavModeName(navMode),
                                 &showNavGraph, &gizmo, &showSecondaryViewport, &showNormals, &showTangents,
                                 &enableNormalMapping, &enableRoughnessMapping,
                                 &enableFrustumCulling, &cullStats, &enableBlackout, &enableGamma, &sceneVisibility,
                                 &crowdSim);
            }
            inspector.endFrame();

            glfwSwapBuffers(window);
        }

        // Liberar texturas procedimentales y mapa de sombras
        glDeleteTextures(1, &floorTex);
        glDeleteTextures(1, &hazardTex);
        glDeleteTextures(1, &specGridTex);
        glDeleteTextures(1, &tileNormalMap);
        glDeleteTextures(1, &roughnessMap);
        shadowMap.cleanUp();

        // Limpiar contenedor global y buffers OpenGL antes de destruir el contexto GLFW
        g_Entities.clear();
        g_pBuildingEntity = nullptr;
        g_pAvatars = nullptr;
        g_pCrowdSim = nullptr;
        g_pNavGraph = nullptr;
        g_pDoorSystem = nullptr;
        g_pParticleSystem = nullptr;
        g_pVoiceSystem = nullptr;
        Avatar::cleanupStaticBuffers();
        gizmo.cleanup();
        inspector.shutdown();
    }

    glfwDestroyWindow(window);
    glfwTerminate();

    std::cout << "[Motor Grafico] Sistema cerrado exitosamente." << std::endl;
    return 0;
}

void performRaycastSelection(int windowWidth, int windowHeight, const glm::mat4& view, const glm::mat4& projection)
{
    if (g_Entities.empty() || windowWidth <= 0 || windowHeight <= 0)
        return;

    // 1. Construir rayo desde las coordenadas de ventana a espacio de mundo
    lastRay = Ray::fromScreen(currentMouseX, currentMouseY, windowWidth, windowHeight, view, projection);

    float closestHit = 1e9f;
    int hitIndex = -1;
    glm::vec3 bestHitPoint(0.0f);

    // 2. Probar intersección en dos fases (Fase A: filtro AABB, Fase B: Möller-Trumbore sobre triángulos reales)
    for (size_t i = 0; i < g_Entities.size(); ++i)
    {
        float tHit = 0.0f;
        glm::vec3 hitPt(0.0f);
        if (g_Entities[i]->intersectRay(lastRay, tHit, hitPt, true))
        {
            if (tHit > 0.0f && tHit < closestHit)
            {
                closestHit = tHit;
                bestHitPoint = hitPt;
                hitIndex = static_cast<int>(i);
            }
        }
    }

    // 3. Actualizar selección
    if (hitIndex != -1)
    {
        lastRayHit = true;
        lastHitDistance = closestHit;
        lastHitPoint = bestHitPoint;

        // Si se impactó el edificio arquitectónico, reportar coordenadas pero NUNCA cambiar su color/selección
        if (g_Entities[hitIndex] == g_pBuildingEntity)
        {
            selectedEntityIndex = -1;
            for (auto* e : g_Entities) if (e) e->isSelected = false;

            std::cout << "[Ray Casting] Pabellon UNT impactado en ("
                      << bestHitPoint.x << ", " << bestHitPoint.y << ", " << bestHitPoint.z
                      << ") | Distancia t: " << closestHit << " m" << std::endl;
        }
        else
        {
            selectedEntityIndex = hitIndex;
            for (size_t i = 0; i < g_Entities.size(); ++i)
            {
                g_Entities[i]->isSelected = (static_cast<int>(i) == selectedEntityIndex);
            }
            std::cout << "[Ray Casting] Objeto interactivo seleccionado: " << g_Entities[hitIndex]->name
                      << " | Distancia t: " << closestHit << " m" << std::endl;
        }
    }
    else
    {
        selectedEntityIndex = -1;
        lastRayHit = false;
        for (auto* e : g_Entities)
        {
            if (e) e->isSelected = false;
        }
        std::cout << "[Ray Casting] Clic en espacio vacio (deseleccionando)" << std::endl;
    }
}

void framebuffer_size_callback(GLFWwindow* window, int width, int height)
{
    (void)window;
    glViewport(0, 0, width, height);
}

static glm::vec3 currentPivot()
{
    if (selectedEntityIndex >= 0 && selectedEntityIndex < static_cast<int>(g_Entities.size()))
    {
        AABB b = g_Entities[selectedEntityIndex]->getWorldAABB();
        return (b.min + b.max) * 0.5f;
    }
    return glm::vec3(0.0f, 1.0f, 0.0f);
}

static void setNavMode(GLFWwindow* w, NavMode m)
{
    if (m == navMode) return;
    navMode = m;
    cursorCaptured = (m == NavMode::FPS);
    firstMouse = true;
    if (m == NavMode::Orbit || m == NavMode::Pan)
    {
        orbitPivot = currentPivot();
        orbitDistance = std::max(glm::length(camera.Position - orbitPivot), 0.5f);
    }
    setCursorMode(w, m != NavMode::Idle && m != NavMode::DraggingGizmo);
}

static void doSelection(GLFWwindow* w, double cx, double cy)
{
    int winW, winH, fbW, fbH;
    glfwGetWindowSize(w, &winW, &winH);
    glfwGetFramebufferSize(w, &fbW, &fbH);
    float aspect = (fbH > 0) ? static_cast<float>(fbW) / static_cast<float>(fbH) : 1.0f;
    currentMouseX = cx; currentMouseY = cy;
    performRaycastSelection(winW, winH, camera.getViewMatrix(), camera.getProjectionMatrix(aspect));
}

void window_focus_callback(GLFWwindow* w, int focused)
{
    if (!focused)
    {
        setNavMode(w, NavMode::Idle);
        lmbDown = lmbDragging = false;
        gizmo.resetInteraction();
    }
}

void mouse_button_callback(GLFWwindow* w, int button, int action, int mods)
{
    (void)mods;
    ImGuiIO& io = ImGui::GetIO();

    if (action == GLFW_PRESS)
    {
        if (navMode == NavMode::FPS)
        {
            // En modo FPS, no seleccionar entidades al hacer clic para no tapar la vista con cuadros amarillos
            return;
        }

        if (io.WantCaptureMouse)
            return;

        // Si hacemos clic en la pantalla de juego y el cursor estaba liberado, recapturar el cursor para control de cámara estilo juego
        if (button == GLFW_MOUSE_BUTTON_LEFT && (camera.mode == CameraMode::SEGUIMIENTO || navMode == NavMode::FPS))
        {
            if (!cursorCaptured)
            {
                cursorCaptured = true;
                setCursorMode(w, true);
                firstMouse = true;
                return;
            }
        }

        if (button == GLFW_MOUSE_BUTTON_LEFT)
        {
            // Verificar si el rayo intersecta con un eje del gizmo
            if (gizmo.type != GizmoType::None && selectedEntityIndex >= 0 && selectedEntityIndex < static_cast<int>(g_Entities.size()))
            {
                int winW, winH, fbW, fbH;
                glfwGetWindowSize(w, &winW, &winH);
                glfwGetFramebufferSize(w, &fbW, &fbH);
                float aspect = (fbH > 0) ? static_cast<float>(fbW) / static_cast<float>(fbH) : 1.0f;
                Ray r = Ray::fromScreen(currentMouseX, currentMouseY, winW, winH, camera.getViewMatrix(), camera.getProjectionMatrix(aspect));
                if (gizmo.updateInteraction(r, g_Entities[selectedEntityIndex], true))
                {
                    lmbDown = true;
                    lmbDragging = false;
                    setNavMode(w, NavMode::DraggingGizmo);
                    return;
                }
            }

            lmbDown = true;
            lmbDragging = false;
            glfwGetCursorPos(w, &lmbPressX, &lmbPressY);
        }
        else if (button == GLFW_MOUSE_BUTTON_RIGHT)
        {
            lmbDown = false;
            if (gizmo.isDragging) gizmo.resetInteraction();
            if (navMode != NavMode::FPS && camera.mode != CameraMode::SEGUIMIENTO)
            {
                setNavMode(w, NavMode::Look);
            }
        }
        else if (button == GLFW_MOUSE_BUTTON_MIDDLE)
        {
            lmbDown = false;
            if (gizmo.isDragging) gizmo.resetInteraction();
            setNavMode(w, NavMode::Pan);
        }
    }
    else // RELEASE
    {
        if (button == GLFW_MOUSE_BUTTON_LEFT)
        {
            if (gizmo.isDragging)
            {
                gizmo.resetInteraction();
                setNavMode(w, NavMode::Idle);
            }
            else if (lmbDown)
            {
                if (navMode == NavMode::Orbit)
                {
                    setNavMode(w, NavMode::Idle);
                }
                else if (navMode == NavMode::Idle && !lmbDragging)
                {
                    if (camera.mode != CameraMode::SEGUIMIENTO)
                    {
                        double x, y;
                        glfwGetCursorPos(w, &x, &y);
                        doSelection(w, x, y);
                    }
                }
            }
            lmbDown = lmbDragging = false;
        }
        else if (button == GLFW_MOUSE_BUTTON_RIGHT && navMode == NavMode::Look)
        {
            setNavMode(w, NavMode::Idle);
        }
        else if (button == GLFW_MOUSE_BUTTON_MIDDLE && navMode == NavMode::Pan)
        {
            setNavMode(w, NavMode::Idle);
        }
    }
}

void mouse_callback(GLFWwindow* w, double x, double y)
{
    currentMouseX = x;
    currentMouseY = y;

    // Si el gizmo está activo y siendo arrastrado, procesar arrastre continuo
    if (gizmo.isDragging && selectedEntityIndex >= 0 && selectedEntityIndex < static_cast<int>(g_Entities.size()))
    {
        int winW, winH, fbW, fbH;
        glfwGetWindowSize(w, &winW, &winH);
        glfwGetFramebufferSize(w, &fbW, &fbH);
        float aspect = (fbH > 0) ? static_cast<float>(fbW) / static_cast<float>(fbH) : 1.0f;
        Ray r = Ray::fromScreen(x, y, winW, winH, camera.getViewMatrix(), camera.getProjectionMatrix(aspect));
        gizmo.updateInteraction(r, g_Entities[selectedEntityIndex], true);
        return;
    }

    if (firstMouse)
    {
        lastX = static_cast<float>(x);
        lastY = static_cast<float>(y);
        firstMouse = false;
        return;
    }

    float dx = static_cast<float>(x) - lastX;
    float dy = lastY - static_cast<float>(y);
    lastX = static_cast<float>(x);
    lastY = static_cast<float>(y);

    // MODO VIDEOJUEGO / 3RA PERSONA AUTOMÁTICA (Estilo GTA / Vice City):
    // Cuando el cursor está capturado o se controla al avatar en 3ra persona (sin menús ImGui),
    // el ratón orienta directamente la cámara en tiempo real sin requerir clics sostenidos.
    if (cursorCaptured || (camera.mode == CameraMode::SEGUIMIENTO && !ImGui::GetIO().WantCaptureMouse))
    {
        camera.processMouseMovement(dx, dy);
        return;
    }

    if (navMode == NavMode::Idle)
    {
        // Actualizar eje hovered en el gizmo si el ratón pasa por encima
        if (!ImGui::GetIO().WantCaptureMouse && gizmo.type != GizmoType::None && selectedEntityIndex >= 0 && selectedEntityIndex < static_cast<int>(g_Entities.size()))
        {
            int winW, winH, fbW, fbH;
            glfwGetWindowSize(w, &winW, &winH);
            glfwGetFramebufferSize(w, &fbW, &fbH);
            float aspect = (fbH > 0) ? static_cast<float>(fbW) / static_cast<float>(fbH) : 1.0f;
            Ray r = Ray::fromScreen(x, y, winW, winH, camera.getViewMatrix(), camera.getProjectionMatrix(aspect));
            float p = 0.0f;
            gizmo.hoveredAxis = gizmo.intersectRay(r, g_Entities[selectedEntityIndex]->transform.Position, p);
        }

        if (lmbDown && !lmbDragging &&
            std::hypot(x - lmbPressX, y - lmbPressY) > DRAG_THRESHOLD_PX)
        {
            lmbDragging = true;
            setNavMode(w, NavMode::Orbit);
        }
        return;
    }

    switch (navMode)
    {
    case NavMode::Look:
    case NavMode::FPS:
        camera.processMouseMovement(dx, dy);
        break;
    case NavMode::Orbit:
        camera.processMouseMovement(dx, dy);
        camera.Position = orbitPivot - camera.Front * orbitDistance;
        break;
    case NavMode::Pan:
    {
        float k = 0.0015f * orbitDistance;
        camera.Position += (-camera.Right * dx + camera.Up * dy) * k;
        break;
    }
    default:
        break;
    }
}

void scroll_callback(GLFWwindow* w, double xoffset, double yoffset)
{
    (void)w;
    (void)xoffset;
    if (ImGui::GetIO().WantCaptureMouse) return;

    float y = static_cast<float>(yoffset);
    if (navMode == NavMode::Look || navMode == NavMode::FPS)
    {
        flySpeedScale = glm::clamp(flySpeedScale * (1.0f + 0.15f * y), 0.1f, 20.0f);
    }
    else
    {
        float dist = std::max(glm::length(camera.Position - currentPivot()), 0.5f);
        camera.Position += camera.Front * (y * dist * 0.1f);
    }
}

void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods)
{
    (void)scancode;
    (void)mods;

    if (action != GLFW_PRESS)
        return;

    ImGuiIO& io = ImGui::GetIO();
    if (io.WantTextInput)
        return;

    // Esc: si navMode != Idle o el cursor está capturado, libera el cursor y vuelve a Idle.
    if (key == GLFW_KEY_ESCAPE)
    {
        selectedEntityIndex = -1;
        for (auto* e : g_Entities) if (e) e->isSelected = false;
        if (gizmo.isDragging) gizmo.resetInteraction();
        cursorCaptured = false;
        setCursorMode(window, false);
        setNavMode(window, NavMode::Idle);
        return;
    }

    // TAB: alterna captura de cursor (Modo Juego estilo GTA con mouse orientado vs Cursor Libre para interfaz)
    if (key == GLFW_KEY_TAB)
    {
        cursorCaptured = !cursorCaptured;
        setCursorMode(window, cursorCaptured);
        firstMouse = true;
        std::cout << "[Controles] Modo Cursor: " << (cursorCaptured ? "CAPTURADO (Orientacion automatica de camara)" : "LIBERADO (Puntero libre para interfaz)") << std::endl;
        return;
    }

    // Q: Sentarse / Levantarse en carpetas, sillas y bancas de pasillo con ajuste inteligente de proximidad
    if (key == GLFW_KEY_Q)
    {
        if (camera.mode == CameraMode::SEGUIMIENTO && g_pAvatars && !g_pAvatars->empty())
        {
            int fIdx = camera.followAvatarIndex;
            if (fIdx >= 0 && fIdx < static_cast<int>(g_pAvatars->size()))
            {
                auto& av = (*g_pAvatars)[fIdx];
                if (av.isSitting)
                {
                    av.standUp();
                    std::cout << "[Avatar] Se ha levantado de la silla/banca\n";
                }
                else
                {
                    float bestDist = 2.0f;
                    int bestSeat = -1;
                    for (size_t s = 0; s < g_Seats.size(); ++s)
                    {
                        float d = glm::distance(av.transform.Position, g_Seats[s].pos);
                        if (d < bestDist)
                        {
                            bestDist = d;
                            bestSeat = static_cast<int>(s);
                        }
                    }
                    if (bestSeat >= 0)
                    {
                        av.sitOnSeat(g_Seats[bestSeat].pos, g_Seats[bestSeat].yaw);
                        g_seatNotification = "Sentado en: " + g_Seats[bestSeat].name;
                        g_seatNotificationTimer = 2.5f;
                        std::cout << "[Avatar] Sentado exitosamente en: " << g_Seats[bestSeat].name
                                  << " (" << g_Seats[bestSeat].type << ")\n";
                    }
                    else
                    {
                        g_seatNotification = "No hay sillas o carpetas cercanas (< 2.0 m). Acercate a un asiento.";
                        g_seatNotificationTimer = 3.5f;
                        std::cout << "[AVISO] No hay ninguna silla o banca cerca para sentarse (< 2.0 m)\n";
                    }
                }
            }
        }
    }

    // R: Repetir última respuesta vocal (exigido por Rúbrica 9.3)
    if (key == GLFW_KEY_R && g_pVoiceSystem && g_pAvatars && !g_pAvatars->empty())
    {
        int fIdx = camera.followAvatarIndex;
        if (fIdx < 0 || fIdx >= static_cast<int>(g_pAvatars->size())) fIdx = 0;
        g_pVoiceSystem->repeatLastResponse(&(*g_pAvatars)[fIdx]);
        std::cout << "[VoiceSystem] Repetición vocal solicitada con tecla [R]" << std::endl;
        return;
    }

    // Teclas 1, 2, 3: Entrar inmediatamente a Piso 1, Piso 2 o Piso 3 (modo FPS interior en Facultad UNT)
    if (key == GLFW_KEY_1)
    {
        selectedEntityIndex = -1;
        for (auto* e : g_Entities) if (e) e->isSelected = false;
        camera.Position = glm::vec3(43.0f, 1.60f, -11.0f);
        camera.Yaw = -90.0f;
        camera.Pitch = 0.0f;
        camera.updateCameraVectors();
        setNavMode(window, NavMode::FPS);
        activeFloorView = 1;
        std::cout << "[Navegacion] Entrando a PISO 1 (Planta Baja, Hall Central de Fisica y Escaleras)\n";
    }
    if (key == GLFW_KEY_2)
    {
        selectedEntityIndex = -1;
        for (auto* e : g_Entities) if (e) e->isSelected = false;
        camera.Position = glm::vec3(43.0f, 5.60f, -11.0f);
        camera.Yaw = -90.0f;
        camera.Pitch = 0.0f;
        camera.updateCameraVectors();
        setNavMode(window, NavMode::FPS);
        activeFloorView = 2;
        std::cout << "[Navegacion] Entrando a PISO 2 (Pasillo Central y Puente Aereo)\n";
    }
    if (key == GLFW_KEY_3)
    {
        selectedEntityIndex = -1;
        for (auto* e : g_Entities) if (e) e->isSelected = false;
        camera.Position = glm::vec3(43.0f, 9.60f, -11.0f);
        camera.Yaw = -90.0f;
        camera.Pitch = 0.0f;
        camera.updateCameraVectors();
        setNavMode(window, NavMode::FPS);
        activeFloorView = 3;
        std::cout << "[Navegacion] Entrando a PISO 3 (Laboratorios de Informatica y Aulas)\n";
    }
    // Tecla 4: Vista Exterior General
    if (key == GLFW_KEY_4)
    {
        selectedEntityIndex = -1;
        for (auto* e : g_Entities) if (e) e->isSelected = false;
        camera.Position = glm::vec3(43.0f, 28.0f, 35.0f);
        camera.Yaw = -90.0f;
        camera.Pitch = -25.0f;
        camera.updateCameraVectors();
        setNavMode(window, NavMode::Idle);
        activeFloorView = 4;
        std::cout << "[Navegacion] Vista Exterior General Aerea (Facultad UNT)\n";
    }

    // Teclas 5, 6, 7, 8, 9: Seleccionar directamente a cada uno de los 5 integrantes del equipo
    if (key >= GLFW_KEY_5 && key <= GLFW_KEY_9)
    {
        int targetIdx = key - GLFW_KEY_5;
        if (g_pAvatars && targetIdx < static_cast<int>(g_pAvatars->size()))
        {
            switchActiveAvatar(targetIdx, *g_pAvatars, camera, g_pCrowdSim, g_pNavGraph, g_pBuildingEntity);
        }
    }

    // Tecla X: Conmutar cíclicamente al siguiente integrante del equipo (estilo GTA V Character Switcher)
    if (key == GLFW_KEY_X)
    {
        if (g_pAvatars && !g_pAvatars->empty())
        {
            int nextIdx = (camera.followAvatarIndex + 1) % static_cast<int>(g_pAvatars->size());
            switchActiveAvatar(nextIdx, *g_pAvatars, camera, g_pCrowdSim, g_pNavGraph, g_pBuildingEntity);
        }
    }

    // F1: Alternar Inspector Tecnico del Docente
    if (key == GLFW_KEY_F1)
    {
        showInspector = !showInspector;
        std::cout << "[UI] Inspector Tecnico: " << (showInspector ? "ACTIVADO" : "OCULTO") << std::endl;
    }

    // F2: Alternar visualizacion de cajas delimitadoras AABB
    if (key == GLFW_KEY_F2)
    {
        showAABB = !showAABB;
        std::cout << "[Visualizacion] Cajas AABB: " << (showAABB ? "VISIBLES" : "OCULTAS") << std::endl;
    }

    // V: Alternar colision con muros vs Noclip (espectador)
    if (key == GLFW_KEY_V)
    {
        g_PlayerCollision.noclip = !g_PlayerCollision.noclip;
        std::cout << "[Fisica] Colision con muros: " << (g_PlayerCollision.noclip ? "DESACTIVADA (Noclip / Espectador)" : "ACTIVADA (Paredes impenetrables, escaleras 3D)") << std::endl;
    }

    // T: Alternar Corte de Techo / Cubierta (permite ver interiores desde arriba en 3D)
    if (key == GLFW_KEY_T)
    {
        hideRoof = !hideRoof;
        std::cout << "[Arquitectura] Corte de Techo: " << (hideRoof ? "SIN TECHO (Corte activo)" : "CON TECHO") << std::endl;
    }

    // B: Alternar Modo Apagon (Blackout)
    if (key == GLFW_KEY_B)
    {
        enableBlackout = !enableBlackout;
        std::cout << "[Iluminacion] Apagon (Blackout): " << (enableBlackout ? "ACTIVADO" : "DESACTIVADO") << std::endl;
    }

    // G: Alternar Grafo de Navegacion 3D
    if (key == GLFW_KEY_G)
    {
        showNavGraph = !showNavGraph;
        std::cout << "[NavGraph] Visualizacion de grafo: " << (showNavGraph ? "VISIBLE" : "OCULTO") << std::endl;
    }

    // C: Alternar control Manual (WASD) vs Autónomo (A*) del avatar en 3ra Persona
    if (key == GLFW_KEY_C)
    {
        if (g_pAvatars && !g_pAvatars->empty())
        {
            int fIdx = camera.followAvatarIndex;
            if (fIdx < 0 || fIdx >= static_cast<int>(g_pAvatars->size())) fIdx = 0;
            Avatar& av = (*g_pAvatars)[fIdx];

            if (camera.mode != CameraMode::SEGUIMIENTO)
            {
                camera.mode = CameraMode::SEGUIMIENTO;
                camera.followAvatarIndex = fIdx;
                av.isManualControlled = true;
                av.pauseNavigation();
                cursorCaptured = true;
                setCursorMode(window, true);
                firstMouse = true;
                std::cout << "[Avatar] Control manual en 3ra Persona activado (" << av.name << ")\n";
            }
            else
            {
                if (av.isManualControlled)
                {
                    // Cambiar a AUTONOMO con replanning dinámico desde posición física actual
                    av.isManualControlled = false;
                    if (g_pNavGraph)
                    {
                        int nearNode = g_pNavGraph->findClosestNode(av.transform.Position);
                        if (nearNode >= 0)
                        {
                            auto p = g_pNavGraph->findPathAStar(nearNode, av.goalNodeId);
                            if (!p.empty())
                            {
                                av.replanPath(g_pNavGraph->getPathWaypoints(p));
                                av.startNavigation();
                            }
                        }
                    }
                    if (g_pCrowdSim)
                    {
                        g_pCrowdSim->replanAgent(fIdx, av.transform.Position);
                    }
                    std::cout << "[Avatar] Modo AUTONOMO activado con replanning desde posicion actual (" << av.name << ")\n";
                }
                else
                {
                    // Cambiar a MANUAL
                    av.isManualControlled = true;
                    av.pauseNavigation();
                    std::cout << "[Avatar] Modo MANUAL activado (WASD / Flechas) (" << av.name << ")\n";
                }
            }
        }
    }

    // E: Interactuar con Puertas (Abrir / Cerrar suavemente estilo videojuegos)
    if (key == GLFW_KEY_E)
    {
        if (g_pDoorSystem)
        {
            if (!g_pDoorSystem->toggleNearestPortal())
            {
                std::cout << "[Interaccion] No hay puertas en rango cercano (Acercate a menos de 3.6m y mira hacia la puerta)\n";
            }
        }
    }

    // L: Alternar Linterna Táctica (Spotlight acoplado a la cámara)
    if (key == GLFW_KEY_L)
    {
        flashlightOn = !flashlightOn;
        std::cout << "[Efectos] Linterna Tactica: " << (flashlightOn ? "ENCENDIDA (Spotlight camara)" : "APAGADA") << std::endl;
    }

    // P: Pausar / Iniciar giro de la entidad seleccionada
    if (key == GLFW_KEY_P)
    {
        autoRotate = !autoRotate;
    }

    // R: Restablecer cámara y transformaciones individuales de cada entidad (Shift+R o en modo libre)
    if (key == GLFW_KEY_R)
    {
        if (camera.mode != CameraMode::SEGUIMIENTO || (mods & GLFW_MOD_SHIFT))
        {
            for (auto* entity : g_Entities)
            {
                if (entity)
                    entity->resetTransform();
            }
            autoRotate = false;
            camera.reset();
            gizmo.resetInteraction();
            std::cout << "[Transform] Transformaciones y camara restablecidas a valores iniciales\n";
        }
    }

    // M: Alternar entre modelo Phong y Blinn-Phong
    if (key == GLFW_KEY_M)
    {
        lightingModel = (lightingModel == LightingModel::PHONG) ? LightingModel::BLINN_PHONG : LightingModel::PHONG;
        std::cout << "[Iluminacion] Modelo conmutado a: "
                  << ((lightingModel == LightingModel::PHONG) ? "PHONG" : "BLINN-PHONG") << std::endl;
    }

    // F: Transición cíclica de la máquina de estados de emergencia (Normal -> Alerta -> Evacuación -> Normal)
    if (key == GLFW_KEY_F)
    {
        if (emergency.state == EmergencyState::NORMAL)
        {
            emergency.state = EmergencyState::ALERTA;
            emergency.active = true;
            std::cout << "[Emergencia] Estado cambiado a: ALERTA (Alarma estroboscopica a 1.5 Hz)" << std::endl;
        }
        else if (emergency.state == EmergencyState::ALERTA)
        {
            emergency.state = EmergencyState::EVACUACION;
            emergency.active = true;
            if (g_pAvatars)
            {
                for (auto& av : *g_pAvatars) av.startNavigation();
            }
            if (g_pCrowdSim)
            {
                g_pCrowdSim->startEvacuation();
            }
            std::cout << "[Emergencia] Estado cambiado a: EVACUACION (Multitud SFM en movimiento)" << std::endl;
        }
        else
        {
            emergency.state = EmergencyState::NORMAL;
            emergency.active = false;
            if (g_pAvatars)
            {
                for (auto& av : *g_pAvatars) av.resetToStart();
            }
            if (g_pCrowdSim)
            {
                g_pCrowdSim->resetSimulation();
            }
            std::cout << "[Emergencia] Estado restablecido a: NORMAL" << std::endl;
        }
    }

    // F12: Captura de pantalla
    if (key == GLFW_KEY_F12)
    {
        int fbW, fbH;
        glfwGetFramebufferSize(window, &fbW, &fbH);
        captureScreenshot("screenshot_manual.png", fbW, fbH);
    }
}

void processInput(GLFWwindow* window)
{
    ImGuiIO& io = ImGui::GetIO();

    if (!io.WantTextInput)
    {
        float speedFactor = flySpeedScale * (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS ? 2.2f : 1.0f);
        float moveSpeed = camera.MovementSpeed * speedFactor;

        // Vector horizontal de vista (Plano XZ según LearnOpenGL para cámara FPS)
        glm::vec3 hFront(camera.Front.x, 0.0f, camera.Front.z);
        if (glm::length(hFront) > 1e-4f)
        {
            hFront = glm::normalize(hFront);
        }
        else
        {
            hFront = glm::vec3(0.0f, 0.0f, -1.0f);
        }

        glm::vec3 hRight(camera.Right.x, 0.0f, camera.Right.z);
        if (glm::length(hRight) > 1e-4f)
        {
            hRight = glm::normalize(hRight);
        }
        else
        {
            hRight = glm::vec3(1.0f, 0.0f, 0.0f);
        }

        glm::vec3 moveDelta(0.0f);
        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS)
            moveDelta += hFront;
        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS)
            moveDelta -= hFront;
        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS)
            moveDelta -= hRight;
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS)
            moveDelta += hRight;

        if (glm::length(moveDelta) > 1e-4f)
        {
            moveDelta = glm::normalize(moveDelta) * (moveSpeed * deltaTime);
        }

        // Zoom de Inspección Arquitectónica con Clic Derecho (RMB)
        bool isRmbDown = (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS);
        float desiredFov = isRmbDown ? 24.0f : 45.0f;
        camera.FOV = glm::mix(camera.FOV, desiredFov, std::min(1.0f, deltaTime * 12.0f));

        if (camera.mode == CameraMode::SEGUIMIENTO && g_pAvatars && !g_pAvatars->empty())
        {
            // Control manual en tercera persona del avatar activo
            int fIdx = camera.followAvatarIndex;
            if (fIdx < 0 || fIdx >= static_cast<int>(g_pAvatars->size())) fIdx = 0;
            Avatar& av = (*g_pAvatars)[fIdx];

            if (av.isManualControlled)
            {
                // 1. Salto del Avatar con Barra Espaciadora [SPACE]
                if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS)
                {
                    g_PlayerCollision.jump(5.2f);
                }

                // 2. Agachado del Avatar con [LEFT_CONTROL] o [C]
                bool crouchKeyDown = (glfwGetKey(window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_LEFT_ALT) == GLFW_PRESS);
                g_PlayerCollision.setCrouch(crouchKeyDown);

                // Modulación visual de escala del avatar al agacharse
                float targetScaleY = crouchKeyDown ? 0.65f : 1.0f;
                av.transform.Scale.y = glm::mix(av.transform.Scale.y, targetScaleY, std::min(1.0f, deltaTime * 14.0f));

                glm::vec3 avatarMove(0.0f);
                if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS)
                    avatarMove += hFront;
                if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS)
                    avatarMove -= hFront;
                if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS)
                    avatarMove -= hRight;
                if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS)
                    avatarMove += hRight;

                float effectiveSpeed = av.speed;
                if (crouchKeyDown) effectiveSpeed *= 0.50f;
                else if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) effectiveSpeed *= 1.60f;

                glm::vec3 moveStep(0.0f);
                if (glm::length(avatarMove) > 1e-4f)
                {
                    moveStep = glm::normalize(avatarMove) * (effectiveSpeed * deltaTime);
                }

                if (glfwGetKey(window, GLFW_KEY_R) == GLFW_PRESS)
                {
                    av.setAnimationState(AvatarAnimState::Alert);
                    av.getAnimator().updateAnimation(deltaTime);
                }
                else if (!g_PlayerCollision.noclip)
                {
                    glm::vec3 newFootPos = g_PlayerCollision.resolveFootMovement(av.transform.Position, moveStep, g_pBuildingEntity, deltaTime);
                    glm::vec3 actualDelta = newFootPos - av.transform.Position;
                    av.applyManualLocomotion(actualDelta, deltaTime, avatarMove);
                }
                else
                {
                    av.applyManualLocomotion(moveStep, deltaTime, avatarMove);
                }
            }
        }
        else if (navMode == NavMode::FPS && !g_PlayerCollision.noclip)
        {
            // Salto físico en primera persona con Barra Espaciadora
            if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS)
            {
                g_PlayerCollision.jump(5.2f);
            }

            // Agachado físico
            bool crouchKeyDown = (glfwGetKey(window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_LEFT_ALT) == GLFW_PRESS);
            g_PlayerCollision.setCrouch(crouchKeyDown);

            // Modulación de velocidad según carrera o sigilo
            if (crouchKeyDown)
            {
                moveDelta *= 0.50f;
            }
            else if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS)
            {
                moveDelta *= 1.60f;
            }

            // Head Bobbing dinámico al caminar/correr sobre el suelo
            static float s_walkTimer = 0.0f;
            if (glm::length(glm::vec2(moveDelta.x, moveDelta.z)) > 1e-4f && g_PlayerCollision.isGrounded)
            {
                float bobFreq = (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) ? 14.0f : 9.5f;
                s_walkTimer += deltaTime * bobFreq;
                camera.Position.y += std::sin(s_walkTimer) * 0.012f;
            }
            else
            {
                s_walkTimer = 0.0f;
            }

            // Locomoción física en primera persona: resolución de colisiones contra muros, salto y escaleras
            camera.Position = g_PlayerCollision.resolveMovement(camera.Position, moveDelta, g_pBuildingEntity, deltaTime);
        }
        else
        {
            // Modo vuelo libre (Noclip o vista exterior)
            if (navMode == NavMode::FPS)
            {
                camera.Position += moveDelta;
            }
            else
            {
                // En modo exterior / órbita, W/S usan el vector Front completo en 3D
                if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS)
                    camera.processKeyboard(CameraMovement::FORWARD, deltaTime * speedFactor);
                if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS)
                    camera.processKeyboard(CameraMovement::BACKWARD, deltaTime * speedFactor);
                if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS)
                    camera.processKeyboard(CameraMovement::LEFT, deltaTime * speedFactor);
                if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS)
                    camera.processKeyboard(CameraMovement::RIGHT, deltaTime * speedFactor);
            }

            if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS)
                camera.processKeyboard(CameraMovement::UP, deltaTime * speedFactor);
            if (glfwGetKey(window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS)
                camera.processKeyboard(CameraMovement::DOWN, deltaTime * speedFactor);
        }

        // Control por teclado del objeto seleccionado: J/L (Yaw), I/K (Pitch), U/O (Escala)
        if (selectedEntityIndex >= 0 && selectedEntityIndex < static_cast<int>(g_Entities.size()))
        {
            Entity* selected = g_Entities[selectedEntityIndex];
            float rotStep = 90.0f * deltaTime;

            if (glfwGetKey(window, GLFW_KEY_J) == GLFW_PRESS)
                selected->transform.Rotation.y -= rotStep;
            if (glfwGetKey(window, GLFW_KEY_L) == GLFW_PRESS)
                selected->transform.Rotation.y += rotStep;
            if (glfwGetKey(window, GLFW_KEY_I) == GLFW_PRESS)
                selected->transform.Rotation.x -= rotStep;
            if (glfwGetKey(window, GLFW_KEY_K) == GLFW_PRESS)
                selected->transform.Rotation.x += rotStep;

            selected->transform.Rotation.x = normalizeAngle(selected->transform.Rotation.x);
            selected->transform.Rotation.y = normalizeAngle(selected->transform.Rotation.y);
            selected->transform.Rotation.z = normalizeAngle(selected->transform.Rotation.z);

            if (glfwGetKey(window, GLFW_KEY_U) == GLFW_PRESS)
                selected->transform.Scale = glm::max(glm::vec3(0.1f), selected->transform.Scale - glm::vec3(1.0f * deltaTime));
            if (glfwGetKey(window, GLFW_KEY_O) == GLFW_PRESS)
                selected->transform.Scale += glm::vec3(1.0f * deltaTime);
        }
    }
}
