#include "Avatar.h"
#include "../anim/FaceVisemes.h"
#include "../core/Entity.h"
#include "../core/Ray.h"
#include <cmath>
#include <algorithm>
#include <fstream>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>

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
    // Compatibilidad: seatPos a nivel del piso, asiento estándar de 0.45 m
    sitOnSeatSurface(seatPos + glm::vec3(0.0f, 0.45f, 0.0f), seatYaw, 0.45f);
}

void Avatar::sitOnSeatSurface(const glm::vec3& seatSurface, float facingYawDeg, float seatHeight)
{
    if (isSitting) return;
    preSitPosition = transform.Position;
    preSitYaw = transform.Rotation.y;
    isSitting = true;
    isMoving = false;
    // El clip 'sit' dobla caderas y rodillas pero deja la pelvis a la altura de pie (≈0.92 m): se baja la raíz.
    // Objetivo: articulación de la cadera ~9 cm sobre la superficie (espesor del muslo). Si con eso las suelas
    // atravesaran el piso (piernas largas / asiento bajo) se sube lo justo para apoyarlas: nunca pies dentro del piso.
    constexpr float kHipAboveSeat = 0.09f;
    const SitMetrics m = sitMetrics();
    const float floorY = seatSurface.y - seatHeight;
    float rootY = seatSurface.y + kHipAboveSeat - m.pelvisY;
    // Piernas largas: se reparte el desfase; la suela puede hundirse hasta 3.5 cm (espesor de la suela del zapato)
    rootY = std::max(rootY, floorY - m.soleY - 0.035f);
    const float r = glm::radians(facingYawDeg);
    const glm::vec3 forward(-std::sin(r), 0.0f, -std::cos(r));   // frente del modelo (-Z) girado
    glm::vec3 root = seatSurface - forward * 0.04f;                // cadera sobre el tercio posterior del asiento
    root.y = rootY;
    transform.Position = root;
    transform.Rotation.y = facingYawDeg;
    setAnimationState(AvatarAnimState::Sit, 0.20f);
}

Avatar::SitMetrics Avatar::sitMetrics() const
{
    static std::map<const Model*, SitMetrics> cache;
    auto model = getModelForAvatar(name);
    SitMetrics out;
    if (!model || !model->hasAnimation("sit")) return out;
    auto it = cache.find(model.get());
    if (it != cache.end()) return it->second;
    // Pose 'sit' sin mezcla, en espacio de modelo
    Animator tmp;
    tmp.playAnimation(model->getAnimation("sit"), 0.0f);
    tmp.updateAnimation(0.0f);
    const auto& fin = tmp.getFinalBoneMatrices();
    const auto& bmap = model->getBoneInfoMap();
    auto pel = bmap.find("pelvis");
    if (pel != bmap.end()) out.pelvisY = (fin[pel->second.id] * glm::inverse(pel->second.offset))[3].y;
    float minY = 1e9f;
    for (const auto& mesh : model->meshes)
        for (size_t i = 0; i < mesh.vertices.size(); i += 2)
        {
            const Vertex& v = mesh.vertices[i];
            glm::vec4 p(0.0f);
            float ws = 0.0f;
            for (int k = 0; k < MAX_BONE_INFLUENCE; ++k)
                if (v.BoneIDs[k] >= 0 && v.BoneIDs[k] < static_cast<int>(fin.size()) && v.Weights[k] > 0.0f)
                {
                    p += v.Weights[k] * (fin[v.BoneIDs[k]] * glm::vec4(v.Position, 1.0f));
                    ws += v.Weights[k];
                }
            if (ws > 0.0f) minY = std::min(minY, p.y);
        }
    if (minY < 1e8f) out.soleY = minY;
    cache[model.get()] = out;
    return out;
}

float Avatar::pelvisRestHeight() const
{
    auto model = getModelForAvatar(name);
    if (model)
    {
        const auto& m = model->getBoneInfoMap();
        auto it = m.find("pelvis");
        if (it == m.end()) it = m.find("Pelvis");
        if (it != m.end()) return glm::inverse(it->second.offset)[3].y;
    }
    return 0.92f;
}

