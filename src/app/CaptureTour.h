#pragma once

#include "AppState.h"

// Recorrido automático (--capture <dir>): fija escenarios y cámaras y guarda capturas reproducibles
namespace app
{
    struct CaptureTour
    {
        bool active{false};
        std::string dir;
        bool videoFrames{false};
        unsigned frameCount{0};
        bool audioCaptured{false};
        std::vector<float> sample;
        float sampleSeconds{0.0f};
        void drawGuide() const;
        double frameElapsed{0.0};
        int step{0};
        float timer{0.0f};
        int routeAgent{-1};
        glm::vec3 cubeSite{0.0f};
        std::vector<int> originalRoute;
        std::string originalExit;
        std::string routeResult;
        std::string mouthState;

        void update(GLFWwindow* window, CrowdSimulator& sim, NavMesh& nav, InspectorSim& simUi, VoicePipeline& voice,
                    const glm::mat4& view, const glm::mat4& projection, int winW, int winH, int fbW, int fbH);
    };
}
