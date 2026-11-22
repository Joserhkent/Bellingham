#include "Avatar.h"
#include "../core/Entity.h"
#include "../core/Ray.h"
#include <cmath>
#include <algorithm>
#include <fstream>
#include <glm/gtc/constants.hpp>

std::map<std::string, std::shared_ptr<Model>> Avatar::s_memberModels;

std::shared_ptr<Animation> Avatar::s_idleAnim = nullptr;
std::shared_ptr<Animation> Avatar::s_walkAnim = nullptr;
std::shared_ptr<Animation> Avatar::s_turnAnim = nullptr;
std::shared_ptr<Animation> Avatar::s_alertAnim = nullptr;
std::shared_ptr<Animation> Avatar::s_sitAnim = nullptr;
bool Avatar::s_animationsInitialized = false;

void Avatar::initAnimations()
{
    if (!s_animationsInitialized)
    {
        s_idleAnim = Animation::createIdleAnimation();
        s_walkAnim = Animation::createWalkAnimation();
        s_turnAnim = Animation::createTurnAnimation();
        s_alertAnim = Animation::createAlertAnimation();
        s_sitAnim = Animation::createSitAnimation();
        s_animationsInitialized = true;
    }
}

Avatar::Avatar()
    : name("Joserh Kent"),
      startNodeId(0),
      goalNodeId(7),
      exitName("Salida Este"),
      transform(glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(0.0f), glm::vec3(1.0f)),
      color(0.10f, 0.85f, 0.70f),
      speed(3.2f),
      reactionDelay(0.4f),
      isPlaceholder(true)
{
    initAnimations();
    auto model = getModelForAvatar(name);
    if (model && model->hasAnimation("idle"))
    {
        animator.playAnimation(model->getAnimation("idle"), 0.0f);
    }
    else
    {
        animator.playAnimation(s_idleAnim, 0.0f);
    }
    animState = AvatarAnimState::Idle;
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
      reactionDelay(reactionDelay),
      isPlaceholder(true)
{
    initAnimations();
    std::string key = "joserh";
    if (name.find("Jean") != std::string::npos) key = "jean";
    else if (name.find("Joaquin") != std::string::npos) key = "joaquin";
    else if (name.find("Alex") != std::string::npos) key = "alex";
    else if (name.find("Arnold") != std::string::npos) key = "arnold";

    std::ifstream realFile("assets/avatars/" + key + "_real.glb");
    isPlaceholder = !realFile.good();

    auto model = getModelForAvatar(name);
    if (model && model->hasAnimation("idle"))
    {
        animator.playAnimation(model->getAnimation("idle"), 0.0f);
    }
    else
    {
        animator.playAnimation(s_idleAnim, 0.0f);
    }
    animState = AvatarAnimState::Idle;
}

Avatar::~Avatar()
{
}

void Avatar::setAnimationState(AvatarAnimState newState, float blendDuration)
{
    if (newState == animState) return;

    animState = newState;
    auto model = getModelForAvatar(name);

    switch (newState)
    {
        case AvatarAnimState::Idle:
            if (model && model->hasAnimation("idle"))
                animator.playAnimation(model->getAnimation("idle"), blendDuration);
            else
                animator.playAnimation(s_idleAnim, blendDuration);
            break;
        case AvatarAnimState::Walk:
            if (model && model->hasAnimation("walk"))
                animator.playAnimation(model->getAnimation("walk"), blendDuration);
            else
                animator.playAnimation(s_walkAnim, blendDuration);
            break;
        case AvatarAnimState::Turn:
            if (model && model->hasAnimation("turn"))
                animator.playAnimation(model->getAnimation("turn"), blendDuration);
            else
                animator.playAnimation(s_turnAnim, blendDuration);
            break;
        case AvatarAnimState::Alert:
            if (model && (model->hasAnimation("react") || model->hasAnimation("alert")))
            {
                auto anim = model->hasAnimation("react") ? model->getAnimation("react") : model->getAnimation("alert");
                animator.playAnimation(anim, blendDuration);
            }
            else
            {
                animator.playAnimation(s_alertAnim, blendDuration);
            }
            break;
        case AvatarAnimState::Sit:
            if (model && model->hasAnimation("sit"))
                animator.playAnimation(model->getAnimation("sit"), blendDuration);
            else
                animator.playAnimation(s_sitAnim, blendDuration);
            break;
    }
}

void Avatar::sitOnSeat(const glm::vec3& seatPos, float seatYaw)
{
    if (isSitting) return;
    preSitPosition = transform.Position;
    preSitYaw = transform.Rotation.y;
    isSitting = true;
    transform.Position = seatPos;
    transform.Rotation.y = seatYaw;
    isMoving = false;
    setAnimationState(AvatarAnimState::Sit, 0.20f);
}

void Avatar::standUp()
{
    if (!isSitting) return;
    isSitting = false;
    transform.Position = preSitPosition;
    transform.Rotation.y = preSitYaw;
    setAnimationState(AvatarAnimState::Idle, 0.20f);
}

void Avatar::toggleSit()
{
    if (isSitting)
    {
        standUp();
    }
    else
    {
        isSitting = true;
        preSitPosition = transform.Position;
        preSitYaw = transform.Rotation.y;
        setAnimationState(AvatarAnimState::Sit, 0.25f);
    }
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
    setAnimationState(AvatarAnimState::Walk, 0.15f);
}

void Avatar::startNavigation()
{
    if (currentPath.size() >= 2)
    {
        isMoving = true;
        reachedDestination = false;
        isEvacuated = false;
        setAnimationState(AvatarAnimState::Walk, 0.20f);
    }
}

void Avatar::pauseNavigation()
{
    isMoving = false;
    setAnimationState(AvatarAnimState::Idle, 0.20f);
}

void Avatar::resetToStart()
{
    if (!currentPath.empty())
    {
        transform.Position = currentPath[0];
        targetWaypointIndex = 1;
        isMoving = false;
        reachedDestination = false;
        isEvacuated = false;
        delayTimer = 0.0f;
        setAnimationState(AvatarAnimState::Idle, 0.0f);

        if (currentPath.size() >= 2)
        {
            glm::vec3 dir = currentPath[1] - currentPath[0];
            dir.y = 0.0f;
            if (glm::length(dir) > 0.001f)
            {
                dir = glm::normalize(dir);
                float angle = std::atan2(-dir.x, -dir.z);
                transform.Rotation.y = glm::degrees(angle);
            }
        }
    }
}

void Avatar::applyManualLocomotion(const glm::vec3& resolvedDisplacement, float dt, const glm::vec3& intendedDir)
{
    isManualControlled = true;

    if (isSitting)
    {
        if (glm::length(glm::vec2(intendedDir.x, intendedDir.z)) > 0.001f)
        {
            standUp();
        }
        else
        {
            animator.updateAnimation(dt);
            return;
        }
    }

    // 1. Aplicar desplazamiento resuelto físicamente por PlayerCollision
    transform.Position += resolvedDisplacement;

    // 2. Orientación y animación
    float horizDisplacement = glm::length(glm::vec2(resolvedDisplacement.x, resolvedDisplacement.z));
    float horizIntended = glm::length(glm::vec2(intendedDir.x, intendedDir.z));

    if (horizIntended > 0.001f)
    {
        glm::vec3 dir = glm::normalize(glm::vec3(intendedDir.x, 0.0f, intendedDir.z));
        float targetAngle = glm::degrees(std::atan2(-dir.x, -dir.z));
        float currentAngle = transform.Rotation.y;
        float diff = targetAngle - currentAngle;
        while (diff > 180.0f) diff -= 360.0f;
        while (diff < -180.0f) diff += 360.0f;
        transform.Rotation.y += diff * std::min(1.0f, dt * 15.0f);

        setAnimationState(AvatarAnimState::Walk, 0.15f);
        // Si el desplazamiento físico es no nulo, ajustar velocidad de reproducción
        float effectiveSpeed = (dt > 1e-5f) ? (horizDisplacement / dt) : speed;
        animator.setPlaybackSpeed(std::clamp(effectiveSpeed / 2.5f, 0.3f, 1.5f));
    }
    else
    {
        setAnimationState(AvatarAnimState::Idle, 0.20f);
        animator.setPlaybackSpeed(1.0f);
    }

    animator.updateAnimation(dt);
}

void Avatar::applyManualLocomotion(const glm::vec3& moveDir, float dt, const Entity* buildingEntity)
{
    // Versión de compatibilidad
    applyManualLocomotion(moveDir, dt, moveDir);
}

void Avatar::update(float deltaTime, bool emergencyActive, const Entity* buildingEntity)
{
    if (isManualControlled)
    {
        // El movimiento se gestiona directamente mediante applyManualLocomotion()
        return;
    }

    // Máquina de estados de reacción ante emergencia
    if (emergencyActive && delayTimer < reactionDelay)
    {
        delayTimer += deltaTime;
        setAnimationState(AvatarAnimState::Alert, 0.15f);
        animator.updateAnimation(deltaTime);
        return;
    }

    if (!isMoving || currentPath.empty())
    {
        setAnimationState(AvatarAnimState::Idle, 0.20f);
        animator.updateAnimation(deltaTime);

        // Ground Snapping en reposo
        if (buildingEntity)
        {
            Ray downRay(transform.Position + glm::vec3(0.0f, 1.2f, 0.0f), glm::vec3(0.0f, -1.0f, 0.0f));
            float tHit = 0.0f;
            glm::vec3 hitPoint(0.0f);
            if (buildingEntity->intersectRay(downRay, tHit, hitPoint, true) && tHit < 2.5f)
            {
                float groundY = hitPoint.y;
                float diff = groundY - transform.Position.y;
                if (diff < 0.0f && diff >= -0.65f)
                {
                    transform.Position.y = groundY;
                }
                else
                {
                    transform.Position.y = glm::mix(transform.Position.y, groundY, std::min(1.0f, deltaTime * 25.0f));
                }
            }
        }
        return;
    }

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
            setAnimationState(AvatarAnimState::Idle, 0.20f);
            animator.updateAnimation(deltaTime);
            return;
        }
    }

    setAnimationState(AvatarAnimState::Walk, 0.15f);
    animator.setPlaybackSpeed(speed / 2.5f);
    animator.updateAnimation(deltaTime);

    glm::vec3 target = currentPath[targetWaypointIndex];
    glm::vec3 toTarget = target - transform.Position;
    float dist = glm::length(toTarget);

    float step = speed * deltaTime;

    if (dist <= step || dist < 0.55f)
    {
        transform.Position = target;
        targetWaypointIndex++;
    }
    else
    {
        glm::vec3 moveDir = glm::normalize(toTarget);
        transform.Position += moveDir * step;

        glm::vec3 horizDir = glm::vec3(moveDir.x, 0.0f, moveDir.z);
        if (glm::length(horizDir) > 0.001f)
        {
            horizDir = glm::normalize(horizDir);
            float targetAngle = glm::degrees(std::atan2(-horizDir.x, -horizDir.z));
            float currentAngle = transform.Rotation.y;
            float diff = targetAngle - currentAngle;
            while (diff > 180.0f) diff -= 360.0f;
            while (diff < -180.0f) diff += 360.0f;
            transform.Rotation.y += diff * std::min(1.0f, deltaTime * 12.0f);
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
            float diff = groundY - transform.Position.y;
            if (diff < 0.0f && diff >= -0.65f)
            {
                // En descenso de escaleras: snap continuo directo para que los pies nunca floten
                transform.Position.y = groundY;
            }
            else
            {
                // Suavizado exponencial para transiciones suaves en gradas y losas
                transform.Position.y = glm::mix(transform.Position.y, groundY, std::min(1.0f, deltaTime * 25.0f));
            }
        }
    }
}

