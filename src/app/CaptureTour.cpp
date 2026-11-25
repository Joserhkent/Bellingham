#include "CaptureTour.h"

#include "InputController.h"
#include "TeamControl.h"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <filesystem>

namespace app
{
    void CaptureTour::update(GLFWwindow* window, CrowdSimulator& sim, NavMesh& nav, InspectorSim& simUi, VoicePipeline& voice,
                             const glm::mat4& view, const glm::mat4& projection, int winW, int winH, int fbW, int fbH)
    {
        timer += deltaTime;
        auto shot = [&](const char* name) {
            std::filesystem::create_directories(dir);
            captureScreenshot(dir + "/" + name, fbW, fbH);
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
        switch (step)
        {
        case 0: if (timer > 3.0f) { shot("01_seguimiento_integrante.png"); showHelp = true; step = 30; timer = 0; } break;
        case 30: if (timer > 0.5f) { shot("00_ayuda_f1.png"); showHelp = false; showTeacher = true; step = 31; timer = 0; } break;
        case 31: if (timer > 0.5f) { shot("00_panel_docente_f4.png"); showTeacher = false; step = 20; timer = 0; } break;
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
            step = 21; timer = 0;
            break;
        }
        case 21:
            lookAt(glm::vec3(20.3f, 9.05f, -14.6f), glm::vec3(20.45f, 8.55f, -16.475f));
            if (timer > 1.5f)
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
                step = 22; timer = 0;
            }
            break;
        case 22:
            switchActiveAvatar(0);
            if (timer > 5.0f && !showVoice) { shot("01d_subtitulos.png"); showVoice = true; }
            if (timer > 6.0f) { shot("01c_consola_de_voz.png"); showVoice = false; step = 1; timer = 0; }
            break;
        case 1:
            simUi.edit = ScenarioParams::defaults(ScenarioType::Fire);
            simUi.requestLoad = true;
            sim.timeScale = 6.0f;
            step++; timer = 0;
            break;
        case 2:
            hideRoof = true;
            lookAt(glm::vec3(fr.x - 4.0f, fr.y + 16.0f, fr.z + 14.0f), glm::vec3(fr.x, fr.y, fr.z));
            if (timer > 8.0f) { shot("02_incendio_humo_pasillo.png"); step = 23; timer = 0; }
            break;
        case 23:
            if (!frameCrowd(0.0f)) frameCrowd(4.0f);
            if (timer > 1.0f) { shot("02b_evacuacion_personas.png"); hideRoof = true; step = 3; timer = 0; }
            break;
        case 3:
            lights.blackout = true;
            lookAt(glm::vec3(fr.x - 4.0f, fr.y + 16.0f, fr.z + 14.0f), glm::vec3(fr.x, fr.y, fr.z));
            if (timer > 1.5f) { shot("03_apagon_luces_emergencia.png"); step++; timer = 0; }
            break;
        case 4:
            lights.blackout = false;
            hideRoof = true;
            showNav = true;
            simUi.edit = ScenarioParams::defaults(ScenarioType::Earthquake);
            simUi.requestLoad = true;
            step++; timer = 0;
            break;
        case 5:
            hideRoof = true;
            lookAt(glm::vec3(43.0f, 38.0f, 18.0f), glm::vec3(43.0f, 4.0f, -10.0f));
            if (timer > 10.0f) { shot("04_sismo_rutas_replanificadas.png"); step++; timer = 0; }
            break;
        case 6:
            simUi.edit = ScenarioParams::defaults(ScenarioType::Congestion);
            simUi.requestLoad = true;
            step++; timer = 0;
            break;
        case 7:
            hideRoof = true;
            hideRoof = false;
            showNav = true;
            showNav = false;
            if (!frameCrowd(0.0f)) lookAt(glm::vec3(43.0f, 5.0f, 16.0f), glm::vec3(43.0f, 0.5f, 0.0f));
            if (timer > 10.0f) { shot("05_congestion_planta_baja.png"); step++; timer = 0; }
            break;
        case 8:
            showNav = false;
            hideRoof = false;
            showInspector = true;
            lookAt(glm::vec3(43.0f, 9.7f, -6.0f), glm::vec3(30.0f, 9.0f, -6.0f));
            currentMouseX = winW * 0.5;
            currentMouseY = winH * 0.5;
            performRaycastSelection(winW, winH, view, projection);
            if (timer > 1.0f) { shot("06_picking_triangulo_inspector.png"); step++; timer = 0; }
            break;
        default: glfwSetWindowShouldClose(window, GLFW_TRUE); break;
        }
    }
}
