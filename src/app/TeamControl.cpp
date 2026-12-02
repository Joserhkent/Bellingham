#include "../nav/SeatApproach.h"
#include "TeamControl.h"

#include "InputController.h"

#include <nlohmann/json.hpp>
#include <stb/stb_image_write.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iostream>

namespace app
{
    void notify(const std::string& s, float seconds)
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

    void captureScreenshot(const std::string& path, int width, int height, bool jpeg)
    {
        std::vector<unsigned char> pixels(static_cast<size_t>(width) * height * 3);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
        std::vector<unsigned char> flipped(pixels.size());
        for (int y = 0; y < height; ++y)
            std::memcpy(&flipped[static_cast<size_t>(y) * width * 3], &pixels[static_cast<size_t>(height - 1 - y) * width * 3], static_cast<size_t>(width) * 3);
        if (jpeg)
        {
            stbi_write_jpg(path.c_str(), width, height, 3, flipped.data(), 82);
            return;
        }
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

    glm::vec3 floorEntryPoint(int floor)
    {
        // Celda transitable más cercana al hall central del piso (sin teletransportar dentro de muros)
        if (!g_pNav) return glm::vec3(43.0f, NavMesh::floorElevation(floor), -6.0f);
        int n = g_pNav->nearestNode(glm::vec3(43.0f, NavMesh::floorElevation(floor), -6.0f), 15.0f, true);
        return n >= 0 ? g_pNav->nodePosition(n) : glm::vec3(43.0f, NavMesh::floorElevation(floor), -6.0f);
    }

    void enterFloor(GLFWwindow* window, int floor)
    {
        if (floor >= 1 && floor <= 3) g_placeFloor = floor;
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
        // El punto donde termina de incorporarse debe ser transitable; si no, el más cercano del mismo piso
        if (g_pNav)
        {
            const glm::vec3 p = av.standTarget();
            if (!g_pNav->walkable(p, true))
            {
                const int n = g_pNav->nearestNode(p, 6.0f, true);
                if (n >= 0 && NavMesh::floorFromHeight(g_pNav->nodePosition(n).y) == NavMesh::floorFromHeight(p.y + 0.3f))
                    av.setStandTarget(g_pNav->nodePosition(n));
            }
        }
        av.standUp();
    }

    void trySit(Avatar& av)
    {
        if (av.isSitting) { standUpSafely(av); return; }
        if (av.inSitTransition()) return;   // todavía se está levantando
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
            av.sitOnSeatSurface(st.pos, Avatar::yawForDirection(facing), st.seatHeight, st.type == "bench" ? 0.20f : 0.0f);
            SeatSpace space;
            space.pc = &g_PlayerCollision;
            space.building = g_pBuildingEntity;
            space.floorY = st.pos.y - st.seatHeight;
            const SeatApproach plan = planSeatApproach(space, av.transform.Position, av.standTarget(), st.pos, facing);
            if (plan.found) av.setSitApproach(plan.stand, plan.via);
            else
            {
                av.standUp();   // aún en el acercamiento: queda de pie donde está
                notify("No hay espacio para llegar a ese asiento sin atravesar muebles: acercate por otro lado", 2.5f);
                return;
            }
            const char* what = st.type == "teacher" ? "escritorio docente" : (st.type == "bench" ? "banca" : "carpeta");
            notify(std::string("Sentado en ") + what + " (" + st.name + ")", 2.5f);
        }
        else
        {
            notify("No hay asientos libres a menos de 1.6 m en este piso", 2.5f);
        }
    }

    bool placeAtCursor(const Ray& ray)
    {
        if (!g_pSim || !g_pNav || !g_pBuildingEntity) return false;
        const bool cube = g_placeMode == PlaceMode::Obstacle || g_placeMode == PlaceMode::MoveObstacle;
        glm::vec3 hit(0.0f);
        int n = -1;
        if (cube)
        {
            const float y = NavMesh::floorElevation(g_placeFloor);
            if (std::abs(ray.direction.y) > 1e-5f)
            {
                const float t = (y - ray.origin.y) / ray.direction.y;
                if (t > 0.0f) n = g_pNav->cellAt(ray.getPoint(t));
            }
        }
        else
        {
            float t = 0.0f;
            if (g_pBuildingEntity->intersectRay(ray, t, hit, true))
                n = g_pNav->nearestNode(hit, 2.5f, true);
        }
        if (n < 0)
        {
            g_placeMsg = "El punto no es transitable. Revisa el piso seleccionado y apunta hacia el suelo.";
            return false;
        }
        const glm::vec3 p = g_pNav->nodePosition(n);
        const std::string where = g_pNav->describeLocation(p);
        if (cube)
        {
            for (const auto& agent : g_pSim->agents())
            {
                if (!agent.isActive() || NavMesh::floorFromHeight(agent.position.y) != g_placeFloor) continue;
                const auto offset = glm::abs(agent.position - p);
                if (offset.x < 0.9f + agent.radius && offset.z < 0.9f + agent.radius)
                {
                    g_placeMsg = "Hay un evacuante en esa posición. Coloca el cubo delante de él.";
                    return false;
                }
            }
        }
        switch (g_placeMode)
        {
        case PlaceMode::Fire: g_pSim->igniteAt(p, where); g_placeMsg = "Incendio iniciado en " + where + "."; break;
        case PlaceMode::Earthquake: g_pSim->earthquakeAt(p, where); g_placeMsg = "Sismo: escombros en " + where + "."; break;
        case PlaceMode::Obstacle: g_pSim->placeObstacle(p, 0.9f); g_placeMsg = "Cubo colocado en " + where + "."; break;
        case PlaceMode::MoveObstacle:
            g_placeMsg = g_pSim->moveLastObstacle(p) ? "Cubo movido a " + where + "." : "No hay obstaculos colocados.";
            break;
        default: return false;
        }
        if (g_onObstaclesChanged) g_onObstaclesChanged();
        std::cout << "[PruebaFinal] " << g_placeMsg << "\n";
        g_placeMode = PlaceMode::None;
        return true;
    }
}