std::shared_ptr<Model> Avatar::getModelForAvatar(const std::string& name)
{
    std::string memberKey = "joserh";
    if (name.find("Jean") != std::string::npos) memberKey = "jean";
    else if (name.find("Joaquin") != std::string::npos) memberKey = "joaquin";
    else if (name.find("Alex") != std::string::npos) memberKey = "alex";
    else if (name.find("Arnold") != std::string::npos) memberKey = "arnold";

    auto it = s_memberModels.find(memberKey);
    if (it != s_memberModels.end())
    {
        return it->second;
    }

    // Prioridad 1: Modelo real GLB personalizado (<nombre>_real.glb)
    std::string realPath = "assets/avatars/" + memberKey + "_real.glb";
    std::ifstream testReal(realPath);
    if (testReal.good())
    {
        testReal.close();
        auto newModel = std::make_shared<Model>(realPath);
        s_memberModels[memberKey] = newModel;
        return newModel;
    }
    testReal.close();

    // Prioridad 2: Modelo placeholder GLB generado en Blender con 22 huesos, visemas y 4 clips
    std::string placeholderPath = "assets/avatars/placeholder/" + memberKey + "_PLACEHOLDER.glb";
    std::ifstream testPlaceholder(placeholderPath);
    if (testPlaceholder.good())
    {
        testPlaceholder.close();
        auto newModel = std::make_shared<Model>(placeholderPath);
        s_memberModels[memberKey] = newModel;
        return newModel;
    }
    testPlaceholder.close();

    // Prioridad 3: Respaldo procedimental en formato OBJ
    std::string fallbackPath = "assets/models/humanoid_" + memberKey + ".obj";
    auto newModel = std::make_shared<Model>(fallbackPath);
    s_memberModels[memberKey] = newModel;
    return newModel;
}

