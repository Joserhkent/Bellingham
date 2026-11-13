#include "Avatar.h"
#include <cmath>
#include <algorithm>

Avatar::Avatar()
    : transform(glm::vec3(0.0f, 0.6f, 0.0f), glm::vec3(0.0f), glm::vec3(0.5f, 1.2f, 0.5f))
{
}

Avatar::~Avatar()
{
}

void Avatar::setPath(const std::vector<glm::vec3>& waypoints)
{
    currentPath = waypoints;
    resetToStart();
}

void Avatar::startNavigation()
{
    if (currentPath.size() >= 2)
    {
        isMoving = true;
        reachedDestination = false;
    }
}

void Avatar::pauseNavigation()
{
    isMoving = false;
}

void Avatar::resetToStart()
{
    if (!currentPath.empty())
    {
        transform.Position = currentPath[0];
        transform.Position.y = 0.6f; // Altura sobre el suelo
        targetWaypointIndex = 1;
        isMoving = false;
        reachedDestination = false;
    }
}

void Avatar::update(float deltaTime)
{
    if (!isMoving || currentPath.size() < 2 || targetWaypointIndex >= static_cast<int>(currentPath.size()))
    {
        return;
    }

    glm::vec3 target = currentPath[targetWaypointIndex];
    target.y = 0.6f;

    glm::vec3 toTarget = target - transform.Position;
    float dist = glm::length(toTarget);

    float step = speed * deltaTime;

    if (dist <= step || dist < 1e-4f)
    {
        transform.Position = target;
        targetWaypointIndex++;

        if (targetWaypointIndex >= static_cast<int>(currentPath.size()))
        {
            if (isLooping)
            {
                targetWaypointIndex = 0;
            }
            else
            {
                isMoving = false;
                reachedDestination = true;
            }
        }
    }
    else
    {
        glm::vec3 dir = toTarget / dist;
        transform.Position += dir * step;

        // Orientar avatar en la dirección de traslación
        float targetAngle = glm::degrees(std::atan2(dir.x, dir.z));
        transform.Rotation.y = targetAngle;
    }
}

void Avatar::draw(const Shader& shader) const
{
    glm::mat4 model = transform.getModelMatrix();
    shader.setMat4("model", model);
    shader.setBool("isSelected", false);
    shader.setVec3("tintColor", color);

    shader.setVec3("material.ambient", glm::vec3(0.3f));
    shader.setVec3("material.diffuse", glm::vec3(0.85f));
    shader.setVec3("material.specular", glm::vec3(0.9f));
    shader.setFloat("material.shininess", 64.0f);
    shader.setBool("hasTexture", false);
    shader.setBool("hasSpecularMap", false);

    bodyMesh.draw();
}

float Avatar::getProgressPercentage() const
{
    if (currentPath.size() <= 1) return 0.0f;
    return (static_cast<float>(targetWaypointIndex) / static_cast<float>(currentPath.size() - 1)) * 100.0f;
}
