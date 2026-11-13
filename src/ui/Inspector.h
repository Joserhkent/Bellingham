#pragma once

#include <glm/glm.hpp>
#include "../core/Transform.h"
#include "../core/Camera.h"

struct GLFWwindow;

class Inspector
{
public:
    Inspector();
    ~Inspector();

    void init(GLFWwindow* window);
    void beginFrame();
    void render(Transform& transform,
                Camera& camera,
                const glm::mat4& model,
                const glm::mat4& view,
                const glm::mat4& projection,
                int windowWidth,
                int windowHeight,
                bool& autoRotate,
                float& autoRotateSpeed,
                bool cursorCaptured);
    void endFrame();
    void shutdown();

private:
    int selectedVertexIndex;
    glm::vec3 customVertex;
    bool useCustomVertex;

    void drawMatrixTable(const char* label, const glm::mat4& mat);
};
