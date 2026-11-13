#pragma once

#include <vector>
#include <glm/glm.hpp>
#include "../core/Transform.h"
#include "../core/Camera.h"
#include "../core/Entity.h"
#include "../core/Ray.h"

struct GLFWwindow;

class Inspector
{
public:
    Inspector();
    ~Inspector();

    void init(GLFWwindow* window);
    void beginFrame();
    void render(std::vector<Entity*>& entities,
                int& selectedEntityIndex,
                Camera& camera,
                const glm::mat4& view,
                const glm::mat4& projection,
                int windowWidth,
                int windowHeight,
                double mouseX,
                double mouseY,
                const Ray& lastRay,
                bool lastRayHit,
                float lastHitDistance,
                const glm::vec3& lastHitPoint,
                bool& autoRotate,
                float& autoRotateSpeed,
                bool& showAABB,
                bool cursorCaptured);
    void endFrame();
    void shutdown();

private:
    bool isInitialized;
    int selectedVertexIndex;
    glm::vec3 customVertex;
    bool useCustomVertex;

    void drawMatrixTable(const char* label, const glm::mat4& mat);
};
