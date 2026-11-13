#pragma once

#include <vector>
#include <glm/glm.hpp>
#include "../core/Transform.h"
#include "../core/CubeMesh.h"
#include "../core/Shader.h"

class Avatar
{
public:
    Transform transform;
    glm::vec3 color{0.10f, 0.85f, 0.70f}; // Color distintivo cian/esmeralda de agente de rescate
    float speed{3.0f};                    // Metros por segundo
    bool isMoving{false};
    bool isLooping{false};
    bool reachedDestination{false};

    Avatar();
    ~Avatar();

    void setPath(const std::vector<glm::vec3>& waypoints);
    void startNavigation();
    void pauseNavigation();
    void resetToStart();

    void update(float deltaTime);
    void draw(const Shader& shader) const;

    float getProgressPercentage() const;
    int getCurrentWaypointIndex() const { return targetWaypointIndex; }
    size_t getTotalWaypoints() const { return currentPath.size(); }

private:
    std::vector<glm::vec3> currentPath;
    int targetWaypointIndex{0};
    CubeMesh bodyMesh;
};
