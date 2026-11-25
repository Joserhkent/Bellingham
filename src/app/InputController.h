#pragma once

// Teclado y ratón: callbacks de GLFW, modos de navegación, selección por rayo y movimiento WASD
#include "AppState.h"

namespace app
{
    void performRaycastSelection(int windowWidth, int windowHeight, const glm::mat4& view, const glm::mat4& projection);
    glm::vec3 currentPivot();
    void setNavMode(GLFWwindow* w, NavMode m);
    void doSelection(GLFWwindow* w, double cx, double cy);
    Ray cursorRay(GLFWwindow* w, double x, double y);
    void glfw_error_callback(int error, const char* description);
    void framebuffer_size_callback(GLFWwindow*, int width, int height);
    void window_focus_callback(GLFWwindow* w, int focused);
    void mouse_button_callback(GLFWwindow* w, int button, int action, int);
    void mouse_callback(GLFWwindow* w, double x, double y);
    void scroll_callback(GLFWwindow*, double, double yoffset);
    void key_callback(GLFWwindow* window, int key, int, int action, int mods);
    void processInput(GLFWwindow* window);
}
