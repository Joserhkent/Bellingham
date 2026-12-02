#include "GameHUD.h"

#include "TeamControl.h"

#include <imgui.h>
#include <imgui_internal.h>   // FindWindowByName: posición de los paneles abiertos

#include <algorithm>
#include <cmath>

namespace app
{
    // ----------------------------------------------------------------------------------------- HUD
    static double g_subtitlesUntil = 0.0;   // mientras hay subtítulos no se muestra el aviso de puerta (se encimaban)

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
            modeButton("Colocar cubo", PlaceMode::Obstacle);
            ImGui::BeginDisabled(sim.placedObstacles().empty());
            modeButton("Mover cubo", PlaceMode::MoveObstacle);
            ImGui::SameLine();
            if (ImGui::Button("Quitar cubos"))
            {
                sim.clearPlacedObstacles();
                if (g_onObstaclesChanged) g_onObstaclesChanged();
                g_placeMsg = "Obstaculos retirados.";
            }
            ImGui::EndDisabled();
            ImGui::SetNextItemWidth(140.0f);
            const char* floors[] = { "Piso 1", "Piso 2", "Piso 3" };
            int floorIndex = g_placeFloor - 1;
            if (ImGui::Combo("Piso del cubo", &floorIndex, floors, 3)) g_placeFloor = floorIndex + 1;
            const auto stats = sim.stats();
            ImGui::Text("Evacuados %d/%d | Rutas recalculadas %d", stats.evacuated, stats.total, stats.replans);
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
        if (stage != VoicePipeline::Stage::Idle) g_subtitlesUntil = now + std::max(10.0, g_pVoice->lastResponse().size() / 15.0);   // legible aunque no haya TTS
        if (now > g_subtitlesUntil) return;
        // Se usa el lado libre más ancho que dejen los paneles abiertos (el usuario puede moverlos)
        float x0 = 0.0f, x1 = static_cast<float>(winW);
        const float maxH = winH * 0.30f;
        for (const char* name : { "Inspector grafico  [F2]", "Panel del docente  [F4]", "HUD_Team" })
        {
            const ImGuiWindow* panel = ImGui::FindWindowByName(name);
            if (!panel || !panel->WasActive) continue;
            const float l = panel->Pos.x, r = panel->Pos.x + panel->Size.x;
            if (panel->Pos.y + panel->Size.y < winH - 76.0f - maxH || r <= x0 || l >= x1) continue;
            if (l - x0 > x1 - r) x1 = l; else x0 = r;
        }
        if (x1 - x0 < 280.0f) { x0 = 0.0f; x1 = static_cast<float>(winW); }   // sin sitio a los lados: mejor centrado que ilegible
        const float w = std::min({ 760.0f, winW * 0.6f, x1 - x0 - 24.0f });
        ImGui::SetNextWindowPos(ImVec2((x0 + x1) * 0.5f, winH - 76.0f), ImGuiCond_Always, ImVec2(0.5f, 1.0f));
        ImGui::SetNextWindowSizeConstraints(ImVec2(w, 0.0f), ImVec2(w, maxH));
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
                    ImGui::TextWrapped("Transcripcion: %s", g_pVoice->lastTranscript().c_str());
                    ImGui::PopStyleColor();
                }
                if (stage == VoicePipeline::Stage::Interpreting) ImGui::TextColored(ImVec4(1, 0.7f, 0.3f, 1), "Interpretando...");
                else if (!g_pVoice->lastResponse().empty()) ImGui::TextWrapped("Respuesta: %s", g_pVoice->lastResponse().c_str());
            }
            ImGui::TextDisabled("Esc cancela   R repite   F3 consola completa");
            // Respuesta más alta que el cuadro: avanza sola al ritmo de lectura (la ventana no recibe el ratón)
            static std::string shown;
            static double shownAt = 0.0;
            if (shown != g_pVoice->lastResponse()) { shown = g_pVoice->lastResponse(); shownAt = now; }
            if (ImGui::GetScrollMaxY() > 0.0f)
                ImGui::SetScrollY(ImGui::GetScrollMaxY() * static_cast<float>(std::clamp((now - shownAt) / std::max(4.0, shown.size() / 15.0), 0.0, 1.0)));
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
            { "Flechas", "Girar la camara en control manual" },
            { "Q / E", "Sentarse / abrir o cerrar puerta" }, { "H", "Conversar con el integrante cercano (< 4 m)" },
            { "TAB / Esc", "Capturar / soltar el raton" }, { "V", "Colisiones si/no" },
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
}