void Avatar::setViseme(int id, float weight)
{
    auto model = getModelForAvatar(name);
    if (model)
    {
        model->setViseme(id, weight);
    }
}

void Avatar::setViseme(const std::string& vName, float weight)
{
    auto model = getModelForAvatar(name);
    if (model)
    {
        model->setViseme(vName, weight);
    }
}

void Avatar::resetVisemes()
{
    auto model = getModelForAvatar(name);
    if (model)
    {
        model->resetVisemes();
    }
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
    // Nota: hasTexture se conmuta de manera adaptativa por cada sub-malla en Mesh::draw
    shader.setBool("hasSpecularMap", false);
    shader.setBool("hasNormalMap", false);
    shader.setBool("hasRoughnessMap", false);

    // GPU Skeletal Skinning: subir las 22 matrices de transformación de huesos
    shader.setBool("u_HasAnimation", true);
    const auto& boneTransforms = animator.getFinalBoneMatrices();
    for (size_t i = 0; i < boneTransforms.size(); ++i)
    {
        shader.setMat4("finalBonesMatrices[" + std::to_string(i) + "]", boneTransforms[i]);
    }

    model->draw(shader);

    shader.setBool("u_HasAnimation", false);
}

void Avatar::drawShadow(const Shader& shadowShader) const
{
    auto model = getModelForAvatar(name);
    if (!model) return;

    glm::mat4 modelMat = transform.getModelMatrix();
    shadowShader.setMat4("model", modelMat);

    shadowShader.setBool("u_HasAnimation", true);
    const auto& boneTransforms = animator.getFinalBoneMatrices();
    for (size_t i = 0; i < boneTransforms.size(); ++i)
    {
        shadowShader.setMat4("finalBonesMatrices[" + std::to_string(i) + "]", boneTransforms[i]);
    }

    model->draw(shadowShader);

    shadowShader.setBool("u_HasAnimation", false);
}

void Avatar::cleanupStaticBuffers()
{
    s_memberModels.clear();
    s_idleAnim = nullptr;
    s_walkAnim = nullptr;
    s_turnAnim = nullptr;
    s_alertAnim = nullptr;
    s_sitAnim = nullptr;
    s_animationsInitialized = false;
}

float Avatar::getProgressPercentage() const
{
    if (currentPath.size() <= 1) return 0.0f;
    return (static_cast<float>(targetWaypointIndex) / static_cast<float>(currentPath.size() - 1)) * 100.0f;
}