float Avatar::yawForDirection(const glm::vec3& dir)
{
    // Los GLB de Personajes_UNT miran hacia -Z en espacio de modelo (medido: mandíbula y dedos de los pies
    // en -Z, tests/test_avatar_pose). Rotation.y = θ lleva -Z a (-sin θ, 0, -cos θ).
    return glm::degrees(std::atan2(-dir.x, -dir.z));
}

bool Avatar::boneWorldPosition(const std::string& bone, glm::vec3& out) const
{
    auto model = getModelForAvatar(name);
    if (!model) return false;
    const auto& m = model->getBoneInfoMap();
    auto it = m.find(bone);
    if (it == m.end()) return false;
    const auto& fin = animator.getFinalBoneMatrices();
    if (it->second.id < 0 || it->second.id >= static_cast<int>(fin.size())) return false;
    const glm::mat4 global = fin[it->second.id] * glm::inverse(it->second.offset);
    out = glm::vec3(transform.getModelMatrix() * global * glm::vec4(0, 0, 0, 1));
    return true;
}

glm::vec3 Avatar::skinnedWorldPosition(const Vertex& v) const
{
    const auto& fin = animator.getFinalBoneMatrices();
    glm::vec4 p(0.0f);
    float wsum = 0.0f;
    for (int i = 0; i < MAX_BONE_INFLUENCE; ++i)
    {
        if (v.BoneIDs[i] < 0 || v.BoneIDs[i] >= static_cast<int>(fin.size()) || v.Weights[i] <= 0.0f) continue;
        p += v.Weights[i] * (fin[v.BoneIDs[i]] * glm::vec4(v.Position, 1.0f));
        wsum += v.Weights[i];
    }
    if (wsum <= 0.0f) p = glm::vec4(v.Position, 1.0f);
    return glm::vec3(transform.getModelMatrix() * glm::vec4(glm::vec3(p), 1.0f));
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
        // El clip de marcha está autorado a ~1.35 m/s (igual que en driveFromAgent). Antes se dividía por 2.5 y
        // con WASD las piernas iban a la mitad de ritmo y patinaban: el integrante parecía lento
        float effectiveSpeed = (dt > 1e-5f) ? (horizDisplacement / dt) : speed;
        animator.setPlaybackSpeed(std::clamp(effectiveSpeed / 1.35f, 0.4f, 2.1f));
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
    animator.setPlaybackSpeed(std::clamp(speed / 1.35f, 0.4f, 2.1f));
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

void Avatar::driveFromAgent(const glm::vec3& position, const glm::vec3& velocity, bool alert, float dt)
{
    isManualControlled = false;
    const float v = glm::length(glm::vec2(velocity.x, velocity.z));
    if (isSitting)
    {
        if (v < 0.05f) { animator.updateAnimation(dt); return; }
        standUp();
    }
    transform.Position = position;
    if (v > 0.08f)
    {
        const float targetAngle = glm::degrees(std::atan2(-velocity.x, -velocity.z));
        float diff = targetAngle - transform.Rotation.y;
        while (diff > 180.0f) diff -= 360.0f;
        while (diff < -180.0f) diff += 360.0f;
        transform.Rotation.y += diff * std::min(1.0f, dt * 10.0f);
        setAnimationState(AvatarAnimState::Walk, 0.15f);
        // El clip de marcha está autorado a ~1.35 m/s: la cadencia sigue a la velocidad real
        animator.setPlaybackSpeed(std::clamp(v / 1.35f, 0.4f, 1.6f));
    }
    else
    {
        setAnimationState(alert ? AvatarAnimState::Alert : AvatarAnimState::Idle, 0.25f);
        animator.setPlaybackSpeed(1.0f);
    }
    animator.updateAnimation(dt);
}

void Avatar::fixSitClip(Model& model)
{
    // El clip 'sit' exportado desde Personajes_UNT rota muslos y canillas con el signo invertido respecto
    // del frente del personaje (el rig se giró 180° al exportar): las rodillas quedaban DETRÁS del cuerpo.
    // Medido en el motor: mandíbula y dedos de los pies en -Z, rodillas del clip en +Z. Se refleja la
    // rotación adelante/atrás de la cadena de la pierna; el pie conserva su orientación global (180° = -180°).
    if (!model.hasAnimation("sit")) return;
    auto sit = model.getAnimation("sit");
    for (const char* b : { "thigh.L", "thigh.R", "shin.L", "shin.R" })
        if (Bone* bone = sit->findBone(b)) bone->mirrorRotationsFrontBack();
}

void Avatar::relaxArms(Model& model)
{
    // Los clips de pie exportados dejan los brazos abiertos ~25° (manos a 0.35-0.39 m del eje): rozan los muros
    // y se ve rígido. Se aducen los brazos para que las manos cuelguen a ~0.26 m (postura relajada). La rotación se
    // define en espacio de modelo alrededor del eje frontal (Z) y se lleva al espacio local del hueso con la pose
    // de enlace del padre (clavícula): r' = P^-1 · Q · P · r.
    if (!model.hasAnimation("idle")) return;
    const auto& bmap = model.getBoneInfoMap();
    auto bindGlobal = [&](const std::string& b) -> glm::mat4 {
        auto it = bmap.find(b);
        return it == bmap.end() ? glm::mat4(1.0f) : glm::inverse(it->second.offset);
    };
    Animator tmp;
    tmp.playAnimation(model.getAnimation("idle"), 0.0f);
    tmp.updateAnimation(0.0f);
    const auto& fin = tmp.getFinalBoneMatrices();
    auto posed = [&](const std::string& b) -> glm::vec3 {
        auto it = bmap.find(b);
        if (it == bmap.end()) return glm::vec3(0.0f);
        return glm::vec3((fin[it->second.id] * glm::inverse(it->second.offset))[3]);
    };
    for (const char* side : { "L", "R" })
    {
        const std::string upper = std::string("upper_arm.") + side, clav = std::string("clavicle.") + side, hand = std::string("hand.") + side;
        if (!bmap.count(upper) || !bmap.count(hand)) continue;
        const glm::vec3 S = posed(upper), H = posed(hand);
        const float drop = S.y - H.y;
        if (drop < 0.2f) continue;
        const float sideSign = H.x >= 0.0f ? 1.0f : -1.0f;
        const float alpha = std::atan2(std::abs(H.x) - std::abs(S.x), drop);
        const float beta = std::atan2(std::max(0.26f - std::abs(S.x), 0.02f), drop);
        const float theta = alpha - beta;                       // > 0: hay que cerrar el brazo
        if (theta <= glm::radians(1.0f)) continue;
        // Girar alrededor de +Z por -θ lleva una mano del lado +X hacia el centro (y viceversa)
        const glm::quat Q = glm::angleAxis(-theta * sideSign, glm::vec3(0, 0, 1));
        const glm::quat P = glm::quat_cast(glm::mat3(bindGlobal(clav)));
        const glm::quat corr = glm::normalize(glm::inverse(P) * Q * P);
        for (const char* clip : { "idle", "walk", "turn", "react" })
        {
            if (!model.hasAnimation(clip)) continue;
            if (Bone* bone = model.getAnimation(clip)->findBone(upper)) bone->premultiplyRotations(corr);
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
        FaceVisemes::rebuild(*newModel);   // las shape keys originales deforman media cabeza
        s_memberModels[memberKey] = newModel;
        fixSitClip(*newModel);
        relaxArms(*newModel);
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
        fixSitClip(*newModel);
        relaxArms(*newModel);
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
    shader.setMat4Array("finalBonesMatrices[0]", boneTransforms.data(),
                        static_cast<int>(std::min<size_t>(boneTransforms.size(), 100)));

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
    shadowShader.setMat4Array("finalBonesMatrices[0]", boneTransforms.data(),
                        static_cast<int>(std::min<size_t>(boneTransforms.size(), 100)));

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
