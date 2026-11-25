#pragma once

#include "AppState.h"

// Recorrido automático (--capture <dir>): fija escenarios y cámaras y guarda capturas reproducibles
namespace app
{
    struct CaptureTour
    {
        bool active{false};
        std::string dir;
        int step{0};
        float timer{0.0f};

        void update(GLFWwindow* window, CrowdSimulator& sim, NavMesh& nav, InspectorSim& simUi, VoicePipeline& voice,
                    const glm::mat4& view, const glm::mat4& projection, int winW, int winH, int fbW, int fbH);
    };
}
