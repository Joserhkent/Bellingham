// Gemelo digital del pabellón de Informática (Facultad UNT): render OpenGL 3.3, simulación de evacuación
// con paso fijo, y consola multimodal de voz (Whisper + Claude/reglas + espeak-ng + visemas).
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include "core/Platform.h"

#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <imgui.h>
#include <nlohmann/json.hpp>

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <memory>
#include <vector>

#include "core/AABBRenderer.h"
#include "core/Camera.h"
#include "core/CubeMesh.h"
#include "core/DoorSystem.h"
#include "core/Entity.h"
#include "core/Frustum.h"
#include "core/Light.h"
#include "core/Material.h"
#include "core/MathPipeline.h"
#include "core/Model.h"
#include "core/ParticleSystem.h"
#include "core/PlayerCollision.h"
#include "core/Ray.h"
#include "core/Shader.h"
#include "core/ShadowMap.h"
#include "core/TextureGenerator.h"
#include "core/Transform.h"

#include "app/CommandEval.h"
#include "app/CommandExecutor.h"
#include "app/VoiceBench.h"
#include "nav/Avatar.h"
#include "nav/NavMesh.h"
#include "sim/CrowdSimulator.h"
#include "ui/Gizmo.h"
#include "ui/Inspector.h"
#include "ui/VoicePanel.h"
#include "voice/VoiceContext.h"
#include "voice/VoicePipeline.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb/stb_image_write.h>

namespace
{
    const unsigned int SCR_WIDTH = 1280;
    const unsigned int SCR_HEIGHT = 720;
    constexpr double DRAG_THRESHOLD_PX = 4.0;
    constexpr float kEyeHeight = 1.60f;

    // ---------------------------------------------------------------- estado global (callbacks de GLFW)
    Camera camera(glm::vec3(43.0f, 28.0f, 30.0f), glm::vec3(0.0f, 1.0f, 0.0f), -90.0f, -30.0f);
    LightingModel lightingModel = LightingModel::BLINN_PHONG;
    DirectionalLight dirLight;
    std::vector<PointLight> pointLights;
    SpotLight spotLight;
    EmergencyLighting emergency;
    LightingControl lights;
    Gizmo gizmo;

    enum class NavMode { Idle, Look, Orbit, Pan, FPS, DraggingGizmo };
    NavMode navMode = NavMode::Idle;
    bool lmbDown = false, lmbDragging = false;
    double lmbPressX = 0.0, lmbPressY = 0.0;
    glm::vec3 orbitPivot(0.0f);
    float orbitDistance = 5.0f;
    float flySpeedScale = 1.0f;
    float lastX = SCR_WIDTH / 2.0f, lastY = SCR_HEIGHT / 2.0f;
    double currentMouseX = lastX, currentMouseY = lastY;
    bool firstMouse = true;
    bool cursorCaptured = false;
    float deltaTime = 0.0f;

    // Visualización
    bool showNav = false, showNavCells = false, showSecondaryViewport = true, showNormals = false, showTangents = false;
    bool enableNormalMapping = true, enableRoughnessMapping = true, enableVignette = true, enableFrustumCulling = true;
    bool showInspector = false, showGameHUD = true, showVoice = false, showHelp = false, showTeacher = false, hideRoof = false, showAABB = false, showCrowd = true;
    bool autoRotate = false;
    float autoRotateSpeed = 35.0f;
    int activeFloorView = 4;

    // Selección (ray casting)
    int selectedEntityIndex = -1;
    Ray lastRay;
    bool lastRayHit = false;
    float lastHitDistance = 0.0f;
    glm::vec3 lastHitPoint(0.0f);
    std::vector<Entity*> g_Entities;
    Entity::HitInfo g_pickHit;   // copia del triángulo elegido (lastHit lo sobrescriben otras consultas, p.ej. la cámara)
    Entity* g_pBuildingEntity = nullptr;

    // Integrantes
    std::vector<Avatar>* g_pAvatars = nullptr;
    std::vector<int> g_teamAgent;           // avatar i -> agente del simulador
    bool g_manualControl = false;           // el integrante seguido lo maneja el usuario (WASD)
    PlayerCollision g_PlayerCollision;
    CrowdSimulator* g_pSim = nullptr;
    NavMesh* g_pNav = nullptr;
    DoorSystem* g_pDoors = nullptr;
    VoicePipeline* g_pVoice = nullptr;
    GLFWwindow* g_Window = nullptr;

    // Prueba final: el docente coloca una emergencia "no anunciada" o modifica un obstáculo con un clic
    enum class PlaceMode { None, Fire, Earthquake, Obstacle, MoveObstacle };
    PlaceMode g_placeMode = PlaceMode::None;
    std::string g_placeMsg;
    std::function<void()> g_onObstaclesChanged;

    bool placeAtCursor(const Ray& ray)
    {
        if (!g_pSim || !g_pNav || !g_pBuildingEntity) return false;
        float t = 0.0f;
        glm::vec3 hit(0.0f);
        if (!g_pBuildingEntity->intersectRay(ray, t, hit, true))
        {
            g_placeMsg = "El clic no toco el edificio.";
            return false;
        }
        const int n = g_pNav->nearestNode(hit, 2.5f, true);
        if (n < 0)
        {
            g_placeMsg = "Ese punto no es un piso transitable (use [T] Corte para ver el interior).";
            return false;
        }
        const glm::vec3 p = g_pNav->nodePosition(n);
        const std::string where = g_pNav->describeLocation(p);
        switch (g_placeMode)
        {
        case PlaceMode::Fire: g_pSim->igniteAt(p, where); g_placeMsg = "Incendio iniciado en " + where + "."; break;
        case PlaceMode::Earthquake: g_pSim->earthquakeAt(p, where); g_placeMsg = "Sismo: escombros en " + where + "."; break;
        case PlaceMode::Obstacle: g_pSim->placeObstacle(p, 0.9f); g_placeMsg = "Obstaculo colocado en " + where + "."; break;
        case PlaceMode::MoveObstacle:
            g_placeMsg = g_pSim->moveLastObstacle(p) ? "Obstaculo movido a " + where + "." : "No hay obstaculos colocados.";
            break;
        default: return false;
        }
        if (g_onObstaclesChanged) g_onObstaclesChanged();
        std::cout << "[PruebaFinal] " << g_placeMsg << "\n";
        g_placeMode = PlaceMode::None;
        return true;
    }
    float g_bobPhase = 0.0f;

    struct SeatInfo
    {
        std::string name, type;          // type: desk | teacher | bench
        glm::vec3 pos{0.0f};             // centro de la superficie del asiento (mundo)
        float seatHeight{0.45f};
        bool hasFacing{false};
        glm::vec3 facing{0.0f, 0.0f, -1.0f};    // hacia el tablero (carpetas y escritorios)
        glm::vec3 benchAxis{1.0f, 0.0f, 0.0f};  // eje largo (bancas: el lado lo decide quien se sienta)
    };
    std::vector<SeatInfo> g_Seats;
    const InspectorSim* g_pDisplay = nullptr;
    float g_fpsAvg = 0.0f;   // media móvil que ignora pausas > 0.25 s (carga de modelos, escritura de capturas)   // salida de color (AgX / exposición) editada en el Inspector
    std::string g_notice;
    float g_noticeTimer = 0.0f;

    void notify(const std::string& s, float seconds = 3.0f)
    {
        g_notice = s;
        g_noticeTimer = seconds;
        std::cout << "[Aviso] " << s << "\n";
    }

    // assets/data/seats_v2.json: anclajes calculados con tools/export_seats_v2.py a partir de la geometría y la
    // matrix_world de cada mueble de Facultad_UNT.blend (solo lectura). Incluye carpetas, escritorios docentes y bancas.
    void loadSeats(const std::string& path)
    {
        g_Seats.clear();
        std::ifstream f(path);
        const auto j = nlohmann::json::parse(f, nullptr, false);
        if (j.is_discarded() || !j.contains("seats")) { std::cout << "[Asientos] no se pudo leer " << path << "\n"; return; }
        for (const auto& s : j["seats"])
        {
            if (!s.contains("pos") || s["pos"].size() != 3) continue;
            SeatInfo seat;
            seat.name = s.value("name", "");
            seat.type = s.value("type", "");
            seat.seatHeight = s.value("seat_height", 0.45f);
            seat.pos = glm::vec3(s["pos"][0].get<float>(), s["pos"][1].get<float>(), s["pos"][2].get<float>());
            if (s.contains("facing") && s["facing"].size() == 2)
            {
                seat.hasFacing = true;
                seat.facing = glm::normalize(glm::vec3(s["facing"][0].get<float>(), 0.0f, s["facing"][1].get<float>()));
            }
            if (s.contains("bench_axis") && s["bench_axis"].size() == 2)
                seat.benchAxis = glm::normalize(glm::vec3(s["bench_axis"][0].get<float>(), 0.0f, s["bench_axis"][1].get<float>()));
            g_Seats.push_back(seat);
        }
        std::cout << "[Asientos] " << g_Seats.size() << " asientos cargados (carpetas, docentes y bancas)\n";
    }

