#pragma once

// Interfaz de juego (F1-F4): panel de estado, subtítulos, ayuda y etiquetas sobre los integrantes
#include "AppState.h"

namespace app
{
    void renderGameHUD(int winW, int winH, CrowdSimulator& sim, InspectorSim& simUi);
    void renderSubtitles(int winW, int winH);
    void renderHelp(int winW, int winH);
    void drawLabel(const glm::vec3& world, const std::string& text, const glm::vec3& color, const glm::mat4& vp, int winW, int winH);
}
