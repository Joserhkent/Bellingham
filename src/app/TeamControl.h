#pragma once

// Acciones sobre los integrantes y la escena: seguimiento, control manual, asientos, pisos y prueba del docente
#include "AppState.h"

namespace app
{
    void notify(const std::string& s, float seconds = 3.0f);
    void loadSeats(const std::string& path);
    void setCursorMode(GLFWwindow* window, bool captured);
    float normalizeAngle(float a);
    void captureScreenshot(const std::string& path, int width, int height, bool jpeg = false);
    int activeAvatar();
    int activeAgentIndex();
    std::string activeAgentKey();
    glm::vec3 floorEntryPoint(int floor);
    void enterFloor(GLFWwindow* window, int floor);
    void switchActiveAvatar(int newIdx);
    void setManualControl(bool manual);
    void standUpSafely(Avatar& av);
    void trySit(Avatar& av);
    bool placeAtCursor(const Ray& ray);
}