    void setCursorMode(GLFWwindow* window, bool captured)
    {
        if (glfwRawMouseMotionSupported()) glfwSetInputMode(window, GLFW_RAW_MOUSE_MOTION, captured ? GLFW_TRUE : GLFW_FALSE);
        glfwSetInputMode(window, GLFW_CURSOR, captured ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
    }

    float normalizeAngle(float a)
    {
        a = std::fmod(a, 360.0f);
        return a < 0.0f ? a + 360.0f : a;
    }

    void captureScreenshot(const std::string& path, int width, int height)
    {
        std::vector<unsigned char> pixels(static_cast<size_t>(width) * height * 3);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
        std::vector<unsigned char> flipped(pixels.size());
        for (int y = 0; y < height; ++y)
            std::memcpy(&flipped[static_cast<size_t>(y) * width * 3], &pixels[static_cast<size_t>(height - 1 - y) * width * 3], static_cast<size_t>(width) * 3);
        stbi_write_png(path.c_str(), width, height, 3, flipped.data(), width * 3);
        std::cout << "[Captura] " << path << "\n";
    }

    int activeAvatar()
    {
        if (!g_pAvatars || g_pAvatars->empty()) return -1;
        return std::clamp(camera.followAvatarIndex, 0, static_cast<int>(g_pAvatars->size()) - 1);
    }

    int activeAgentIndex()
    {
        const int a = activeAvatar();
        return a >= 0 && a < static_cast<int>(g_teamAgent.size()) ? g_teamAgent[a] : -1;
    }

    std::string activeAgentKey()
    {
        const int i = activeAgentIndex();
        return (g_pSim && i >= 0) ? g_pSim->agents()[i].memberKey : std::string();
    }

    void setNavMode(GLFWwindow* w, NavMode m);

    glm::vec3 floorEntryPoint(int floor)
    {
        // Celda transitable más cercana al hall central del piso (sin teletransportar dentro de muros)
        if (!g_pNav) return glm::vec3(43.0f, NavMesh::floorElevation(floor), -6.0f);
        int n = g_pNav->nearestNode(glm::vec3(43.0f, NavMesh::floorElevation(floor), -6.0f), 15.0f, true);
        return n >= 0 ? g_pNav->nodePosition(n) : glm::vec3(43.0f, NavMesh::floorElevation(floor), -6.0f);
    }

    void enterFloor(GLFWwindow* window, int floor)
    {
        selectedEntityIndex = -1;
        for (auto* e : g_Entities) if (e) e->isSelected = false;
        if (floor >= 1 && floor <= 3)
        {
            camera.mode = CameraMode::LIBRE;   // sale del seguimiento: si no, la cámara vuelve al integrante
            camera.IsOrthographic = false;
            camera.Position = floorEntryPoint(floor) + glm::vec3(0.0f, kEyeHeight, 0.0f);
            camera.Yaw = 0.0f;
            camera.Pitch = 0.0f;
            camera.updateCameraVectors();
            setNavMode(window, NavMode::FPS);
        }
        else
        {
            camera.mode = CameraMode::LIBRE;
            camera.IsOrthographic = false;
            camera.Position = glm::vec3(43.0f, 28.0f, 30.0f);
            camera.Yaw = -90.0f;
            camera.Pitch = -30.0f;
            camera.updateCameraVectors();
            setNavMode(window, NavMode::Idle);
        }
        activeFloorView = floor;
    }

    void switchActiveAvatar(int newIdx)
    {
        if (!g_pAvatars || newIdx < 0 || newIdx >= static_cast<int>(g_pAvatars->size())) return;
        const int old = activeAvatar();
        if (g_manualControl && old >= 0 && old != newIdx && g_pSim) g_pSim->setManual(g_teamAgent[old], false);
        g_manualControl = false;
        camera.followAvatarIndex = newIdx;
        camera.mode = CameraMode::SEGUIMIENTO;
        camera.IsOrthographic = false;
        camera.currentFollowDistance = camera.desiredFollowDistance = 3.5f;
        navMode = NavMode::Idle;
        cursorCaptured = true;
        if (g_Window) setCursorMode(g_Window, true);
        firstMouse = true;
        std::cout << "[Integrante] Siguiendo a " << (*g_pAvatars)[newIdx].name << "\n";
    }

    void setManualControl(bool manual)
    {
        const int av = activeAvatar();
        if (av < 0 || !g_pSim) return;
        const int ai = g_teamAgent[av];
        if (manual == g_manualControl) return;
        g_manualControl = manual;
        g_pSim->setManual(ai, manual);
        if (manual)
        {
            g_PlayerCollision.noclip = false;
            camera.mode = CameraMode::SEGUIMIENTO;
            notify((*g_pAvatars)[av].name + ": control manual (WASD)");
        }
        else
        {
            // Al volver a automático: si hay emergencia evacúa replanificando desde su posición actual
            if (g_pSim->alarmActive()) g_pSim->commandEvacuate(ai, "", nullptr);
            notify((*g_pAvatars)[av].name + (g_pSim->alarmActive() ? ": automatico, replanifica su evacuacion" : ": automatico"));
        }
    }

    // Al levantarse se vuelve a una celda transitable del mismo piso (nunca dentro de una carpeta ni del forjado)
    void standUpSafely(Avatar& av)
    {
        if (!av.isSitting) return;
        av.standUp();
        if (!g_pNav) return;
        const glm::vec3 p = av.transform.Position;
        if (g_pNav->walkable(p, true)) return;
        const int n = g_pNav->nearestNode(p, 6.0f, true);
        if (n >= 0 && NavMesh::floorFromHeight(g_pNav->nodePosition(n).y) == NavMesh::floorFromHeight(p.y + 0.3f))
            av.transform.Position = g_pNav->nodePosition(n);
    }

    void trySit(Avatar& av)
    {
        if (av.isSitting) { standUpSafely(av); return; }
        float best = 1.6f;
        int idx = -1;
        for (size_t s = 0; s < g_Seats.size(); ++s)
        {
            const SeatInfo& st = g_Seats[s];
            const float floorY = st.pos.y - st.seatHeight;
            if (std::abs(floorY - av.transform.Position.y) > 0.6f) continue;       // solo asientos del mismo piso
            bool taken = false;                                                     // no sentarse encima de otro integrante
            for (const auto& o : *g_pAvatars)
                if (&o != &av && o.isSitting && glm::distance(glm::vec2(o.transform.Position.x, o.transform.Position.z), glm::vec2(st.pos.x, st.pos.z)) < 0.35f) taken = true;
            if (taken) continue;
            const float d = glm::distance(glm::vec2(av.transform.Position.x, av.transform.Position.z), glm::vec2(st.pos.x, st.pos.z));
            if (d < best) { best = d; idx = static_cast<int>(s); }
        }
        if (idx >= 0)
        {
            const SeatInfo& st = g_Seats[idx];
            glm::vec3 facing = st.facing;
            if (!st.hasFacing)
            {
                // Banca: se mira hacia el lado desde el que se llega (perpendicular al eje largo)
                glm::vec3 n(-st.benchAxis.z, 0.0f, st.benchAxis.x);
                const glm::vec3 toAvatar = av.transform.Position - st.pos;
                if (glm::dot(n, toAvatar) < 0.0f) n = -n;
                facing = n;
            }
            av.sitOnSeatSurface(st.pos, Avatar::yawForDirection(facing), st.seatHeight);
            const char* what = st.type == "teacher" ? "escritorio docente" : (st.type == "bench" ? "banca" : "carpeta");
            notify(std::string("Sentado en ") + what + " (" + st.name + ")", 2.5f);
        }
        else
        {
            notify("No hay asientos libres a menos de 1.6 m en este piso", 2.5f);
        }
    }

    // -------------------------------------------------------------------- utilidades de dibujo de depuración
    void drawLines(const std::vector<glm::vec3>& pts, const glm::vec3& color, const glm::mat4& view, const glm::mat4& proj, const Shader& s)
    {
        static unsigned int vao = 0, vbo = 0;
        if (pts.empty()) return;
        if (!vao)
        {
            glGenVertexArrays(1, &vao);
            glGenBuffers(1, &vbo);
            glBindVertexArray(vao);
            glBindBuffer(GL_ARRAY_BUFFER, vbo);
            glEnableVertexAttribArray(0);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(glm::vec3), nullptr);
        }
        s.use();
        s.setMat4("view", view);
        s.setMat4("projection", proj);
        s.setMat4("model", glm::mat4(1.0f));
        s.setVec3("lineColor", color);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(pts.size() * sizeof(glm::vec3)), pts.data(), GL_DYNAMIC_DRAW);
        glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(pts.size()));
        glBindVertexArray(0);
    }

    void drawFrustumWireframe(const std::vector<glm::vec3>& c, const glm::vec3& eye, const glm::mat4& view, const glm::mat4& proj, const Shader& s)
    {
        if (c.size() < 8) return;
        drawLines({ c[0], c[1], c[1], c[2], c[2], c[3], c[3], c[0] }, glm::vec3(0, 1, 1), view, proj, s);
        drawLines({ c[4], c[5], c[5], c[6], c[6], c[7], c[7], c[4] }, glm::vec3(1, 0.2f, 1), view, proj, s);
        drawLines({ c[0], c[4], c[1], c[5], c[2], c[6], c[3], c[7], eye, c[0], eye, c[1], eye, c[2], eye, c[3] }, glm::vec3(1, 0.95f, 0.15f), view, proj, s);
    }

    void drawEntityNormalsAndTangents(const Entity* e, const glm::mat4& view, const glm::mat4& proj, const Shader& s, bool normals, bool tangents)
    {
        if (!e) return;
        const glm::mat4 M = e->getWorldMatrix();
        const glm::mat3 N = glm::mat3(glm::transpose(glm::inverse(M)));
        std::vector<glm::vec3> nl, tl;
        auto add = [&](const glm::vec3& p, const glm::vec3& n, const glm::vec3& t) {
            const glm::vec3 pw = glm::vec3(M * glm::vec4(p, 1.0f));
            if (normals) { nl.push_back(pw); nl.push_back(pw + glm::normalize(N * n) * 0.45f); }
            if (tangents) { tl.push_back(pw); tl.push_back(pw + glm::normalize(glm::vec3(M * glm::vec4(t, 0.0f))) * 0.45f); }
        };
        if (e->cubeMesh)
            for (const auto& v : CubeMesh::getUniqueVertices()) add(v, glm::normalize(v), glm::vec3(1, 0, 0));
        else if (e->model)
            for (const auto& mesh : e->model->meshes)
            {
                const size_t step = std::max<size_t>(1, mesh.vertices.size() / 40);
                for (size_t i = 0; i < mesh.vertices.size(); i += step) add(mesh.vertices[i].Position, mesh.vertices[i].Normal, mesh.vertices[i].Tangent);
            }
        drawLines(nl, glm::vec3(0.1f, 0.95f, 0.95f), view, proj, s);
        drawLines(tl, glm::vec3(1.0f, 0.55f, 0.1f), view, proj, s);
    }

    // ------------------------------------------------------------------------------- selección por rayo
    void performRaycastSelection(int windowWidth, int windowHeight, const glm::mat4& view, const glm::mat4& projection)
    {
        if (g_Entities.empty() || windowWidth <= 0 || windowHeight <= 0) return;
        lastRay = Ray::fromScreen(currentMouseX, currentMouseY, windowWidth, windowHeight, view, projection);
        float closest = 1e9f;
        int hitIndex = -1;
        glm::vec3 best(0.0f);
        for (size_t i = 0; i < g_Entities.size(); ++i)
        {
            float t = 0.0f;
            glm::vec3 p(0.0f);
            if (g_Entities[i]->intersectRay(lastRay, t, p, true) && t > 0.0f && t < closest)
            {
                closest = t;
                best = p;
                hitIndex = static_cast<int>(i);
            }
        }
        for (auto* e : g_Entities) if (e) e->isSelected = false;
        lastRayHit = hitIndex >= 0;
        selectedEntityIndex = -1;
        if (!lastRayHit) return;
        lastHitDistance = closest;
        lastHitPoint = best;
        const Entity* e = g_Entities[hitIndex];
        g_pickHit = e->lastHit;
        if (e != g_pBuildingEntity)
        {
            selectedEntityIndex = hitIndex;
            g_Entities[hitIndex]->isSelected = true;
        }
        std::cout << "[Rayo] " << e->name << " t=" << closest << " m";
        if (e->lastHit.valid)
            std::cout << " | malla " << e->lastHit.mesh << ", triangulo " << e->lastHit.triangle << ", baricentricas ("
                      << e->lastHit.barycentric.x << ", " << e->lastHit.barycentric.y << ", " << e->lastHit.barycentric.z << ")";
        if (g_pNav) std::cout << " | " << g_pNav->describeLocation(best);
        std::cout << "\n";
    }

    glm::vec3 currentPivot()
    {
        if (selectedEntityIndex >= 0 && selectedEntityIndex < static_cast<int>(g_Entities.size()))
        {
            const AABB b = g_Entities[selectedEntityIndex]->getWorldAABB();
            return (b.min + b.max) * 0.5f;
        }
        return lastRayHit ? lastHitPoint : glm::vec3(43.0f, 4.0f, -5.0f);
    }

    void setNavMode(GLFWwindow* w, NavMode m)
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

    void doSelection(GLFWwindow* w, double cx, double cy)
    {
        int winW, winH, fbW, fbH;
        glfwGetWindowSize(w, &winW, &winH);
        glfwGetFramebufferSize(w, &fbW, &fbH);
        const float aspect = fbH > 0 ? static_cast<float>(fbW) / static_cast<float>(fbH) : 1.0f;
        currentMouseX = cx;
        currentMouseY = cy;
        if (g_placeMode != PlaceMode::None)
        {
            placeAtCursor(Ray::fromScreen(cx, cy, winW, winH, camera.getViewMatrix(), camera.getProjectionMatrix(aspect)));
            return;
        }
        performRaycastSelection(winW, winH, camera.getViewMatrix(), camera.getProjectionMatrix(aspect));
    }

    Ray cursorRay(GLFWwindow* w, double x, double y)
    {
        int winW, winH, fbW, fbH;
        glfwGetWindowSize(w, &winW, &winH);
        glfwGetFramebufferSize(w, &fbW, &fbH);
        const float aspect = fbH > 0 ? static_cast<float>(fbW) / static_cast<float>(fbH) : 1.0f;
        return Ray::fromScreen(x, y, winW, winH, camera.getViewMatrix(), camera.getProjectionMatrix(aspect));
    }

    // ------------------------------------------------------------------------------------- callbacks
    void glfw_error_callback(int error, const char* description) { std::cerr << "[GLFW " << error << "] " << description << "\n"; }

    void framebuffer_size_callback(GLFWwindow*, int width, int height) { glViewport(0, 0, width, height); }

    void window_focus_callback(GLFWwindow* w, int focused)
    {
        if (!focused)
        {
            setNavMode(w, NavMode::Idle);
            lmbDown = lmbDragging = false;
            gizmo.resetInteraction();
            if (g_pVoice) g_pVoice->pushToTalk(false);
        }
    }

    void mouse_button_callback(GLFWwindow* w, int button, int action, int)
    {
        ImGuiIO& io = ImGui::GetIO();
        if (action == GLFW_PRESS)
        {
            if (navMode == NavMode::FPS || io.WantCaptureMouse) return;
            if (button == GLFW_MOUSE_BUTTON_LEFT && camera.mode == CameraMode::SEGUIMIENTO && !cursorCaptured)
            {
                cursorCaptured = true;
                setCursorMode(w, true);
                firstMouse = true;
                return;
            }
            if (button == GLFW_MOUSE_BUTTON_LEFT)
            {
                if (gizmo.type != GizmoType::None && selectedEntityIndex >= 0 &&
                    gizmo.updateInteraction(cursorRay(w, currentMouseX, currentMouseY), g_Entities[selectedEntityIndex], true))
                {
                    lmbDown = true;
                    lmbDragging = false;
                    setNavMode(w, NavMode::DraggingGizmo);
                    return;
                }
                lmbDown = true;
                lmbDragging = false;
                glfwGetCursorPos(w, &lmbPressX, &lmbPressY);
            }
            else if (button == GLFW_MOUSE_BUTTON_RIGHT)
            {
                lmbDown = false;
                if (gizmo.isDragging) gizmo.resetInteraction();
                if (camera.mode != CameraMode::SEGUIMIENTO) setNavMode(w, NavMode::Look);
            }
            else if (button == GLFW_MOUSE_BUTTON_MIDDLE)
            {
                lmbDown = false;
                if (gizmo.isDragging) gizmo.resetInteraction();
                setNavMode(w, NavMode::Pan);
            }
            return;
        }
        if (button == GLFW_MOUSE_BUTTON_LEFT)
        {
            if (gizmo.isDragging) { gizmo.resetInteraction(); setNavMode(w, NavMode::Idle); }
            else if (lmbDown)
            {
                if (navMode == NavMode::Orbit) setNavMode(w, NavMode::Idle);
                else if (navMode == NavMode::Idle && !lmbDragging && camera.mode != CameraMode::SEGUIMIENTO)
                {
                    double x, y;
                    glfwGetCursorPos(w, &x, &y);
                    doSelection(w, x, y);
                }
            }
            lmbDown = lmbDragging = false;
        }
        else if (button == GLFW_MOUSE_BUTTON_RIGHT && navMode == NavMode::Look) setNavMode(w, NavMode::Idle);
        else if (button == GLFW_MOUSE_BUTTON_MIDDLE && navMode == NavMode::Pan) setNavMode(w, NavMode::Idle);
    }

    void mouse_callback(GLFWwindow* w, double x, double y)
    {
        currentMouseX = x;
        currentMouseY = y;
        if (gizmo.isDragging && selectedEntityIndex >= 0)
        {
            gizmo.updateInteraction(cursorRay(w, x, y), g_Entities[selectedEntityIndex], true);
            return;
        }
        if (firstMouse)
        {
            lastX = static_cast<float>(x);
            lastY = static_cast<float>(y);
            firstMouse = false;
            return;
        }
        const float dx = static_cast<float>(x) - lastX;
        const float dy = lastY - static_cast<float>(y);
        lastX = static_cast<float>(x);
        lastY = static_cast<float>(y);

        if (cursorCaptured) { camera.processMouseMovement(dx, dy); return; }
        if (navMode == NavMode::Idle)
        {
            if (!ImGui::GetIO().WantCaptureMouse && gizmo.type != GizmoType::None && selectedEntityIndex >= 0)
            {
                float p = 0.0f;
                gizmo.hoveredAxis = gizmo.intersectRay(cursorRay(w, x, y), g_Entities[selectedEntityIndex]->transform.Position, p);
            }
            if (lmbDown && !lmbDragging && std::hypot(x - lmbPressX, y - lmbPressY) > DRAG_THRESHOLD_PX)
            {
                lmbDragging = true;
                setNavMode(w, NavMode::Orbit);
            }
            return;
        }
        switch (navMode)
        {
        case NavMode::Look:
        case NavMode::FPS: camera.processMouseMovement(dx, dy); break;
        case NavMode::Orbit:
            camera.processMouseMovement(dx, dy);
            camera.Position = orbitPivot - camera.Front * orbitDistance;
            break;
        case NavMode::Pan: camera.Position += (-camera.Right * dx + camera.Up * dy) * (0.0015f * orbitDistance); break;
        default: break;
        }
    }

    void scroll_callback(GLFWwindow*, double, double yoffset)
    {
        if (ImGui::GetIO().WantCaptureMouse) return;
        const float y = static_cast<float>(yoffset);
        if (camera.mode == CameraMode::SEGUIMIENTO)
            camera.desiredFollowDistance = std::clamp(camera.desiredFollowDistance - y * 0.4f, 1.5f, 12.0f);
        else if (navMode == NavMode::Look || navMode == NavMode::FPS)
            flySpeedScale = glm::clamp(flySpeedScale * (1.0f + 0.15f * y), 0.1f, 20.0f);
        else if (camera.IsOrthographic)
            camera.OrthoSize = std::clamp(camera.OrthoSize * (1.0f - 0.1f * y), 2.0f, 80.0f);
        else
            camera.Position += camera.Front * (y * std::max(glm::length(camera.Position - currentPivot()), 0.5f) * 0.1f);
    }

    void key_callback(GLFWwindow* window, int key, int, int action, int mods)
    {
        ImGuiIO& io = ImGui::GetIO();
        // Pulsar para hablar: se procesa también al soltar
        if (key == GLFW_KEY_Z && !io.WantTextInput && g_pVoice)
        {
            if (action == GLFW_PRESS && !g_pVoice->settings.consent)
            {
                showVoice = true;
                notify("Autorice el microfono en Consola de voz > Privacidad", 4.0f);
            }
            else if (action == GLFW_PRESS) g_pVoice->pushToTalk(true);
            else if (action == GLFW_RELEASE) g_pVoice->pushToTalk(false);
            return;
        }
        if (action != GLFW_PRESS || io.WantTextInput) return;

        switch (key)
        {
        case GLFW_KEY_ESCAPE:
            // Esc va de lo más urgente a lo menos: cortar la voz, cancelar la colocación, cerrar la ayuda, soltar el ratón
            if (g_pVoice && g_pVoice->stage() != VoicePipeline::Stage::Idle)
            {
                g_pVoice->cancel();
                notify("Voz cancelada");
                break;
            }
            if (g_placeMode != PlaceMode::None) { g_placeMode = PlaceMode::None; break; }
            if (showHelp) { showHelp = false; break; }
            selectedEntityIndex = -1;
            for (auto* e : g_Entities) if (e) e->isSelected = false;
            if (gizmo.isDragging) gizmo.resetInteraction();
            cursorCaptured = false;
            setCursorMode(window, false);
            setNavMode(window, NavMode::Idle);
            break;
        case GLFW_KEY_TAB:
            cursorCaptured = !cursorCaptured;
            setCursorMode(window, cursorCaptured);
            firstMouse = true;
            break;
        case GLFW_KEY_Q:
            if (camera.mode == CameraMode::SEGUIMIENTO && g_manualControl && activeAvatar() >= 0) trySit((*g_pAvatars)[activeAvatar()]);
            break;
        case GLFW_KEY_R:
            if (mods & GLFW_MOD_SHIFT)
            {
                for (auto* e : g_Entities) if (e) e->resetTransform();
                autoRotate = false;
                camera.reset();
                gizmo.resetInteraction();
                notify("Camara y transformaciones restablecidas");
            }
            else if (g_pVoice)
            {
                g_pVoice->repeat();   // requisito 9: repetir la última respuesta
            }
            break;
        case GLFW_KEY_1: case GLFW_KEY_2: case GLFW_KEY_3: case GLFW_KEY_4: enterFloor(window, key - GLFW_KEY_0); break;
        case GLFW_KEY_5: case GLFW_KEY_6: case GLFW_KEY_7: case GLFW_KEY_8: case GLFW_KEY_9: switchActiveAvatar(key - GLFW_KEY_5); break;
        case GLFW_KEY_X:
            if (g_pAvatars && !g_pAvatars->empty()) switchActiveAvatar((activeAvatar() + 1) % static_cast<int>(g_pAvatars->size()));
            break;
        case GLFW_KEY_C:
            if (camera.mode != CameraMode::SEGUIMIENTO) switchActiveAvatar(std::max(0, activeAvatar()));
            else setManualControl(!g_manualControl);
            break;
        case GLFW_KEY_F1: showHelp = !showHelp; break;
        case GLFW_KEY_F2: showInspector = !showInspector; if (showInspector) showTeacher = false; break;
        case GLFW_KEY_F4: showTeacher = !showTeacher; if (showTeacher) showInspector = false; break;
        case GLFW_KEY_F3: showVoice = !showVoice; break;
        case GLFW_KEY_V: g_PlayerCollision.noclip = !g_PlayerCollision.noclip; break;
        case GLFW_KEY_T: hideRoof = !hideRoof; break;
        case GLFW_KEY_B: lights.blackout = !lights.blackout; break;
        case GLFW_KEY_G: showNav = !showNav; break;
        case GLFW_KEY_N: showCrowd = !showCrowd; break;
        case GLFW_KEY_E:
            if (g_pDoors && !g_pDoors->toggleNearestPortal()) notify("No hay una puerta interactuable delante", 2.0f);
            break;
        case GLFW_KEY_L: lights.flashlight = !lights.flashlight; break;
        case GLFW_KEY_P: autoRotate = !autoRotate; break;
        case GLFW_KEY_M: lightingModel = lightingModel == LightingModel::PHONG ? LightingModel::BLINN_PHONG : LightingModel::PHONG; break;
        case GLFW_KEY_F:
            if (g_pSim)
            {
                if (!g_pSim->alarmActive()) g_pSim->triggerAlarm();
                else notify("La alarma ya esta activa; recargue el escenario para reiniciar");
            }
            break;
        case GLFW_KEY_SPACE:
            if (g_pSim && (mods & GLFW_MOD_CONTROL)) g_pSim->setPaused(!g_pSim->paused());
            break;
        case GLFW_KEY_F12:
        {
            int fbW, fbH;
            glfwGetFramebufferSize(window, &fbW, &fbH);
            captureScreenshot("screenshot_manual.png", fbW, fbH);
            break;
        }
        default: break;
        }
    }

    void processInput(GLFWwindow* window)
    {
        ImGuiIO& io = ImGui::GetIO();
        if (io.WantTextInput) return;
        auto down = [&](int k) { return glfwGetKey(window, k) == GLFW_PRESS; };
        const bool shift = down(GLFW_KEY_LEFT_SHIFT);
        const float speedFactor = flySpeedScale * (shift ? 2.2f : 1.0f);

        glm::vec3 hFront(camera.Front.x, 0.0f, camera.Front.z);
        hFront = glm::length(hFront) > 1e-4f ? glm::normalize(hFront) : glm::vec3(0, 0, -1);
        glm::vec3 hRight(camera.Right.x, 0.0f, camera.Right.z);
        hRight = glm::length(hRight) > 1e-4f ? glm::normalize(hRight) : glm::vec3(1, 0, 0);
        glm::vec3 wish(0.0f);
        if (down(GLFW_KEY_W) || down(GLFW_KEY_UP)) wish += hFront;
        if (down(GLFW_KEY_S) || down(GLFW_KEY_DOWN)) wish -= hFront;
        if (down(GLFW_KEY_A) || down(GLFW_KEY_LEFT)) wish -= hRight;
        if (down(GLFW_KEY_D) || down(GLFW_KEY_RIGHT)) wish += hRight;
        if (glm::length(wish) > 1e-4f) wish = glm::normalize(wish);

        const bool rmb = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS;
        camera.FOV = glm::mix(camera.FOV, rmb && navMode == NavMode::FPS ? 24.0f : 45.0f, std::min(1.0f, deltaTime * 12.0f));
        const bool crouch = down(GLFW_KEY_LEFT_CONTROL) || down(GLFW_KEY_LEFT_ALT);

        if (camera.mode == CameraMode::SEGUIMIENTO && g_manualControl && activeAvatar() >= 0 && g_pSim)
        {
            // Integrante controlado: velocidad de marcha real del integrante (1.3-1.4 m/s; ×1.6 al correr)
            Avatar& av = (*g_pAvatars)[activeAvatar()];
            const int ai = activeAgentIndex();
            if (down(GLFW_KEY_SPACE)) g_PlayerCollision.jump();
            g_PlayerCollision.setCrouch(crouch);
            av.transform.Scale.y = glm::mix(av.transform.Scale.y, crouch ? 0.65f : 1.0f, std::min(1.0f, deltaTime * 14.0f));
            float v = g_pSim->agents()[ai].desiredSpeed;
            if (crouch) v *= 0.5f;
            else if (shift) v *= 2.0f;   // trote ~2.8 m/s (antes ×1.6 apenas se notaba)
            const glm::vec3 step = wish * (v * deltaTime);
            g_PlayerCollision.playerRadius = g_PlayerCollision.avatarBodyRadius;   // el cuerpo visible (manos incluidas) no cruza muros
            glm::vec3 next = av.transform.Position + step;
            if (!g_PlayerCollision.noclip)
                next = g_PlayerCollision.resolveFootMovement(av.transform.Position, step, g_pBuildingEntity, deltaTime);
            av.applyManualLocomotion(next - av.transform.Position, deltaTime, wish);
            g_pSim->setManualPosition(ai, av.transform.Position, deltaTime);
        }
        else if (navMode == NavMode::FPS && !g_PlayerCollision.noclip)
        {
            if (down(GLFW_KEY_SPACE)) g_PlayerCollision.jump();
            g_PlayerCollision.setCrouch(crouch);
            g_PlayerCollision.playerRadius = 0.22f;   // cámara en primera persona: sin cuerpo visible
            float v = 1.4f * (crouch ? 0.5f : (shift ? 1.6f : 1.0f));
            const glm::vec3 delta = wish * (v * deltaTime);
            // Balanceo de cabeza como desfase de la vista (no se acumula en la posición física)
            if (glm::length(delta) > 1e-5f && g_PlayerCollision.isGrounded) g_bobPhase += deltaTime * (shift ? 14.0f : 9.5f);
            else g_bobPhase = 0.0f;
            camera.Position = g_PlayerCollision.resolveMovement(camera.Position, delta, g_pBuildingEntity, deltaTime);
        }
        else if (camera.mode != CameraMode::SEGUIMIENTO)
        {
            if (navMode == NavMode::FPS) camera.Position += wish * (camera.MovementSpeed * speedFactor * deltaTime);
            else
            {
                if (down(GLFW_KEY_W) || down(GLFW_KEY_UP)) camera.processKeyboard(CameraMovement::FORWARD, deltaTime * speedFactor);
                if (down(GLFW_KEY_S) || down(GLFW_KEY_DOWN)) camera.processKeyboard(CameraMovement::BACKWARD, deltaTime * speedFactor);
                if (down(GLFW_KEY_A) || down(GLFW_KEY_LEFT)) camera.processKeyboard(CameraMovement::LEFT, deltaTime * speedFactor);
                if (down(GLFW_KEY_D) || down(GLFW_KEY_RIGHT)) camera.processKeyboard(CameraMovement::RIGHT, deltaTime * speedFactor);
            }
            if (down(GLFW_KEY_SPACE) && !(down(GLFW_KEY_LEFT_CONTROL))) camera.processKeyboard(CameraMovement::UP, deltaTime * speedFactor);
            if (down(GLFW_KEY_LEFT_CONTROL)) camera.processKeyboard(CameraMovement::DOWN, deltaTime * speedFactor);
        }

        // Objeto seleccionado: J/K giro (Y), U/I cabeceo (X), RePág/AvPág escala (L queda para la linterna)
        if (selectedEntityIndex >= 0 && selectedEntityIndex < static_cast<int>(g_Entities.size()))
        {
            Entity* sel = g_Entities[selectedEntityIndex];
            const float rot = 90.0f * deltaTime;
            if (down(GLFW_KEY_J)) sel->transform.Rotation.y -= rot;
            if (down(GLFW_KEY_K)) sel->transform.Rotation.y += rot;
            if (down(GLFW_KEY_U)) sel->transform.Rotation.x -= rot;
            if (down(GLFW_KEY_I)) sel->transform.Rotation.x += rot;
            sel->transform.Rotation.x = normalizeAngle(sel->transform.Rotation.x);
            sel->transform.Rotation.y = normalizeAngle(sel->transform.Rotation.y);
            if (down(GLFW_KEY_PAGE_DOWN)) sel->transform.Scale = glm::max(glm::vec3(0.1f), sel->transform.Scale - glm::vec3(deltaTime));
            if (down(GLFW_KEY_PAGE_UP)) sel->transform.Scale += glm::vec3(deltaTime);
        }
    }

    // ----------------------------------------------------------------------------------------- HUD
    double g_subtitlesUntil = 0.0;   // mientras hay subtítulos no se muestra el aviso de puerta (se encimaban)

    void renderGameHUD(int winW, int winH, CrowdSimulator& sim, InspectorSim& simUi)
    {
        const ImGuiWindowFlags fixed = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
                                       ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove;
        ImGui::SetNextWindowPos(ImVec2(16.0f, 16.0f), ImGuiCond_Always);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.06f, 0.08f, 0.12f, 0.80f));
        if (ImGui::Begin("HUD_Top", nullptr, fixed))
        {
            // Una sola línea de estado; las acciones están en la ayuda (F1) y el panel del docente (F4)
            ImGui::TextColored(ImVec4(0.2f, 0.85f, 1.0f, 1.0f), "%s", scenarioLabel(sim.params().type));
            if (sim.paused()) { ImGui::SameLine(); ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.2f, 1.0f), "| PAUSA"); }
            ImGui::SameLine();
            if (sim.alarmActive())
            {
                const auto st = sim.stats();
                ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.3f, 1.0f), "| %.0f s | evacuados %d/%d | sin ruta %d | incapacitados %d%s",
                                   sim.simTime() - sim.alarmTime(), st.evacuated, st.total, st.waiting, st.incapacitated,
                                   sim.finished() ? " | FINALIZADA" : "");
                ImGui::SameLine();
            }
            ImGui::TextDisabled("| %.0f FPS | F1 Ayuda", g_fpsAvg);
        }
        const float hudBottom = ImGui::GetWindowPos().y + ImGui::GetWindowSize().y;
        ImGui::End();

        if (showTeacher)
        {
        ImGui::SetNextWindowPos(ImVec2(16.0f, hudBottom + 8.0f), ImGuiCond_Always);
        if (ImGui::Begin("Panel del docente  [F4]", &showTeacher, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove |
                         ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings))
        {
            ImGui::Text("Ir a:");
            for (int f = 1; f <= 4; ++f)
            {
                ImGui::SameLine();
                char lbl[32];
                std::snprintf(lbl, sizeof(lbl), f < 4 ? "[%d] Piso %d" : "[%d] Exterior", f, f);
                if (ImGui::Button(lbl)) enterFloor(g_Window, f);
            }
            if (ImGui::Button(hideRoof ? "[T] Techo" : "[T] Corte")) hideRoof = !hideRoof;
            ImGui::SameLine();
            ImGui::BeginDisabled(sim.alarmActive());
            if (ImGui::Button("[F] Alarma")) sim.triggerAlarm();
            ImGui::EndDisabled();
            ImGui::SameLine();
            if (ImGui::Button(lights.blackout ? "[B] Restablecer luz" : "[B] Apagon")) lights.blackout = !lights.blackout;
            ImGui::SameLine();
            if (ImGui::Button(lights.emergencyLights ? "Luces emergencia: ON" : "Luces emergencia: OFF")) lights.emergencyLights = !lights.emergencyLights;
            ImGui::SameLine();
            if (ImGui::Button(showNav ? "[G] Ocultar rutas" : "[G] Rutas")) showNav = !showNav;
            ImGui::Checkbox("[N] Multitud", &showCrowd);
            ImGui::SameLine();
            ImGui::Checkbox("Vista cenital", &showSecondaryViewport);
            ImGui::SameLine();
            ImGui::Checkbox("Cajas AABB", &showAABB);

            // Escenarios rápidos (mismos parámetros por defecto que la sección 8 del Inspector)
            ImGui::Text("Escenario:");
            const ScenarioType types[] = { ScenarioType::Normal, ScenarioType::Fire, ScenarioType::Earthquake, ScenarioType::Congestion };
            const char* names[] = { "Normal", "Incendio", "Sismo", "Congestion" };
            for (int i = 0; i < 4; ++i)
            {
                ImGui::SameLine();
                const bool cur = sim.params().type == types[i];
                if (cur) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.12f, 0.6f, 0.85f, 1.0f));
                if (ImGui::Button(names[i]))
                {
                    simUi.edit = ScenarioParams::defaults(types[i]);
                    simUi.requestLoad = true;
                }
                if (cur) ImGui::PopStyleColor();
            }
            // Prueba final integradora: emergencia en una ubicación no anunciada y obstáculos modificables
            ImGui::Text("Prueba final:");
            auto modeButton = [&](const char* label, PlaceMode m) {
                ImGui::SameLine();
                const bool on = g_placeMode == m;
                if (on) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.85f, 0.35f, 0.1f, 1.0f));
                if (ImGui::Button(label)) g_placeMode = on ? PlaceMode::None : m;
                if (on) ImGui::PopStyleColor();
            };
            modeButton("Incendio aqui", PlaceMode::Fire);
            modeButton("Sismo aqui", PlaceMode::Earthquake);
            modeButton("Obstaculo", PlaceMode::Obstacle);
            ImGui::BeginDisabled(sim.placedObstacles().empty());
            modeButton("Mover obstaculo", PlaceMode::MoveObstacle);
            ImGui::SameLine();
            if (ImGui::Button("Quitar obstaculos"))
            {
                sim.clearPlacedObstacles();
                if (g_onObstaclesChanged) g_onObstaclesChanged();
                g_placeMsg = "Obstaculos retirados.";
            }
            ImGui::EndDisabled();
            if (g_placeMode != PlaceMode::None)
                ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.2f, 1.0f), "Haga clic sobre el piso del edificio (clic de nuevo en el boton para cancelar)");
            else if (!g_placeMsg.empty())
                ImGui::TextDisabled("%s", g_placeMsg.c_str());
        }
        ImGui::End();
        }
        ImGui::PopStyleColor();

        // Panel del integrante seguido
        if (g_pAvatars && camera.mode == CameraMode::SEGUIMIENTO && activeAvatar() >= 0)
        {
            ImGui::SetNextWindowPos(ImVec2(16.0f, static_cast<float>(winH) - 16.0f), ImGuiCond_Always, ImVec2(0.0f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.04f, 0.05f, 0.08f, 0.75f));
            if (ImGui::Begin("HUD_Team", nullptr, fixed))
            {
                const int av = activeAvatar();
                const CrowdAgent& a = sim.agents()[g_teamAgent[av]];
                ImGui::TextColored(ImVec4(a.color.r, a.color.g, a.color.b, 1.0f), "%s", a.name.c_str());
                ImGui::SameLine();
                ImGui::Text("| %s | %s", agentStateName(a.state), g_pNav ? g_pNav->describeLocation(a.position).c_str() : "");
                ImGui::TextDisabled("%s", !g_manualControl ? "C: tomar control" : (*g_pAvatars)[av].isSitting ? "Q: levantarse   C: automatico"
                                                                                                         : "WASD: mover   Q: sentarse   C: automatico");
            }
            ImGui::End();
            ImGui::PopStyleColor();
        }

        // La instrucción de colocación se ve aunque el panel del docente esté cerrado
        if (g_placeMode != PlaceMode::None)
        {
            ImGui::SetNextWindowPos(ImVec2(winW * 0.5f, winH * 0.18f), ImGuiCond_Always, ImVec2(0.5f, 0.0f));
            if (ImGui::Begin("HUD_Place", nullptr, fixed | ImGuiWindowFlags_NoInputs))
                ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.2f, 1.0f), "Haga clic sobre el piso del edificio (Esc cancela)");
            ImGui::End();
        }

        // Puerta delante
        if (g_pDoors && g_pDoors->hasHoveredPortal() && !showHelp && (showVoice || glfwGetTime() > g_subtitlesUntil))
        {
            const std::string prompt = g_pDoors->getHoveredPortalPrompt();
            const ImVec2 sz = ImGui::CalcTextSize(prompt.c_str());
            ImGui::SetNextWindowPos(ImVec2((static_cast<float>(winW) - sz.x - 70.0f) * 0.5f, static_cast<float>(winH) * 0.72f), ImGuiCond_Always);
            if (ImGui::Begin("HUD_Door", nullptr, fixed))
            {
                ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.2f, 1.0f), "[ E ]");
                ImGui::SameLine();
                ImGui::TextUnformatted(prompt.c_str());
            }
            ImGui::End();
        }

        if (g_noticeTimer > 0.0f)
        {
            g_noticeTimer -= deltaTime;
            const ImVec2 sz = ImGui::CalcTextSize(g_notice.c_str());
            ImGui::SetNextWindowPos(ImVec2((static_cast<float>(winW) - sz.x) * 0.5f - 12.0f, static_cast<float>(winH) * 0.12f), ImGuiCond_Always);
            if (ImGui::Begin("HUD_Notice", nullptr, fixed)) ImGui::TextUnformatted(g_notice.c_str());
            ImGui::End();
        }

        if (navMode == NavMode::FPS)
        {
            const bool door = g_pDoors && g_pDoors->hasHoveredPortal();
            const ImVec2 c(static_cast<float>(winW) * 0.5f, static_cast<float>(winH) * 0.5f);
            ImGui::GetForegroundDrawList()->AddCircleFilled(c, door ? 5.0f : 2.5f, door ? IM_COL32(50, 255, 200, 230) : IM_COL32(255, 255, 255, 175));
        }
    }

    // Con la consola de voz cerrada: lo que se reconoció y la respuesta (9.2), solo mientras hay actividad
    void renderSubtitles(int winW, int winH)
    {
        if (!g_pVoice) return;
        const auto stage = g_pVoice->stage();
        const double now = glfwGetTime();
        if (stage != VoicePipeline::Stage::Idle) g_subtitlesUntil = now + std::max(4.0, g_pVoice->lastResponse().size() / 15.0);   // legible aunque no haya TTS
        if (now > g_subtitlesUntil) return;
        const float w = std::min(760.0f, winW * 0.6f);
        ImGui::SetNextWindowPos(ImVec2(winW * 0.5f, winH - 76.0f), ImGuiCond_Always, ImVec2(0.5f, 1.0f));
        ImGui::SetNextWindowSize(ImVec2(w, 0.0f));
        ImGui::SetNextWindowBgAlpha(0.78f);
        if (ImGui::Begin("HUD_Subtitles", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoSavedSettings |
                         ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav))
        {
            if (stage == VoicePipeline::Stage::Listening) ImGui::TextColored(ImVec4(0.35f, 0.85f, 0.45f, 1), "Escuchando...");
            else if (stage == VoicePipeline::Stage::Transcribing) ImGui::TextColored(ImVec4(1, 0.7f, 0.3f, 1), "Transcribiendo...");
            else
            {
                if (!g_pVoice->lastTranscript().empty())
                {
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.62f, 0.66f, 0.72f, 1.0f));
                    ImGui::TextWrapped("\"%s\"", g_pVoice->lastTranscript().c_str());
                    ImGui::PopStyleColor();
                }
                if (stage == VoicePipeline::Stage::Interpreting) ImGui::TextColored(ImVec4(1, 0.7f, 0.3f, 1), "Interpretando...");
                else if (!g_pVoice->lastResponse().empty()) ImGui::TextWrapped("%s", g_pVoice->lastResponse().c_str());
            }
            ImGui::TextDisabled("Esc cancela   R repite   F3 consola completa");
        }
        ImGui::End();
    }

    void renderHelp(int winW, int winH)
    {
        static const char* rows[][2] = {
            { "", "Paneles" }, { "F1", "Esta ayuda" }, { "F2", "Inspector grafico (matrices, vertices, luces, shaders, gizmos)" },
            { "F3", "Consola de voz" }, { "F4", "Panel del docente: escenarios, incendio u obstaculo con un clic" },
            { "", "Moverse" }, { "1 2 3 / 4", "Pisos / vista exterior" }, { "5-9 / X", "Seguir a un integrante / siguiente" },
            { "C", "Control manual o automatico" }, { "W A S D", "Mover (Shift corre, Ctrl agacha, Espacio salta)" },
            { "Q / E", "Sentarse / abrir o cerrar puerta" }, { "TAB / Esc", "Capturar / soltar el raton" }, { "V", "Colisiones si/no" },
            { "", "Voz" }, { "Z (mantener)", "Hablar" }, { "R", "Repetir la respuesta" }, { "Esc", "Cancelar la orden o la respuesta" },
            { "", "Emergencia y vista" }, { "F", "Activar la alarma" }, { "Ctrl+Espacio", "Pausar la simulacion" },
            { "B / L", "Apagon / linterna" }, { "T / G / N", "Techo / rutas / multitud" }, { "M", "Phong o Blinn-Phong" },
            { "Clic izq.", "Seleccionar triangulo (picking)" }, { "Arrastre, clic der., rueda", "Orbitar, mirar, acercar" },
            { "Shift+R", "Restablecer camara y objetos" }, { "F12", "Captura de pantalla" },
        };
        ImGui::SetNextWindowPos(ImVec2(winW * 0.5f, winH * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowSizeConstraints(ImVec2(0, 0), ImVec2(winW * 0.95f, winH * 0.95f));
        ImGui::SetNextWindowBgAlpha(0.95f);
        if (ImGui::Begin("Ayuda  [F1]", &showHelp, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse |
                         ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings))
            for (const auto& r : rows)
            {
                if (!r[0][0]) { ImGui::SeparatorText(r[1]); continue; }
                ImGui::TextColored(ImVec4(0.55f, 0.88f, 1.0f, 1.0f), "%s", r[0]);
                ImGui::SameLine(215.0f);
                ImGui::TextUnformatted(r[1]);
            }
        ImGui::End();
    }

    // Etiqueta 3D sobre la cabeza (coordenadas de ventana: ImGui trabaja en puntos de ventana, no en píxeles del framebuffer)
    void drawLabel(const glm::vec3& world, const std::string& text, const glm::vec3& color, const glm::mat4& vp, int winW, int winH)
    {
        const glm::vec4 clip = vp * glm::vec4(world, 1.0f);
        if (clip.w < 0.1f) return;
        const glm::vec3 ndc = glm::vec3(clip) / clip.w;
        if (std::abs(ndc.x) > 1.0f || std::abs(ndc.y) > 1.0f || ndc.z > 1.0f) return;
        const float sx = (ndc.x * 0.5f + 0.5f) * static_cast<float>(winW);
        const float sy = (1.0f - (ndc.y * 0.5f + 0.5f)) * static_cast<float>(winH);
        // no escribir encima de la vista cenital (tercio superior derecho)
        if (sx > static_cast<float>(winW) * (2.0f / 3.0f) - 30.0f && sy < static_cast<float>(winH) / 3.0f + 30.0f) return;
        ImDrawList* dl = ImGui::GetBackgroundDrawList();
        const ImVec2 ts = ImGui::CalcTextSize(text.c_str());
        const ImVec2 p(sx - ts.x * 0.5f, sy - ts.y * 0.5f);
        dl->AddRectFilled(ImVec2(p.x - 4, p.y - 2), ImVec2(p.x + ts.x + 4, p.y + ts.y + 2), IM_COL32(20, 25, 35, 200), 4.0f);
        dl->AddRect(ImVec2(p.x - 4, p.y - 2), ImVec2(p.x + ts.x + 4, p.y + ts.y + 2),
                    IM_COL32(int(color.r * 255), int(color.g * 255), int(color.b * 255), 255), 4.0f, 0, 1.5f);
        dl->AddText(p, IM_COL32(255, 255, 255, 255), text.c_str());
    }

    void setLightingUniforms(const Shader& s, const ShadowMap& shadowMap, const glm::mat4& lightSpace, bool blackout, bool emergencyOn,
                             const std::vector<glm::vec3>& emergencyPos, const HazardState& hz, float time, int fbW, int fbH)
    {
        s.setMat4("lightSpaceMatrix", lightSpace);
        s.setBool("u_HideRoof", hideRoof);
        s.setInt("u_LightingModel", lightingModel == LightingModel::PHONG ? 0 : 1);
        s.setBool("u_ShadowsEnabled", shadowMap.enabled);
        s.setFloat("u_ShadowBias", shadowMap.bias);
        s.setBool("u_Blackout", blackout);
        s.setBool("u_GammaCorrection", true);
        s.setInt("u_ToneMap", g_pDisplay ? g_pDisplay->toneMap : 1);
        s.setFloat("u_Exposure", g_pDisplay ? g_pDisplay->exposureEV : 1.3f);
        s.setBool("u_EmergencyActive", emergency.active);
        s.setVec3("u_EmergencyColor", emergency.color);
        s.setFloat("u_EmergencyStrobeFreq", emergency.strobeFrequency);
        s.setFloat("u_EmergencyIntensity", emergency.intensity * 0.12f);   // destello de la sirena, sin teñir todo el edificio
        s.setFloat("u_Time", time);
        s.setVec3("dirLight.direction", dirLight.direction);
        s.setVec3("dirLight.color", dirLight.color);
        s.setFloat("dirLight.ambientIntensity", dirLight.ambientIntensity);
        s.setFloat("dirLight.diffuseIntensity", dirLight.diffuseIntensity);
        s.setFloat("dirLight.specularIntensity", dirLight.specularIntensity);
        s.setBool("dirLight.enabled", dirLight.enabled);
        s.setInt("u_NumPointLights", static_cast<int>(std::min<size_t>(4, pointLights.size())));
        for (size_t i = 0; i < pointLights.size() && i < 4; ++i)
        {
            const std::string b = "pointLights[" + std::to_string(i) + "].";
            const auto& L = pointLights[i];
            s.setVec3(b + "position", L.position);
            s.setVec3(b + "color", L.color);
            s.setFloat(b + "constant", L.constant);
            s.setFloat(b + "linear", L.linear);
            s.setFloat(b + "quadratic", L.quadratic);
            s.setFloat(b + "radius", L.radius);
            s.setFloat(b + "ambientIntensity", L.ambientIntensity);
            s.setFloat(b + "diffuseIntensity", L.diffuseIntensity);
            s.setFloat(b + "specularIntensity", L.specularIntensity);
            s.setBool(b + "enabled", L.enabled);
        }
        s.setVec2("u_Resolution", glm::vec2(static_cast<float>(fbW), static_cast<float>(fbH)));
        s.setBool("u_VignetteEnabled", enableVignette);
        // Linterna: el shader convierte grados con cos(radians()); aquí se pasan grados
        s.setVec3("spotLight.position", spotLight.position);
        s.setVec3("spotLight.direction", spotLight.direction);
        s.setVec3("spotLight.color", spotLight.color);
        s.setFloat("spotLight.cutOff", spotLight.cutOff);
        s.setFloat("spotLight.outerCutOff", spotLight.outerCutOff);
        s.setFloat("spotLight.constant", spotLight.constant);
        s.setFloat("spotLight.linear", spotLight.linear);
        s.setFloat("spotLight.quadratic", spotLight.quadratic);
        s.setFloat("spotLight.ambientIntensity", spotLight.ambientIntensity);
        s.setFloat("spotLight.diffuseIntensity", spotLight.diffuseIntensity);
        s.setFloat("spotLight.specularIntensity", spotLight.specularIntensity);
        s.setBool("spotLight.enabled", spotLight.enabled);
        s.setBool("u_EmergencyLightsOn", emergencyOn);
        s.setInt("u_NumEmergencyLights", static_cast<int>(std::min<size_t>(12, emergencyPos.size())));
        for (size_t i = 0; i < emergencyPos.size() && i < 12; ++i) s.setVec3("u_EmergencyLightPos[" + std::to_string(i) + "]", emergencyPos[i]);
        s.setVec3("u_EmergencyLightColor", glm::vec3(0.95f, 1.0f, 0.92f));
        s.setBool("u_SmokeActive", hz.fireActive);
        s.setVec3("u_SmokeOrigin", hz.fireOrigin);
        s.setFloat("u_SmokeRadius", hz.smokeRadius);
        s.setFloat("u_SmokeOtherFloors", hz.smokeOtherFloors);
        s.setFloat("u_SmokeExtinction", 0.35f);   // visibilidad ≈ 3/σ ≈ 8 m en humo denso (Jin 1978, señal reflectante)
    }
}

// Recorrido automático (--capture <dir>): fija escenarios y cámaras y guarda capturas reproducibles
struct CaptureTour
{
    bool active{false};
    std::string dir;
    int step{0};
    float timer{0.0f};
};

int main(int argc, char** argv)
{
    std::cout.setf(std::ios::unitbuf);   // registro inmediato aunque stdout se redirija a archivo
    CaptureTour tour;
    VoiceBench bench;
    for (int i = 1; i + 1 < argc; ++i)
        if (std::string(argv[i]) == "--capture") { tour.active = true; tour.dir = argv[i + 1]; }
        else if (std::string(argv[i]) == "--bench-voz") { bench.active = true; bench.path = argv[i + 1]; }
    glfwSetErrorCallback(glfw_error_callback);
    grafik::enterProjectRoot();
    if (!grafik::initGlfw())
    {
        std::cerr << "Error critico: no se pudo inicializar GLFW.\n";
        return -1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES, 4);
    GLFWwindow* window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "Gemelo Digital UNT - Pabellon de Informatica", nullptr, nullptr);
    if (!window)
    {
        std::cerr << "Error critico: no se pudo crear la ventana.\n";
        glfwTerminate();
        return -1;
    }
    g_Window = window;
    glfwMakeContextCurrent(window);
    glfwSwapInterval(std::getenv("GRAFIK_NO_VSYNC") ? 0 : 1);   // GRAFIK_NO_VSYNC=1 para perfilar sin esperar al monitor
    const int version = gladLoadGL(reinterpret_cast<GLADloadfunc>(glfwGetProcAddress));
    if (!version)
    {
        std::cerr << "Error critico: no se pudo inicializar GLAD.\n";
        return -1;
    }
    std::cout << "[GL] " << GLAD_VERSION_MAJOR(version) << "." << GLAD_VERSION_MINOR(version) << " | " << glGetString(GL_RENDERER) << "\n";

    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetWindowFocusCallback(window, window_focus_callback);
    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetMouseButtonCallback(window, mouse_button_callback);
    glfwSetScrollCallback(window, scroll_callback);
    glfwSetKeyCallback(window, key_callback);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_MULTISAMPLE);

    {
        Inspector inspector;
        inspector.init(window);

        Shader modelShader("shaders/model.vert", "shaders/model.frag");
        Shader lineShader("shaders/line.vert", "shaders/line.frag");
        Shader shadowDepthShader("shaders/shadow_depth.vert", "shaders/shadow_depth.frag");
        ShadowMap shadowMap(2048, 2048);
        if (!shadowMap.init()) std::cerr << "[Sombras] No se pudo crear el mapa de sombras\n";

        const unsigned int floorTex = TextureGenerator::createCheckerboard(512, 512, 32, glm::vec3(0.82f, 0.83f, 0.86f), glm::vec3(0.68f, 0.69f, 0.72f));
        const unsigned int specGridTex = TextureGenerator::createSpecularGrid(512, 512, 32);
        const unsigned int tileNormalMap = TextureGenerator::createTileNormalMap(512, 512, 32);
        const unsigned int roughnessMap = TextureGenerator::createRoughnessMap(512, 512, 32);

        CubeMesh cubeMesh;
        Model buildingModel("assets/models/pabellon_informatica_p3.obj");
        AABBRenderer aabbRenderer;

        std::vector<Entity*> entities;
        Entity buildingEntity(0, "Pabellon de Informatica UNT", &buildingModel);
        buildingEntity.setInitialTransform(Transform(glm::vec3(0.0f)));
        buildingEntity.tintColor = glm::vec3(0.92f, 0.94f, 0.98f);
        buildingEntity.material.ambient = glm::vec3(0.20f);
        buildingEntity.material.diffuse = glm::vec3(0.85f);
        buildingEntity.material.specular = glm::vec3(0.35f);
        buildingEntity.material.shininess = 32.0f;
        entities.push_back(&buildingEntity);

        // Cubo de calibración (normal map + rugosidad + especular) en la explanada; hijo del edificio en el grafo de escena
        Entity calibrationCube(1, "Cubo de calibracion", &cubeMesh, AABB(glm::vec3(-0.5f), glm::vec3(0.5f)));
        calibrationCube.setInitialTransform(Transform(glm::vec3(43.0f, 0.5f, 15.0f), glm::vec3(15.0f, 25.0f, 0.0f), glm::vec3(0.8f)));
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
        buildingEntity.addChild(&calibrationCube);
        g_Entities = entities;
        g_pBuildingEntity = &buildingEntity;

        g_PlayerCollision.loadColliders("assets/data/wall_colliders.json");
        DoorSystem doorSystem;
        doorSystem.init("assets/data/doors.json", "assets/data/rooms.json");
        g_pDoors = &doorSystem;
        loadSeats("assets/data/seats_v2.json");
        ParticleSystem particleSystem;
        particleSystem.init(1500);

        dirLight.direction = glm::normalize(glm::vec3(std::cos(glm::radians(130.0f)), -1.2f, std::sin(glm::radians(130.0f))));
        auto addPoint = [](glm::vec3 pos, glm::vec3 col) { PointLight L; L.position = pos; L.color = col; L.radius = 28.0f; pointLights.push_back(L); };
        addPoint(glm::vec3(43.0f, 2.6f, -6.0f), glm::vec3(1.0f, 0.92f, 0.82f));
        addPoint(glm::vec3(43.0f, 6.6f, -6.0f), glm::vec3(0.92f, 0.96f, 1.0f));
        addPoint(glm::vec3(22.0f, 10.6f, -11.0f), glm::vec3(1.0f, 0.88f, 0.72f));
        addPoint(glm::vec3(64.0f, 10.6f, -11.0f), glm::vec3(0.88f, 0.95f, 1.0f));
        spotLight.color = glm::vec3(1.0f, 0.98f, 0.92f);
        spotLight.cutOff = 15.0f;          // grados (antes se pasaba un coseno y el cono quedaba mal)
        spotLight.outerCutOff = 22.0f;
        spotLight.linear = 0.045f;
        spotLight.quadratic = 0.0075f;
        spotLight.diffuseIntensity = 4.2f;
        spotLight.specularIntensity = 2.5f;

        // Navegación (malla de Blender), simulación y voz
        NavMesh nav;
        if (!nav.load("assets/data/navigation_graph.json", "assets/data/rooms.json"))
        {
            std::cerr << "Error critico: no se pudo cargar la malla de navegacion\n";
            return -1;
        }
        g_pNav = &nav;
        doorSystem.update(0.0f, camera.Position, camera.Front, g_PlayerCollision);

        // Luminarias de emergencia: 4 por piso sobre celdas de pasillo
        std::vector<glm::vec3> emergencyLightPos;
        for (int f = 1; f <= 3; ++f)
            for (float x : { 8.0f, 30.0f, 56.0f, 78.0f })
            {
                const int n = nav.nearestNode(glm::vec3(x, NavMesh::floorElevation(f), -6.0f), 12.0f, true);
                if (n >= 0 && !nav.roomAt(nav.nodePosition(n))) emergencyLightPos.push_back(nav.nodePosition(n) + glm::vec3(0.0f, 2.6f, 0.0f));
            }

        const auto team = defaultTeam();
        CrowdSimulator sim;
        sim.init(&nav, team);
        g_pSim = &sim;
        InspectorSim simUi;
        g_pDisplay = &simUi;
        simUi.edit = ScenarioParams::defaults(ScenarioType::Normal);
        simUi.edit.agentCount = 40;
        sim.loadScenario(simUi.edit);

        std::vector<Avatar> avatars;
        for (const auto& t : team)
        {
            avatars.emplace_back(t.name, t.color, t.speed, 0.0f);
            avatars.back().isPlaceholder = false;
        }
        g_pAvatars = &avatars;
        auto mapTeam = [&]() {
            g_teamAgent.clear();
            for (const auto& t : team) g_teamAgent.push_back(sim.findAgentByKey(t.key));
            for (size_t i = 0; i < avatars.size(); ++i)
            {
                avatars[i].transform.Position = sim.agents()[g_teamAgent[i]].position;
                if (avatars[i].isSitting) standUpSafely(avatars[i]);
            }
            simUi.teamAgent = g_teamAgent;
        };
        mapTeam();

        VoiceContext voiceCtx;
        voiceCtx.build(nav, teamNames(team));
        InspectRequest inspect;
        CommandExecutor executor(nav, sim, voiceCtx, lights, inspect);
        executor.onDoorLock = [&](const std::string& portal, bool locked) { doorSystem.setPortalLocked(portal, locked); };
        g_onObstaclesChanged = [&] { executor.rebuildObstacleBlocks(); };
        VoicePipeline voice(voiceCtx, executor);
        voice.init();
        g_pVoice = &voice;
        VoicePanel voicePanel;

        // Arranque: seguimiento en tercera persona del líder
        switchActiveAvatar(0);
        cursorCaptured = false;
        setCursorMode(window, false);

        CullStatistics cullStats;
        bool enableBlackoutUi = false, enableGamma = true;
        float sceneVisibility = 1.0f;
        float lastFrame = static_cast<float>(glfwGetTime());
        float inspectRadius = 0.0f;
        glm::vec3 inspectTarget(0.0f);

        // Encuadre del viewport cenital: extensión real de la malla
        glm::vec3 navMin(1e9f), navMax(-1e9f);
        for (size_t i = 0; i < nav.nodeCount(); ++i)
        {
            navMin = glm::min(navMin, nav.nodePosition(static_cast<int>(i)));
            navMax = glm::max(navMax, nav.nodePosition(static_cast<int>(i)));
        }
        const glm::vec3 navCenter = (navMin + navMax) * 0.5f;
        const glm::vec2 navHalf = glm::vec2(navMax.x - navMin.x, navMax.z - navMin.z) * 0.5f + glm::vec2(3.0f);

        const bool profile = std::getenv("GRAFIK_PROFILE") != nullptr;
        std::map<std::string, double> prof;
        int profFrames = 0;
        auto profMark = [&](const char* name, double& last) {
            if (!profile) return;
            glFinish();
            const double t = glfwGetTime() * 1000.0;
            prof[name] += t - last;
            last = t;
        };
        while (!glfwWindowShouldClose(window))
        {
            double profT = glfwGetTime() * 1000.0;
            const float now = static_cast<float>(glfwGetTime());
            const float rawDt = now - lastFrame;
            deltaTime = std::min(rawDt, 0.1f);
            lastFrame = now;
            if (rawDt > 0.004f && rawDt < 0.25f) g_fpsAvg = g_fpsAvg <= 0.0f ? 1.0f / rawDt : glm::mix(g_fpsAvg, 1.0f / rawDt, 0.05f);
            glfwPollEvents();
            processInput(window);
            profMark("a_eventos_entrada", profT);

            // --- Solicitudes de la interfaz
            if (simUi.requestLoad)
            {
                simUi.requestLoad = false;
                if (g_manualControl) setManualControl(false);
                sim.loadScenario(simUi.edit);
                executor.onScenarioReset();
                for (const auto& d : nav.doorIds()) doorSystem.setPortalLocked(d, false);
                lights.blackout = false;
                lights.emergencyLights = false;
                mapTeam();
                notify(std::string("Escenario cargado: ") + scenarioLabel(simUi.edit.type));
            }
            if (simUi.requestAlarm) { simUi.requestAlarm = false; sim.triggerAlarm(); }
            if (simUi.requestExport)
            {
                simUi.requestExport = false;
                const std::string dir = std::string("results/app_") + scenarioId(sim.params().type) + "_" + std::to_string(sim.params().seed);
                simUi.exportStatus = sim.metrics().exportTo(dir, sim.agents(), sim.simTime(), sim.alarmTime())
                                         ? "Metricas exportadas en " + dir : "No se pudo exportar en " + dir;
            }

            // --- Simulación (paso fijo independiente del render) y títeres visuales
            profMark("b_solicitudes", profT);
            sim.update(deltaTime);
            profMark("c_sim_update", profT);
            const float alpha = sim.interpolationAlpha();
            for (size_t i = 0; i < avatars.size(); ++i)
            {
                const CrowdAgent& a = sim.agents()[g_teamAgent[i]];
                const bool manual = g_manualControl && static_cast<int>(i) == activeAvatar();
                if (!manual) avatars[i].driveFromAgent(a.renderPosition(alpha), a.velocity, a.state == AgentState::Warn, deltaTime);
            }
            profMark("d_titeres", profT);
            std::vector<glm::vec3> agentPos;
            agentPos.reserve(sim.agents().size());
            for (const auto& a : sim.agents()) if (a.isActive()) agentPos.push_back(a.position);
            doorSystem.autoOpenForAgents(agentPos, deltaTime, 1.4f, sim.alarmActive());   // en emergencia no se cierran

            profMark("simulacion", profT);
            // --- Voz (hilo principal: validación y ejecución contra el motor)
            voice.update(activeAgentKey());
            if (bench.active && bench.step(rawDt * 1000.0, voice)) glfwSetWindowShouldClose(window, GLFW_TRUE);
            const std::string speaker = voice.speakingAgent();
            const MorphWeights mw = voice.visemeWeights();
            for (size_t i = 0; i < avatars.size(); ++i)
            {
                const bool talking = !speaker.empty() && team[i].key == speaker;
                for (int k = 0; k < 7; ++k) avatars[i].setViseme(kMorphNames[k], talking ? mw[k] : 0.0f);
            }
            if (inspect.pending)
            {
                inspect.pending = false;
                if (g_manualControl) setManualControl(false);
                camera.mode = CameraMode::INSPECCION;
                camera.IsOrthographic = false;
                inspectTarget = inspect.target + glm::vec3(0.0f, 1.0f, 0.0f);
                inspectRadius = inspect.radius;
                camera.setInspection(inspectTarget, inspectRadius);
                setNavMode(window, NavMode::Idle);
                hideRoof = true;   // permite ver el interior del ambiente inspeccionado
            }

            // --- Estado de emergencia e iluminación
            emergency.active = sim.alarmActive() && !sim.finished();
            emergency.state = emergency.active ? EmergencyState::EVACUACION : EmergencyState::NORMAL;
            const bool powerOut = sim.hazards().powerOut && sim.alarmActive();
            const bool blackout = lights.blackout || powerOut || enableBlackoutUi;
            // Las luminarias de emergencia se encienden solas al faltar la energía durante una alarma
            const bool emergencyOn = lights.emergencyLights || (blackout && sim.alarmActive());
            spotLight.enabled = lights.flashlight;
            sceneVisibility = blackout ? (emergencyOn ? 0.35f : 0.12f) : 1.0f;

            // --- Cámara
            if (camera.mode == CameraMode::SEGUIMIENTO && activeAvatar() >= 0)
            {
                auto obs = [&](const Ray& r, float& t, glm::vec3& p) { return buildingEntity.intersectRay(r, t, p, true); };
                camera.updateFollow(avatars[activeAvatar()].transform.Position, camera.desiredFollowDistance, 2.0f, obs, deltaTime);
            }
            else if (camera.mode == CameraMode::INSPECCION && inspectRadius > 0.0f && selectedEntityIndex < 0)
            {
                if (inspect.agentIndex >= 0) inspectTarget = sim.agents()[inspect.agentIndex].position + glm::vec3(0, 1.0f, 0);
                camera.updateOrbital(inspectTarget, inspectRadius);
            }
            else if (camera.mode == CameraMode::ORBITAL && selectedEntityIndex >= 0)
                camera.updateOrbital(entities[selectedEntityIndex]->transform.Position, camera.orbitDistance);
            else if (camera.mode == CameraMode::INSPECCION && selectedEntityIndex >= 0)
                camera.setInspection(entities[selectedEntityIndex]->transform.Position, 6.0f);
            if (lights.flashlight)
            {
                spotLight.position = camera.Position;
                spotLight.direction = camera.Front;
            }
            if (autoRotate && selectedEntityIndex >= 0)
                entities[selectedEntityIndex]->transform.Rotation.y = normalizeAngle(entities[selectedEntityIndex]->transform.Rotation.y + autoRotateSpeed * deltaTime);
            for (auto* e : entities)
            {
                e->material.hasNormalMap = enableNormalMapping && e->material.normalMap != 0;
                e->material.hasRoughnessMap = enableRoughnessMapping && e->material.roughnessMap != 0;
            }

            int winW, winH, fbW, fbH;
            glfwGetWindowSize(window, &winW, &winH);
            glfwGetFramebufferSize(window, &fbW, &fbH);
            const float aspect = fbH > 0 ? static_cast<float>(fbW) / static_cast<float>(fbH) : 1.0f;

            // Desfases de vista (no físicos): balanceo de cabeza y sacudida del sismo
            glm::vec3 viewOffset(0.0f);
            if (navMode == NavMode::FPS && g_bobPhase > 0.0f) viewOffset.y += std::sin(g_bobPhase) * 0.025f;
            if (sim.hazards().shaking)
            {
                const float A = sim.params().shakeAmplitude;
                viewOffset += A * glm::vec3(std::sin(now * 23.0f), 0.5f * std::sin(now * 31.0f + 1.3f), std::sin(now * 17.0f + 0.7f));
            }
            camera.Position += viewOffset;
            const glm::mat4 view = camera.getViewMatrix();
            camera.Position -= viewOffset;
            const glm::mat4 projection = camera.getProjectionMatrix(aspect);
            const glm::mat4 lightSpace = shadowMap.computeLightSpaceMatrixRect(dirLight.direction, glm::vec3(43.0f, 6.0f, -5.0f), -55.0f, 55.0f, -30.0f, 30.0f);

            // Puertas: el rayo de interacción sale del integrante controlado o de la cámara
            glm::vec3 eye = camera.Position, look = camera.Front;
            if (camera.mode == CameraMode::SEGUIMIENTO && activeAvatar() >= 0)
            {
                const Avatar& av = avatars[activeAvatar()];
                eye = av.transform.Position + glm::vec3(0.0f, 1.4f, 0.0f);
                const float r = glm::radians(av.transform.Rotation.y);
                look = glm::vec3(-std::sin(r), 0.0f, -std::cos(r));
            }
            doorSystem.update(deltaTime, eye, look, g_PlayerCollision);
            const auto& hz = sim.hazards();
            glm::vec3 particleOrigin = hz.fireActive ? hz.fireOrigin + glm::vec3(0, 1.0f, 0)
                                                     : (!hz.debris.empty() ? hz.debris.front().position : glm::vec3(43.0f, 8.2f, -11.0f));
            particleSystem.update(deltaTime, hz.fireActive || hz.shaking, particleOrigin);

            profMark("voz+camara+puertas", profT);
            // --- Pase 1: sombras
            if (shadowMap.enabled)
            {
                shadowDepthShader.use();
                shadowDepthShader.setMat4("lightSpaceMatrix", lightSpace);
                shadowDepthShader.setBool("u_HasAnimation", false);
                // El edificio y las entidades estáticas se rasterizan solo si cambió la luz o alguna entidad se
                // movió (gizmo / inspector); antes costaba ~14 ms por fotograma repetir siempre lo mismo
                static std::vector<float> s_shadowKey;
                std::vector<float> key(glm::value_ptr(lightSpace), glm::value_ptr(lightSpace) + 16);
                for (auto* e : entities)
                {
                    const glm::mat4 m = e->getWorldMatrix();
                    key.insert(key.end(), glm::value_ptr(m), glm::value_ptr(m) + 16);
                }
                for (const auto& l : doorSystem.leaves) key.push_back(l.currentAngle);   // puertas: solo al girar
                if (!shadowMap.staticValid || key != s_shadowKey)
                {
                    shadowMap.bindStaticForWriting();
                    for (auto* e : entities)
                    {
                        shadowDepthShader.setMat4("model", e->getWorldMatrix());
                        if (e->model) e->model->draw(shadowDepthShader);
                        else if (e->cubeMesh) e->cubeMesh->draw();
                    }
                    doorSystem.drawShadow(shadowDepthShader);
                    shadowMap.staticValid = true;
                    s_shadowKey = std::move(key);
                }
                shadowMap.bindForWritingFromStatic();
                for (const auto& av : avatars) av.drawShadow(shadowDepthShader);
                if (showCrowd) sim.draw(shadowDepthShader, false, true);
                shadowMap.unbindWriting(fbW, fbH);
            }

            profMark("pase_sombras", profT);
            // --- Pase 2: escena principal
            glViewport(0, 0, fbW, fbH);
            const glm::vec3 clear = blackout ? glm::vec3(0.02f, 0.02f, 0.03f) : glm::vec3(0.08f, 0.10f, 0.14f);
            glClearColor(clear.r, clear.g, clear.b, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            modelShader.use();
            modelShader.setMat4("view", view);
            modelShader.setMat4("projection", projection);
            modelShader.setVec3("viewPos", camera.Position + viewOffset);
            setLightingUniforms(modelShader, shadowMap, lightSpace, blackout, emergencyOn, emergencyLightPos, hz, now, fbW, fbH);
            shadowMap.bindForReading(GL_TEXTURE2);
            modelShader.setInt("shadowMap", 2);
            modelShader.setBool("u_HasAnimation", false);
            modelShader.setBool("u_NormalMapsOff", !enableNormalMapping);
            modelShader.setBool("u_RoughnessMapsOff", !enableRoughnessMapping);
            const Frustum frustum = Frustum::createFrustumFromMatrix(projection * view);
            cullStats = CullStatistics();
            for (auto* e : entities)
            {
                cullStats.processedCPU++;
                if (!enableFrustumCulling || frustum.isBoxVisible(e->getWorldAABB())) { e->draw(modelShader); cullStats.sentToGPU++; }
                else cullStats.culledEntities++;
            }
            for (size_t i = 0; i < avatars.size(); ++i)
                if (sim.agents()[g_teamAgent[i]].state != AgentState::Evacuated) avatars[i].draw(modelShader);
            if (showCrowd) { sim.animateCrowd(deltaTime); sim.draw(modelShader, false); }
            sim.drawHazards(modelShader);
            doorSystem.draw(modelShader);
            particleSystem.draw(view, projection);

            profMark("pase_principal", profT);
            if (showNav) nav.draw(view, projection, lineShader, sim.activePaths(), showNavCells);
            if (showAABB)
            {
                lineShader.use();
                lineShader.setMat4("view", view);
                lineShader.setMat4("projection", projection);
                for (size_t i = 0; i < entities.size(); ++i)
                    aabbRenderer.draw(entities[i]->getWorldAABB(), lineShader,
                                      static_cast<int>(i) == selectedEntityIndex ? glm::vec3(1.0f, 0.85f, 0.2f) : glm::vec3(0.2f, 0.7f, 0.9f));
            }
            if ((showNormals || showTangents) && selectedEntityIndex >= 0)
                drawEntityNormalsAndTangents(entities[selectedEntityIndex], view, projection, lineShader, showNormals, showTangents);
            if (lastRayHit && g_pickHit.valid)
            {
                const auto& h = g_pickHit;   // triángulo impactado resaltado
                glDisable(GL_DEPTH_TEST);
                drawLines({ h.worldVertices[0], h.worldVertices[1], h.worldVertices[1], h.worldVertices[2], h.worldVertices[2], h.worldVertices[0],
                            lastHitPoint, lastHitPoint + h.worldNormal * 0.5f }, glm::vec3(1.0f, 0.2f, 0.9f), view, projection, lineShader);
                glEnable(GL_DEPTH_TEST);
            }
            if (selectedEntityIndex >= 0 && gizmo.type != GizmoType::None)
                gizmo.draw(view, projection, entities[selectedEntityIndex]->transform.Position, lineShader);

            profMark("depuracion", profT);
            // --- Pase 3: vista cenital con el frustum de la cámara principal (encuadrada sobre el edificio real)
            if (showSecondaryViewport)
            {
                const int pipW = fbW / 3, pipH = fbH / 3, pipX = fbW - pipW - 20, pipY = fbH - pipH - 20;
                // La vista cenital se dibuja en una textura propia a 10 Hz y cada fotograma solo se copia a pantalla:
                // repintar el edificio entero aquí costaba ~12 ms por fotograma
                static GLuint pipFBO = 0, pipColor = 0, pipDepth = 0;
                static int pipFboW = 0, pipFboH = 0;
                static float pipTimer = 1e9f;
                if (pipW != pipFboW || pipH != pipFboH)
                {
                    if (!pipFBO) { glGenFramebuffers(1, &pipFBO); glGenRenderbuffers(1, &pipColor); glGenRenderbuffers(1, &pipDepth); }
                    glBindRenderbuffer(GL_RENDERBUFFER, pipColor);
                    glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, std::max(1, pipW), std::max(1, pipH));
                    glBindRenderbuffer(GL_RENDERBUFFER, pipDepth);
                    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, std::max(1, pipW), std::max(1, pipH));
                    glBindFramebuffer(GL_FRAMEBUFFER, pipFBO);
                    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, pipColor);
                    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, pipDepth);
                    glBindFramebuffer(GL_FRAMEBUFFER, 0);
                    pipFboW = pipW; pipFboH = pipH; pipTimer = 1e9f;
                }
                pipTimer += deltaTime;
                if (pipTimer >= 0.1f)
                {
                pipTimer = 0.0f;
                glBindFramebuffer(GL_FRAMEBUFFER, pipFBO);
                glViewport(0, 0, pipW, pipH);
                glClearColor(0.04f, 0.05f, 0.08f, 1.0f);
                glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
                const float pipAspect = pipH > 0 ? static_cast<float>(pipW) / static_cast<float>(pipH) : 1.0f;
                const float halfH = std::max(navHalf.y, navHalf.x / pipAspect);
                const glm::mat4 cenView = glm::lookAt(glm::vec3(navCenter.x, 45.0f, navCenter.z), glm::vec3(navCenter.x, 0.0f, navCenter.z), glm::vec3(0, 0, -1));
                const glm::mat4 cenProj = glm::ortho(-halfH * pipAspect, halfH * pipAspect, -halfH, halfH, 0.1f, 120.0f);
                modelShader.use();
                modelShader.setMat4("view", cenView);
                modelShader.setMat4("projection", cenProj);
                modelShader.setVec3("viewPos", glm::vec3(navCenter.x, 45.0f, navCenter.z));
                modelShader.setBool("u_SmokeActive", false);
                modelShader.setBool("u_HideRoof", true);
                for (auto* e : entities) e->draw(modelShader);
                for (const auto& av : avatars) av.draw(modelShader);
                if (showCrowd) sim.draw(modelShader, false);   // ya animada en el pase principal (antes iba al doble)
                sim.drawHazards(modelShader);
                glDisable(GL_DEPTH_TEST);
                drawFrustumWireframe(MathPipeline::computeFrustumCorners(view, projection), camera.Position, cenView, cenProj, lineShader);
                nav.draw(cenView, cenProj, lineShader, sim.activePaths(), false);
                glEnable(GL_DEPTH_TEST);
                }
                glBindFramebuffer(GL_READ_FRAMEBUFFER, pipFBO);
                glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
                glBlitFramebuffer(0, 0, pipW, pipH, pipX, pipY, pipX + pipW, pipY + pipH, GL_COLOR_BUFFER_BIT, GL_NEAREST);
                glBindFramebuffer(GL_FRAMEBUFFER, 0);
                glViewport(0, 0, fbW, fbH);
            }

            profMark("vista_cenital", profT);
            // --- Pase 4: interfaz
            inspector.beginFrame();
            const glm::mat4 vp = projection * view;
            for (size_t i = 0; i < avatars.size(); ++i)
            {
                const CrowdAgent& a = sim.agents()[g_teamAgent[i]];
                if (a.state == AgentState::Evacuated) continue;
                std::string label = a.name.substr(0, a.name.find(' ')) + " - " + agentStateName(a.state);
                if (team[i].key == speaker) label += "  (hablando)";
                drawLabel(avatars[i].transform.Position + glm::vec3(0, 1.95f, 0), label, a.color, vp, winW, winH);
            }
            if (showGameHUD) renderGameHUD(winW, winH, sim, simUi);
            if (showGameHUD && !showVoice) renderSubtitles(winW, winH);
            if (showHelp) renderHelp(winW, winH);
            if (showVoice)
            {
                std::vector<VoicePanel::Member> members;
                for (size_t i = 0; i < avatars.size(); ++i)
                {
                    const CrowdAgent& a = sim.agents()[g_teamAgent[i]];
                    members.push_back({ avatars[i].name, team[i].key, a.color, agentStateName(a.state), team[i].key == speaker });
                }
                const int pick = voicePanel.render(voice, members, activeAvatar(), &showVoice);
                if (pick >= 0 && pick != activeAvatar()) switchActiveAvatar(pick);
            }
            if (showInspector)
            {
                bool showNavUi = showNav;
                inspector.render(entities, selectedEntityIndex, camera, view, projection, winW, winH, currentMouseX, currentMouseY,
                                 lastRay, lastRayHit, lastHitDistance, lastHitPoint, autoRotate, autoRotateSpeed, showAABB, cursorCaptured,
                                 lightingModel, dirLight, pointLights, spotLight, shadowMap, emergency, &nav, &avatars, &simUi,
                                 &flySpeedScale, navMode == NavMode::FPS ? "Primera persona" : "Orbita / vuelo", &showNavUi, &gizmo,
                                 &showSecondaryViewport, &showNormals, &showTangents, &enableNormalMapping, &enableRoughnessMapping,
                                 &enableFrustumCulling, &cullStats, &enableBlackoutUi, &enableGamma, &sceneVisibility, &sim);
                showNav = showNavUi;
            }
            inspector.endFrame();
            profMark("interfaz", profT);
            if (profile && ++profFrames == 30)
            {
                std::cout << "[Perfil t=" << glfwGetTime() << " s, ms/frame]";
                for (auto& [k, v] : prof) { std::cout << " " << k << "=" << v / profFrames; v = 0.0; }
                std::cout << "\n";
                profFrames = 0;
            }

            if (tour.active)
            {
                tour.timer += deltaTime;
                auto shot = [&](const char* name) {
                    std::filesystem::create_directories(tour.dir);
                    captureScreenshot(tour.dir + "/" + name, fbW, fbH);
                };
                auto lookAt = [&](glm::vec3 pos, glm::vec3 target) {
                    camera.mode = CameraMode::LIBRE;
                    camera.IsOrthographic = false;
                    camera.Position = pos;
                    const glm::vec3 d = glm::normalize(target - pos);
                    camera.Yaw = glm::degrees(std::atan2(d.z, d.x));
                    camera.Pitch = glm::degrees(std::asin(d.y));
                    camera.updateCameraVectors();
                };
                // Encuadre de una persona evacuando (no integrante) en el piso pedido, vista a la altura de los ojos
                auto frameCrowd = [&](float floorY) {
                    const CrowdAgent* best = nullptr;
                    int bestN = -1;
                    for (const auto& a : sim.agents())
                    {
                        if (a.isTeamMember || a.state != AgentState::Evacuate || std::abs(a.position.y - floorY) > 1.0f) continue;
                        int n = 0;
                        for (const auto& b : sim.agents())
                            if (&b != &a && b.state == AgentState::Evacuate && glm::distance(a.position, b.position) < 4.0f) ++n;
                        if (n > bestN) { bestN = n; best = &a; }
                    }
                    if (!best) return false;
                    glm::vec3 v = best->velocity;
                    v.y = 0.0f;
                    const glm::vec3 fwd = glm::length(v) > 0.1f ? glm::normalize(v) : glm::vec3(1, 0, 0);
                    const glm::vec3 eye = best->position + glm::vec3(0.0f, 1.6f, 0.0f);
                    // probar direcciones alrededor del frente hasta encontrar 4.5 m libres (sin muros entre cámara y persona)
                    glm::vec3 camPos = eye + fwd * 1.5f;
                    float bestFree = 0.0f;
                    for (int k = 0; k < 12; ++k)
                    {
                        const float ang = (k % 2 ? 1.0f : -1.0f) * static_cast<float>((k + 1) / 2) * glm::radians(30.0f);
                        const glm::vec3 d = glm::vec3(glm::rotate(glm::mat4(1.0f), ang, glm::vec3(0, 1, 0)) * glm::vec4(fwd, 0.0f));
                        float t = 4.5f;
                        glm::vec3 hp;
                        if (g_pBuildingEntity && g_pBuildingEntity->intersectRay(Ray(eye, d), t, hp, true)) t = std::min(t, 4.5f);
                        else t = 4.5f;
                        const float free = std::min(t - 0.4f, 4.0f);
                        if (free > bestFree) { bestFree = free; camPos = eye + d * free; }
                        if (free >= 3.5f) break;
                    }
                    hideRoof = false;
                    lookAt(camPos, best->position + glm::vec3(0.0f, 1.0f, 0.0f));
                    return true;
                };
                const NavRoom* fireRoom = nav.findRoom(sim.params().fireRoom);
                const glm::vec3 fr = fireRoom ? fireRoom->position : glm::vec3(60.0f, 8.0f, -16.0f);
                switch (tour.step)
                {
                case 0: if (tour.timer > 3.0f) { shot("01_seguimiento_integrante.png"); showHelp = true; tour.step = 30; tour.timer = 0; } break;
                case 30: if (tour.timer > 0.5f) { shot("00_ayuda_f1.png"); showHelp = false; showTeacher = true; tour.step = 31; tour.timer = 0; } break;
                case 31: if (tour.timer > 0.5f) { shot("00_panel_docente_f4.png"); showTeacher = false; tour.step = 20; tour.timer = 0; } break;
                case 20:
                {
                    // Integrante sentado en una carpeta real de seats_v2 (P3_LAB_C), con iluminación normal
                    const int a = activeAvatar();
                    if (a >= 0)
                    {
                        setManualControl(true);
                        Avatar& av = (*g_pAvatars)[a];
                        av.transform.Position = glm::vec3(20.0f, 8.0f, -16.475f);
                        g_pSim->setManualPosition(g_teamAgent[a], av.transform.Position, 0.0f);
                        trySit(av);
                    }
                    tour.step = 21; tour.timer = 0;
                    break;
                }
                case 21:
                    lookAt(glm::vec3(20.3f, 9.05f, -14.6f), glm::vec3(20.45f, 8.55f, -16.475f));
                    if (tour.timer > 1.5f)
                    {
                        shot("01b_integrante_sentado_carpeta.png");
                        const int a = activeAvatar();
                        if (a >= 0)
                        {
                            Avatar& av = (*g_pAvatars)[a];
                            standUpSafely(av);
                            g_pSim->setManualPosition(g_teamAgent[a], av.transform.Position, 0.0f);
                            setManualControl(false);
                        }
                        // ejemplo literal de la prueba final integradora del enunciado
                        voice.submitText("Se ha producido un incendio en el acceso principal. Identifica a las personas en mayor riesgo, "
                                         "calcula rutas alternativas y explicame tu decision");
                        tour.step = 22; tour.timer = 0;
                    }
                    break;
                case 22:
                    switchActiveAvatar(0);
                    if (tour.timer > 5.0f && !showVoice) { shot("01d_subtitulos.png"); showVoice = true; }
                    if (tour.timer > 6.0f) { shot("01c_consola_de_voz.png"); showVoice = false; tour.step = 1; tour.timer = 0; }
                    break;
                case 1:
                    simUi.edit = ScenarioParams::defaults(ScenarioType::Fire);
                    simUi.requestLoad = true;
                    sim.timeScale = 6.0f;
                    tour.step++; tour.timer = 0;
                    break;
                case 2:
                    hideRoof = true;
                    lookAt(glm::vec3(fr.x - 4.0f, fr.y + 16.0f, fr.z + 14.0f), glm::vec3(fr.x, fr.y, fr.z));
                    if (tour.timer > 8.0f) { shot("02_incendio_humo_pasillo.png"); tour.step = 23; tour.timer = 0; }
                    break;
                case 23:
                    if (!frameCrowd(0.0f)) frameCrowd(4.0f);
                    if (tour.timer > 1.0f) { shot("02b_evacuacion_personas.png"); hideRoof = true; tour.step = 3; tour.timer = 0; }
                    break;
                case 3:
                    lights.blackout = true;
                    lookAt(glm::vec3(fr.x - 4.0f, fr.y + 16.0f, fr.z + 14.0f), glm::vec3(fr.x, fr.y, fr.z));
                    if (tour.timer > 1.5f) { shot("03_apagon_luces_emergencia.png"); tour.step++; tour.timer = 0; }
                    break;
                case 4:
                    lights.blackout = false;
                    hideRoof = true;
                    showNav = true;
                    simUi.edit = ScenarioParams::defaults(ScenarioType::Earthquake);
                    simUi.requestLoad = true;
                    tour.step++; tour.timer = 0;
                    break;
                case 5:
                    hideRoof = true;
                    lookAt(glm::vec3(43.0f, 38.0f, 18.0f), glm::vec3(43.0f, 4.0f, -10.0f));
                    if (tour.timer > 10.0f) { shot("04_sismo_rutas_replanificadas.png"); tour.step++; tour.timer = 0; }
                    break;
                case 6:
                    simUi.edit = ScenarioParams::defaults(ScenarioType::Congestion);
                    simUi.requestLoad = true;
                    tour.step++; tour.timer = 0;
                    break;
                case 7:
                    hideRoof = true;
                    hideRoof = false;
                    showNav = true;
                    showNav = false;
                    if (!frameCrowd(0.0f)) lookAt(glm::vec3(43.0f, 5.0f, 16.0f), glm::vec3(43.0f, 0.5f, 0.0f));
                    if (tour.timer > 10.0f) { shot("05_congestion_planta_baja.png"); tour.step++; tour.timer = 0; }
                    break;
                case 8:
                    showNav = false;
                    hideRoof = false;
                    showInspector = true;
                    lookAt(glm::vec3(43.0f, 9.7f, -6.0f), glm::vec3(30.0f, 9.0f, -6.0f));
                    currentMouseX = winW * 0.5;
                    currentMouseY = winH * 0.5;
                    performRaycastSelection(winW, winH, view, projection);
                    if (tour.timer > 1.0f) { shot("06_picking_triangulo_inspector.png"); tour.step++; tour.timer = 0; }
                    break;
                default: glfwSetWindowShouldClose(window, GLFW_TRUE); break;
                }
            }
            glfwSwapBuffers(window);
        }

        voice.cancel();
        g_pVoice = nullptr;
        g_onObstaclesChanged = nullptr;   // captura el ejecutor local
        glDeleteTextures(1, &floorTex);
        glDeleteTextures(1, &specGridTex);
        glDeleteTextures(1, &tileNormalMap);
        glDeleteTextures(1, &roughnessMap);
        shadowMap.cleanUp();
        nav.releaseGL();
        sim.releaseGL();
        g_Entities.clear();
        g_pBuildingEntity = nullptr;
        g_pDisplay = nullptr;
        g_pAvatars = nullptr;
        g_pSim = nullptr;
        g_pNav = nullptr;
        g_pDoors = nullptr;
        Avatar::cleanupStaticBuffers();
        gizmo.cleanup();
        inspector.shutdown();
    }
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
