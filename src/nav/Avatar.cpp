#include "Avatar.h"
#include "../core/Entity.h"
#include "../core/Ray.h"
#include <cmath>
#include <algorithm>

std::map<std::string, std::shared_ptr<Model>> Avatar::s_memberModels;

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

    // Preservar la posición actual tridimensional como punto de partida suave
    glm::vec3 curPos = transform.Position;
    currentPath.clear();
    currentPath.push_back(curPos);
    for (const auto& wp : newWaypoints)
    {
        currentPath.push_back(wp);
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
        targetWaypointIndex = 1;
    }
}

void Avatar::update(float deltaTime, bool emergencyActive, const Entity* buildingEntity)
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
                isEvacuated = true;
            }
        }
    }
    else
    {
        glm::vec3 dir = toTarget / dist;
        transform.Position += dir * step;

        // Orientar avatar en la dirección de traslación horizontal
        if (std::abs(dir.x) > 1e-3f || std::abs(dir.z) > 1e-3f)
        {
            float targetAngle = glm::degrees(std::atan2(dir.x, dir.z));
            transform.Rotation.y = targetAngle;
        }
    }

    // Ground Snapping: trazado de rayo vertical descendente contra la losa y peldaños del edificio
    if (buildingEntity)
    {
        Ray downRay(transform.Position + glm::vec3(0.0f, 1.2f, 0.0f), glm::vec3(0.0f, -1.0f, 0.0f));
        float tHit = 0.0f;
        glm::vec3 hitPoint(0.0f);
        if (buildingEntity->intersectRay(downRay, tHit, hitPoint, true) && tHit < 2.5f)
        {
            float groundY = hitPoint.y;
            // Suavizado exponencial para transiciones suaves en gradas y losas
            transform.Position.y = glm::mix(transform.Position.y, groundY, std::min(1.0f, deltaTime * 14.0f));
        }
    }
}

std::shared_ptr<Model> Avatar::getModelForAvatar(const std::string& name)
{
    std::string key = "humanoid";
    if (name.find("Joserh") != std::string::npos) key = "humanoid_joserh";
    else if (name.find("Jean") != std::string::npos) key = "humanoid_jean";
    else if (name.find("Joaquin") != std::string::npos) key = "humanoid_joaquin";
    else if (name.find("Alex") != std::string::npos) key = "humanoid_alex";
    else if (name.find("Arnold") != std::string::npos) key = "humanoid_arnold";

    auto it = s_memberModels.find(key);
    if (it != s_memberModels.end())
    {
        return it->second;
    }

    std::string path = "assets/models/" + key + ".obj";
    auto newModel = std::make_shared<Model>(path);
    s_memberModels[key] = newModel;
    return newModel;
}

void Avatar::draw(const Shader& shader) const
{
    auto model = getModelForAvatar(name);
    if (!model) return;

    glm::mat4 modelMat = transform.getModelMatrix();
    shader.setMat4("model", modelMat);
    shader.setBool("isSelected", false);
    shader.setVec3("tintColor", glm::vec3(1.0f));

    shader.setVec3("material.ambient", glm::vec3(0.35f));
    shader.setVec3("material.diffuse", glm::vec3(0.85f));
    shader.setVec3("material.specular", glm::vec3(0.40f));
    shader.setFloat("material.shininess", 32.0f);
    shader.setBool("hasTexture", false);
    shader.setBool("hasSpecularMap", false);
    shader.setBool("hasNormalMap", false);
    shader.setBool("hasRoughnessMap", false);

    model->draw(shader);
}

void Avatar::cleanupStaticBuffers()
{
    s_memberModels.clear();
}

float Avatar::getProgressPercentage() const
{
    if (currentPath.size() <= 1) return 0.0f;
    return (static_cast<float>(targetWaypointIndex) / static_cast<float>(currentPath.size() - 1)) * 100.0f;
}
