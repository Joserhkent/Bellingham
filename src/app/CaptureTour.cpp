#include "CaptureTour.h"

#include "InputController.h"
#include "TeamControl.h"
#include "../voice/AudioUtil.h"
#include <imgui.h>

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>

namespace app
{
    void CaptureTour::drawGuide() const
    {
        const char* title = nullptr;
        const char* description = nullptr;
        switch (step)
        {
        case 32:
            title = "PISO 1 | LABORATORIOS DE FÍSICA";
            description = "Bancos del Lab C, pasillos interiores y vanos para la evacuación.";
            break;
        case 33:
            title = "PISO 2 | LABORATORIOS DE FÍSICA";
            description = "Los agentes recorren los pasillos y salen por las puertas de cada ambiente.";
            break;
        case 36:
            title = "PISO 3 | PABELLÓN DE INFORMÁTICA";
            description = "Lab C, pasillo y escaleras conectados con los dos pisos de Física.";
            break;
        case 34:
            title = "1. ABRE LA CONSOLA CON F3";
            description = "En Privacidad autoriza el micrófono y selecciona el avatar.";
            break;
        case 35:
            title = "2. MANTÉN Z PARA HABLAR Y SUELTA PARA ENVIAR";
            description = "Demostración con audio de prueba: «Enciende las luces de emergencia».";
            break;
        case 22:
            title = "3. REVISA LA TRANSCRIPCIÓN Y ESCUCHA LA RESPUESTA";
            description = mouthState.empty() ? "Whisper transcribe el audio y el motor ejecuta la orden." : mouthState.c_str();
            break;
        case 10:
            title = "RUTA ORIGINAL | F4 Y G";
            description = "Abre F4, muestra las rutas con G y selecciona el piso donde vas a colocar el cubo.";
            break;
        case 11:
            title = "COLOCAR CUBO SOBRE UNA RUTA";
            description = routeResult.empty() ? "Elige Colocar cubo y haz clic sobre el suelo del piso seleccionado." : routeResult.c_str();
            break;
        case 12:
            title = "MOVER O QUITAR EL CUBO";
            description = "Mover cubo cambia el punto bloqueado. Quitar cubos recupera la ruta disponible.";
            break;
        case 13:
            title = "CINCO INTEGRANTES DEL EQUIPO";
            description = "Teclas 5 a 9 para seguir a cada avatar. Los agentes calculan su marcha en los tres pisos.";
            break;
        case 14:
            title = "BIBLIOTECAS QUE USA GRAFIK";
            description = "OpenGL y GLFW para el visor. GLM para matrices. Assimp para modelos y esqueletos. Whisper y eSpeak NG para voz.";
            break;
        default: return;
        }
        const auto size = ImGui::GetIO().DisplaySize;
        ImGui::SetNextWindowPos(ImVec2(size.x * 0.5f, size.y - 28.0f), ImGuiCond_Always, ImVec2(0.5f, 1.0f));
        ImGui::SetNextWindowBgAlpha(0.93f);
        ImGui::Begin("##guia_demostracion", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs |
                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoFocusOnAppearing);
        ImGui::TextColored(ImVec4(0.36f, 0.85f, 0.95f, 1.0f), "%s", title);
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 660.0f);
        ImGui::TextUnformatted(description);
        ImGui::PopTextWrapPos();
        ImGui::End();
    }

    void CaptureTour::update(GLFWwindow* window, CrowdSimulator& sim, NavMesh& nav, InspectorSim& simUi, VoicePipeline& voice,
                             const glm::mat4& view, const glm::mat4& projection, int winW, int winH, int fbW, int fbH)
    {
        constexpr double framesPerSecond = 12.0;
        timer += deltaTime;
        if (videoFrames)
        {
            const unsigned wanted = static_cast<unsigned>(frameElapsed * framesPerSecond) + 1;
            if (wanted > frameCount)
            {
                const auto directory = std::filesystem::path(dir) / "fotogramas";
                if (frameCount == 0) std::filesystem::create_directories(directory);
                const auto name = (directory / (std::to_string(100000 + frameCount) + ".jpg")).string();
                captureScreenshot(name, fbW, fbH, true);
                ++frameCount;
                // Si el render es más lento que 12 FPS, repite el último fotograma para conservar la duración.
                for (; frameCount < wanted; ++frameCount)
                    std::filesystem::copy_file(name, directory / (std::to_string(100000 + frameCount) + ".jpg"),
                                               std::filesystem::copy_options::overwrite_existing);
            }
            frameElapsed += deltaTime;
        }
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
        auto frameCube = [&] {
            lookAt(cubeSite + glm::vec3(6.20f, 2.25f, 0.75f), cubeSite + glm::vec3(0, 0.65f, 0));
        };
        auto dropCube = [&](PlaceMode mode, const glm::vec3& position) {
            g_placeFloor = NavMesh::floorFromHeight(position.y);
            g_placeMode = mode;
            const bool placed = placeAtCursor(Ray(position + glm::vec3(0, 3.0f, 0), glm::vec3(0, -1, 0)));
            g_placeMode = PlaceMode::None;
            return placed && !sim.placedObstacles().empty();
        };
        switch (step)
        {
        case 0: if (timer > 3.0f) { shot("01_seguimiento_integrante.png"); showHelp = true; step = 30; timer = 0; } break;
        case 30: if (timer > 0.5f) { shot("00_ayuda_f1.png"); showHelp = false; showTeacher = true; step = 31; timer = 0; } break;
        case 31: if (timer > 0.5f) { shot("00_panel_docente_f4.png"); showTeacher = false; step = 32; timer = 0; } break;
        case 32:
            lookAt(glm::vec3(14.5f, 2.2f, -8.05f), glm::vec3(22.1f, 1.0f, -3.75f));
            if (timer > 3.8f) { shot("01a_laboratorio_fisica_p1.png"); step = 33; timer = 0; }
            break;
        case 33:
            lookAt(glm::vec3(22.8f, 6.25f, -7.9f), glm::vec3(15.8f, 5.0f, -3.4f));
            if (timer > 3.8f) { shot("01b_laboratorio_fisica_p2.png"); step = 36; timer = 0; }
            break;
        case 36:
            lookAt(glm::vec3(14.85f, 9.72f, -11.4f), glm::vec3(6.2f, 9.35f, -11.55f));
            if (timer > 5.2f) { shot("01b_piso3.png"); step = 34; timer = 0; showVoice = true; showSecondaryViewport = false; }
            break;
        case 34:
            if (activeAvatar() >= 0)
            {
                const auto& avatar = (*g_pAvatars)[activeAvatar()];
                const glm::vec3 face = avatar.transform.Position + glm::vec3(0, 1.58f, 0);
                const float yaw = glm::radians(avatar.transform.Rotation.y);
                float best = 0.0f;
                glm::vec3 cameraPosition = face + glm::vec3(0, 0.1f, -1.2f);
                for (const float offset : {0.0f, 0.55f, -0.55f, 1.1f, -1.1f})
                {
                    const glm::vec3 forward(-std::sin(yaw + offset), 0.0f, -std::cos(yaw + offset));
                    float distance = 2.6f;
                    glm::vec3 hit;
                    if (g_pBuildingEntity && g_pBuildingEntity->intersectRay(Ray(face, forward), distance, hit, true))
                        distance = std::min(2.6f, distance - 0.20f);
                    if (distance > best) { best = distance; cameraPosition = face + forward * distance; }
                    if (best >= 2.6f) break;
                }
                lookAt(cameraPosition + glm::vec3(0, 0.08f, 0), face - glm::vec3(0, 0.23f, 0));
            }
            if (timer > 4.0f)
            {
                TextToSpeech::Utterance order;
                if (voice.tts().synthesize("Enciende las luces de emergencia.", {"es-419", 155, 43, 46}, order))
                {
                    sample = audio::resample(audio::int16ToFloat(order.pcm), voice.tts().sampleRate(), 16000);
                    sampleSeconds = static_cast<float>(sample.size()) / 16000.0f;
                    if (videoFrames)
                    {
                        TextToSpeech::writeWav(dir + "/orden.wav", order.pcm, voice.tts().sampleRate());
                        std::ofstream(dir + "/orden_fotograma.txt") << frameCount + 12;
                    }
                }
                step = 35;
                timer = 0;
            }
            break;
        case 35:
            if (timer > 1.0f + sampleSeconds)
            {
                voice.submitDemoAudio(std::move(sample));
                step = 22;
                timer = 0;
            }
            break;
        case 22:
            if (voice.tts().isSpeaking())
                mouthState = "Audio transcrito. Respuesta del avatar con visema " + std::string(visemeName(voice.currentViseme())) + ".";
            else mouthState.clear();
            if (videoFrames && !audioCaptured && voice.tts().isSpeaking() &&
                voice.tts().currentText() == voice.lastResponse() &&
                voice.tts().writeCurrentWav(dir + "/respuesta.wav"))
            {
                const double start = frameCount - voice.tts().playbackMs() * framesPerSecond / 1000.0;
                std::ofstream(dir + "/respuesta_fotograma.txt") << std::max(1, static_cast<int>(std::lround(start)));
                audioCaptured = true;
            }
            if ((timer > 7.0f && voice.stage() == VoicePipeline::Stage::Idle) || timer > 25.0f)
            {
                shot("01c_consola_de_voz.png");
                std::ofstream(dir + "/verificacion_voz.txt") << voice.lastTranscript() << '\n' << voice.lastResponse() << '\n';
                if (voice.tts().isSpeaking()) voice.cancel();
                showVoice = false; step = 1; timer = 0;
            }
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
            hideRoof = false;
            showNav = false;
            if (!frameCrowd(0.0f)) lookAt(glm::vec3(43.0f, 5.0f, 16.0f), glm::vec3(43.0f, 0.5f, 0.0f));
            if (timer > 10.0f) { shot("05_congestion_planta_baja.png"); step++; timer = 0; }
            break;
        case 8:
            showNav = false;
            hideRoof = false;
            showInspector = true;
            showSecondaryViewport = true;
            lookAt(glm::vec3(43.0f, 9.7f, -6.0f), glm::vec3(30.0f, 9.0f, -6.0f));
            currentMouseX = winW * 0.5;
            currentMouseY = winH * 0.5;
            performRaycastSelection(winW, winH, view, projection);
            if (timer > 1.0f) { shot("06_picking_triangulo_inspector.png"); step++; timer = 0; }
            break;
        case 9:
            if (!videoFrames) { glfwSetWindowShouldClose(window, GLFW_TRUE); break; }
            simUi.edit = ScenarioParams::defaults(ScenarioType::Congestion);
            simUi.edit.agentCount = 45;
            simUi.edit.closedExit.clear();
            simUi.edit.dynamicObstacleCount = 0;
            simUi.requestLoad = true;
            sim.timeScale = 1.5f;
            showInspector = false;
            showSecondaryViewport = false;
            showTeacher = true;
            showNav = true;
            if (const auto* exit = nav.findExit("EXIT_P1_PRINCIPAL")) cubeSite = exit->position;
            frameCube();
            step = 10; timer = 0;
            break;
        case 10:
            frameCube();
            if (timer > 8.0f)
            {
                if (timer - deltaTime <= 8.0f) shot("07_ruta_antes_del_cubo.png");
                for (size_t i = 0; i < sim.agents().size(); ++i)
                {
                    const auto& agent = sim.agents()[i];
                    if (agent.state != AgentState::Evacuate || agent.exitId != "EXIT_P1_PRINCIPAL") continue;
                    routeAgent = static_cast<int>(i);
                    originalRoute = agent.path.nodes;
                    originalExit = agent.exitId;
                    break;
                }
                const bool placed = dropCube(PlaceMode::Obstacle, cubeSite);
                if (!placed && timer < 14.0f) break;
                std::ofstream(dir + "/verificacion_cubo.txt") << "Colocado: " << placed << "\nAgente: " << routeAgent
                    << "\nSalida anterior: " << originalExit << '\n';
                step = 11; timer = 0;
            }
            break;
        case 11:
            frameCube();
            if (timer > 0.7f && routeAgent >= 0 && routeResult.empty())
            {
                const auto& agent = sim.agents()[routeAgent];
                if (agent.path.found() && agent.path.nodes != originalRoute && agent.exitId != originalExit)
                {
                    const auto* exit = nav.findExit(agent.exitId);
                    routeResult = "Agente " + std::to_string(agent.id) + ": salida principal bloqueada. Ruta nueva hacia " +
                        (exit ? exit->name : agent.exitId) + ".";
                    std::ofstream(dir + "/verificacion_cubo.txt", std::ios::app)
                        << "Ruta cambiada: 1\nSalida nueva: " << agent.exitId << '\n';
                }
            }
            if (timer > 12.0f)
            {
                shot("08_cubo_y_ruta_alternativa.png");
                step = 12; timer = 0;
                sim.timeScale = 1.0f;
            }
            break;
        case 12:
            frameCube();
            if (timer > 1.0f && timer - deltaTime <= 1.0f)
            {
                const int node = nav.nearestNode(cubeSite + glm::vec3(3.25f, 0, 0), 1.0f, true);
                const bool moved = node >= 0 && dropCube(PlaceMode::MoveObstacle, nav.nodePosition(node));
                std::ofstream(dir + "/verificacion_cubo.txt", std::ios::app) << "Movido: " << moved << '\n';
            }
            if (timer > 7.0f && timer - deltaTime <= 7.0f)
            {
                sim.clearPlacedObstacles();
                if (g_onObstaclesChanged) g_onObstaclesChanged();
                g_placeMsg = "Cubos retirados.";
                std::ofstream(dir + "/verificacion_cubo.txt", std::ios::app) << "Retirado: " << sim.placedObstacles().empty() << '\n';
            }
            if (timer > 12.0f) { showTeacher = false; showNav = false; step = 13; timer = 0; }
            break;
        case 13:
            if (g_pAvatars && !g_pAvatars->empty())
            {
                const size_t index = std::min(g_pAvatars->size() - 1, static_cast<size_t>(timer / 3.3f));
                if (activeAvatar() != static_cast<int>(index)) switchActiveAvatar(static_cast<int>(index));
                camera.mode = CameraMode::SEGUIMIENTO;
            }
            if (timer > 17.0f) { step = 14; timer = 0; }
            break;
        case 14:
            lookAt(glm::vec3(43.0f, 41.0f, 18.0f), glm::vec3(43.0f, 4.0f, -10.0f));
            hideRoof = true;
            if (timer > 13.0f) { shot("09_cierre_y_bibliotecas.png"); step++; }
            break;
        default: glfwSetWindowShouldClose(window, GLFW_TRUE); break;
        }
    }
}
