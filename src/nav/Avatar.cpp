#include "Avatar.h"
#include <cmath>
#include <algorithm>

std::shared_ptr<CapsuleMesh> Avatar::s_capsuleMesh = nullptr;

Avatar::Avatar()
    : name("Joserh Kent"),
      startNodeId(0),
      goalNodeId(7),
      exitName("Salida Este"),
      transform(glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(0.0f), glm::vec3(1.0f)),
      color(0.10f, 0.85f, 0.70f),
      speed(3.2f),
      reactionDelay(0.4f)
{
}

Avatar::Avatar(const std::string& name, const glm::vec3& color, float speed, float reactionDelay,
               int startNodeId, int goalNodeId, const std::string& exitName)
    : name(name),
      startNodeId(startNodeId),
      goalNodeId(goalNodeId),
      exitName(exitName),
      transform(glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(0.0f), glm::vec3(1.0f)),
      color(color),
      speed(speed),
      reactionDelay(reactionDelay)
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

void Avatar::replanPath(const std::vector<glm::vec3>& newWaypoints)
{
    if (newWaypoints.empty()) return;

    // Preservar la posición actual como punto de partida suave
    glm::vec3 curPos = transform.Position;
    curPos.y = 0.0f;
    currentPath.clear();
    currentPath.push_back(curPos);
    for (const auto& wp : newWaypoints)
    {
        glm::vec3 p = wp;
        p.y = 0.0f;
        currentPath.push_back(p);
    }
    targetWaypointIndex = 1;
    isMoving = true;
    reachedDestination = false;
    isEvacuated = false;
}

void Avatar::startNavigation()
{
    if (currentPath.size() >= 2)
    {
        isMoving = true;
        reachedDestination = false;
        isEvacuated = false;
    }
}

void Avatar::pauseNavigation()
{
    isMoving = false;
}

void Avatar::resetToStart()
{
    delayTimer = 0.0f;
    isMoving = false;
    reachedDestination = false;
    isEvacuated = false;
    if (!currentPath.empty())
    {
        transform.Position = currentPath[0];
        transform.Position.y = 0.0f; // Base de la cápsula sobre el piso
        targetWaypointIndex = 1;
    }
}

void Avatar::update(float deltaTime, bool emergencyActive)
{
    if (!emergencyActive)
    {
        isMoving = false;
        return;
    }

    if (delayTimer < reactionDelay)
    {
        delayTimer += deltaTime;
        return;
    }

    if (!isMoving && !reachedDestination && currentPath.size() >= 2)
    {
        isMoving = true;
    }

    if (!isMoving || currentPath.size() < 2 || targetWaypointIndex >= static_cast<int>(currentPath.size()))
    {
        return;
    }

    glm::vec3 target = currentPath[targetWaypointIndex];
    target.y = 0.0f;

    glm::vec3 toTarget = target - transform.Position;
    toTarget.y = 0.0f;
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
                isEvacuated = true;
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
    if (!s_capsuleMesh)
    {
        s_capsuleMesh = std::make_shared<CapsuleMesh>(0.24f, 1.70f, 16, 8);
    }

    glm::mat4 model = transform.getModelMatrix();
    shader.setMat4("model", model);
    shader.setBool("isSelected", false);
    shader.setVec3("tintColor", color);

    shader.setVec3("material.ambient", glm::vec3(0.35f));
    shader.setVec3("material.diffuse", glm::vec3(0.85f));
    shader.setVec3("material.specular", glm::vec3(0.9f));
    shader.setFloat("material.shininess", 32.0f);
    shader.setBool("hasTexture", false);
    shader.setBool("hasSpecularMap", false);

    s_capsuleMesh->draw();
}

void Avatar::cleanupStaticBuffers()
{
    s_capsuleMesh.reset();
}

float Avatar::getProgressPercentage() const
{
    if (currentPath.size() <= 1) return 0.0f;
    return (static_cast<float>(targetWaypointIndex) / static_cast<float>(currentPath.size() - 1)) * 100.0f;
}
