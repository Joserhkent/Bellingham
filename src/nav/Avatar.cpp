#include "Avatar.h"
#include "../anim/FaceVisemes.h"
#include "../core/Entity.h"
#include "../core/Ray.h"
#include <cmath>
#include <algorithm>
#include <fstream>
#include <nlohmann/json.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <unordered_map>

namespace
{
    // Pose global (espacio de modelo) de un hueso según las matrices finales del Animator
    glm::mat4 boneGlobal(const Model& model, const Animator& a, const std::string& bone)
    {
        const auto& bmap = model.getBoneInfoMap();
        const auto it = bmap.find(bone);
        if (it == bmap.end()) return glm::mat4(1.0f);
        return a.getFinalBoneMatrices()[it->second.id] * glm::inverse(it->second.offset);
    }
    glm::vec3 bonePos(const Model& model, const Animator& a, const std::string& bone) { return glm::vec3(boneGlobal(model, a, bone)[3]); }
    glm::quat rotationOf(const glm::mat4& m)
    {
        return glm::normalize(glm::quat_cast(glm::mat3(glm::normalize(glm::vec3(m[0])), glm::normalize(glm::vec3(m[1])), glm::normalize(glm::vec3(m[2])))));
    }
    // Rotación Q expresada en espacio de modelo llevada al espacio del padre (para premultiplicar la local)
    glm::quat toParentSpace(const glm::quat& Q, const glm::quat& parentGlobal) { return glm::normalize(glm::inverse(parentGlobal) * Q * parentGlobal); }

    // IK analítica de dos huesos (ley de cosenos), el mismo planteamiento que IKTwoBoneJob de ozz-animation y
    // "Simple Two Joint IK" de D. Holden: devuelve dónde debe quedar la articulación media (rodilla/codo) para que
    // la cadena A -(l1)- B -(l2)- C alcance T, doblando hacia 'pole'. Si T está fuera de alcance, estira la cadena.
    glm::vec3 solveMidJoint(const glm::vec3& A, const glm::vec3& T, float l1, float l2, const glm::vec3& pole)
    {
        glm::vec3 AT = T - A;
        const float len = glm::length(AT);
        const glm::vec3 u = len > 1e-5f ? AT / len : glm::vec3(0, -1, 0);
        const float d = glm::clamp(len, std::abs(l1 - l2) + 1e-3f, l1 + l2 - 1e-3f);
        const float a = (l1 * l1 - l2 * l2 + d * d) / (2.0f * d);
        const float h = std::sqrt(std::max(l1 * l1 - a * a, 0.0f));
        glm::vec3 p = pole - u * glm::dot(pole, u);
        if (glm::length(p) < 1e-4f) p = glm::abs(u.y) < 0.9f ? glm::cross(u, glm::vec3(0, 1, 0)) : glm::cross(u, glm::vec3(1, 0, 0));
        return A + u * a + glm::normalize(p) * h;
    }
    glm::quat rotationBetween(const glm::vec3& from, const glm::vec3& to)
    {
        if (glm::length(from) < 1e-5f || glm::length(to) < 1e-5f) return glm::quat(1, 0, 0, 0);
        return glm::rotation(glm::normalize(from), glm::normalize(to));
    }
    // Vértice deformado en espacio de modelo (misma matemática que model.vert)
    glm::vec3 skinModelSpace(const Vertex& v, const std::vector<glm::mat4>& fin, int* dominant = nullptr)
    {
        glm::vec4 p(0.0f);
        float ws = 0.0f, best = 0.0f;
        for (int k = 0; k < MAX_BONE_INFLUENCE; ++k)
            if (v.BoneIDs[k] >= 0 && v.BoneIDs[k] < static_cast<int>(fin.size()) && v.Weights[k] > 0.0f)
            {
                p += v.Weights[k] * (fin[v.BoneIDs[k]] * glm::vec4(v.Position, 1.0f));
                ws += v.Weights[k];
                if (dominant && v.Weights[k] > best) { best = v.Weights[k]; *dominant = v.BoneIDs[k]; }
            }
        return ws > 0.0f ? glm::vec3(p) / ws : v.Position;
    }
}

std::map<std::string, std::shared_ptr<Model>> Avatar::s_memberModels;
std::map<std::string, Avatar::ClipInfo> Avatar::s_clipInfo;

std::string Avatar::memberKeyFor(const std::string& name)
{
    if (name.find("Jean") != std::string::npos || name.find("jean") != std::string::npos) return "jean";
    if (name.find("Joaquin") != std::string::npos || name.find("joaquin") != std::string::npos) return "joaquin";
    if (name.find("Alex") != std::string::npos || name.find("alex") != std::string::npos) return "alex";
    if (name.find("Arnold") != std::string::npos || name.find("arnold") != std::string::npos) return "arnold";
    return "joserh";
}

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
        case AvatarAnimState::Gesture:
        {
            const char* clip = gesture == AvatarGesture::Wave ? "wave" : gesture == AvatarGesture::Talk ? "talk" : "open_door";
            if (model && model->hasAnimation(clip)) animator.playAnimation(model->getAnimation(clip), blendDuration);
            break;
        }
        case AvatarAnimState::StairsUp:
        case AvatarAnimState::StairsDown:
            if (model && model->hasAnimation("walk"))
                animator.playAnimation(model->getAnimation("walk"), blendDuration);
            else
                animator.playAnimation(s_walkAnim, blendDuration);
            break;
        case AvatarAnimState::Run:
            if (model && model->hasAnimation("run"))
                animator.playAnimation(model->getAnimation("run"), blendDuration);
            else if (model && model->hasAnimation("walk"))
                animator.playAnimation(model->getAnimation("walk"), blendDuration);
            else
                animator.playAnimation(s_walkAnim, blendDuration);
            break;
    }
}

const Avatar::ClipInfo& Avatar::clipInfo() const
{
    static const ClipInfo kDefault;
    getModelForAvatar(name);   // carga el modelo y su manifiesto si aún no estaban
    auto it = s_clipInfo.find(memberKeyFor(name));
    return it == s_clipInfo.end() ? kDefault : it->second;
}

void Avatar::setGait(float v, float blendDuration, float vy)
{
    (void)vy;
    // Por encima de ~2.2 m/s una persona ya no camina (transición marcha-carrera, Hreljac 1993).
    // Histéresis de 0.3 m/s para no alternar entre ambos clips cerca del umbral.
    const ClipInfo& info = clipInfo();
    const bool canRun = info.runSpeed > 0.0f;
    const bool running = canRun && (v > 2.2f || (animState == AvatarAnimState::Run && v > 1.9f));
    setAnimationState(running ? AvatarAnimState::Run : AvatarAnimState::Walk, blendDuration);
    // La cadencia sigue a la velocidad real para que los pies no patinen
    const float natural = running ? info.runSpeed : info.walkSpeed;
    animator.setPlaybackSpeed(std::clamp(v / std::max(natural, 0.1f), 0.4f, 2.1f));
}

void Avatar::sitOnSeat(const glm::vec3& seatPos, float seatYaw)
{
    // Compatibilidad: seatPos a nivel del piso, asiento estándar de 0.45 m
    sitOnSeatSurface(seatPos + glm::vec3(0.0f, 0.45f, 0.0f), seatYaw, 0.45f);
}

void Avatar::sitOnSeatSurface(const glm::vec3& seatSurface, float facingYawDeg, float seatHeight, float lateralFreedom)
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
    // Con el apoyo medido, glúteos y muslos quedan sobre la superficie (5 mm de compresión); si no, la estimación fija
    float rootY = m.hasContact ? seatSurface.y - 0.005f - m.contactY : seatSurface.y + kHipAboveSeat - m.pelvisY;
    // Piernas largas: se reparte el desfase; la suela puede hundirse hasta 3.5 cm (espesor de la suela del zapato)
    rootY = std::max(rootY, floorY - m.soleY - 0.035f);
    const float r = glm::radians(facingYawDeg);
    const glm::vec3 forward(-std::sin(r), 0.0f, -std::cos(r));   // frente del modelo (-Z) girado
    const glm::vec3 right(-forward.z, 0.0f, forward.x);
    // Dónde está respecto del asiento: adelante (df) y a lo largo (dl)
    const glm::vec3 rel(transform.Position.x - seatSurface.x, 0.0f, transform.Position.z - seatSurface.z);
    const float df = glm::dot(rel, forward), dl = glm::dot(rel, right);
    const float dlSeat = glm::clamp(dl, -lateralFreedom, lateralFreedom);   // en una banca se sienta donde está
    glm::vec3 root = seatSurface + right * dlSeat - forward * 0.04f;     // cadera sobre el tercio posterior del asiento
    root.y = rootY;
    // De pie delante del asiento: si ya está en una posición cómoda (25-55 cm delante, alineado) se queda ahí;
    // si no, se mueve lo mínimo para entrar en esa franja (nada de "imán" hacia un punto fijo)
    sitSeated = root;
    const float dfStand = glm::clamp(df, 0.28f, 0.55f);
    const float dlStand = glm::clamp(dl, dlSeat - 0.08f, dlSeat + 0.08f);
    sitStand = seatSurface + forward * dfStand + right * dlStand;
    sitStand.y = floorY;   // de pie sobre el piso del asiento
    sitFrom = transform.Position;
    sitVia.clear();
    sitYawFrom = transform.Rotation.y;
    sitYawTo = facingYawDeg;
    {
        // Duración del acercamiento: lo que tarde en caminar hasta el asiento o en girar (~320°/s), lo mayor
        float turn = facingYawDeg - sitYawFrom;
        while (turn > 180.0f) turn -= 360.0f;
        while (turn < -180.0f) turn += 360.0f;
        const float dist = glm::distance(glm::vec2(sitFrom.x, sitFrom.z), glm::vec2(sitStand.x, sitStand.z));
        // Ya en posición y de espaldas al asiento: se sienta casi de inmediato
        sitApproachDur = glm::clamp(std::max(dist / 1.0f, std::abs(turn) / 300.0f), 0.10f, 1.4f);
    }
    clipFeetWorld("sit", sitSeated, facingYawDeg, sitFeetSeated);
    // Piernas cortas en un asiento de 47 cm: con los glúteos apoyados las suelas pueden quedar en el aire (con la
    // pose 'Sitting Idle' de captura, hasta 7.8 cm en el integrante más bajo). Se bajan los pies con la IK hasta
    // apoyarlos, como mucho 6 cm: más que eso inclinaría el muslo contra el borde del asiento.
    sitFootDrop = std::clamp(rootY + m.soleY - floorY - 0.005f, 0.0f, 0.06f);
    for (int i = 0; i < 2; ++i) sitFeetSeated[i].y -= sitFootDrop;
    boneWorldPosition("foot.L", stepPlant[0]);
    boneWorldPosition("foot.R", stepPlant[1]);
    stepT[0] = stepT[1] = -1.0f;
    clipHands("idle", handsStand);
    clipHands("sit", handsSeated);
    sitPhase = SitPhase::Approach;
    sitTimer = 0.0f;
}

float Avatar::sitPathLength() const
{
    float L = 0.0f;
    glm::vec3 prev = sitFrom;
    for (const auto& v : sitVia) { L += glm::distance(glm::vec2(prev.x, prev.z), glm::vec2(v.x, v.z)); prev = v; }
    return L + glm::distance(glm::vec2(prev.x, prev.z), glm::vec2(sitStand.x, sitStand.z));
}

glm::vec3 Avatar::sitPathPoint(float s, glm::vec3* dir) const
{
    glm::vec3 prev = sitFrom;
    auto segment = [&](const glm::vec3& b, glm::vec3& out) {
        const float L = glm::distance(glm::vec2(prev.x, prev.z), glm::vec2(b.x, b.z));
        if (s <= L || L < 1e-5f)
        {
            const float u = L > 1e-5f ? s / L : 1.0f;
            out = glm::mix(prev, b, glm::clamp(u, 0.0f, 1.0f));
            if (dir) *dir = b - prev;
            return true;
        }
        s -= L;
        prev = b;
        return false;
    };
    glm::vec3 out(0.0f);
    for (const auto& v : sitVia) if (segment(v, out)) return out;
    if (segment(sitStand, out)) return out;
    if (dir) *dir = sitStand - prev;
    return sitStand;
}

void Avatar::setSitApproach(const glm::vec3& stand, const std::vector<glm::vec3>& via)
{
    if (sitPhase != SitPhase::Approach) return;
    sitStand = glm::vec3(stand.x, sitStand.y, stand.z);
    sitVia = via;
    for (auto& v : sitVia) v.y = sitStand.y;
    float turn = sitYawTo - sitYawFrom;
    while (turn > 180.0f) turn -= 360.0f;
    while (turn < -180.0f) turn += 360.0f;
    sitApproachDur = glm::clamp(std::max(sitPathLength() / 1.0f, std::abs(turn) / 300.0f), 0.10f, 3.0f);
    sitTimer = 0.0f;
}

void Avatar::updateProceduralSteps(float dt)
{
    constexpr float kStepDur = 0.20f, kStepLift = 0.07f, kStepTrigger = 0.09f;
    glm::vec3 desired[2];
    clipFeetWorld("idle", transform.Position, transform.Rotation.y, desired);
    // Da el paso el pie más alejado de su lugar, y solo si el otro está apoyado
    if (stepT[0] < 0.0f && stepT[1] < 0.0f)
    {
        const float e0 = glm::distance(stepPlant[0], desired[0]), e1 = glm::distance(stepPlant[1], desired[1]);
        const int i = e0 >= e1 ? 0 : 1;
        if (std::max(e0, e1) > kStepTrigger) { stepT[i] = 0.0f; stepFrom[i] = stepPlant[i]; }
    }
    glm::vec3 cur[2];
    for (int i = 0; i < 2; ++i)
    {
        if (stepT[i] >= 0.0f)
        {
            stepT[i] = std::min(1.0f, stepT[i] + dt / kStepDur);
            const float s = stepT[i] * stepT[i] * (3.0f - 2.0f * stepT[i]);
            cur[i] = glm::mix(stepFrom[i], desired[i], s);
            cur[i].y += kStepLift * std::sin(glm::pi<float>() * stepT[i]);
            if (stepT[i] >= 1.0f) { stepPlant[i] = desired[i]; stepT[i] = -1.0f; }
        }
        else cur[i] = stepPlant[i];
    }
    const glm::mat4 inv = glm::inverse(transform.getModelMatrix());
    glm::vec3 feet[2] = { glm::vec3(inv * glm::vec4(cur[0], 1.0f)), glm::vec3(inv * glm::vec4(cur[1], 1.0f)) };
    solveLegs(glm::vec3(0.0f), 0.0f, feet);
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
    // Apoyo en el asiento: vértices de pelvis y muslos entre 10 cm detrás de la cadera y 30 cm delante (la parte
    // del cuerpo que queda sobre un asiento de ~40 cm de fondo; frente = -Z)
    {
        const int ids[] = { pel != bmap.end() ? pel->second.id : -100,
                            bmap.count("thigh.L") ? bmap.at("thigh.L").id : -100, bmap.count("thigh.R") ? bmap.at("thigh.R").id : -100 };
        const float pz = pel != bmap.end() ? (fin[pel->second.id] * glm::inverse(pel->second.offset))[3].z : 0.0f;
        float contact = 1e9f;
        for (const auto& mesh : model->meshes)
            for (const auto& v : mesh.vertices)
            {
                int dom = -1;
                const glm::vec3 q = skinModelSpace(v, fin, &dom);
                if (dom != ids[0] && dom != ids[1] && dom != ids[2]) continue;
                if (q.z > pz + 0.10f || q.z < pz - 0.30f) continue;
                contact = std::min(contact, q.y);
            }
        if (contact < 1e8f) { out.contactY = contact; out.hasContact = true; }
    }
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
    if (sitPhase == SitPhase::Approach)
    {
        // Aún no se había sentado: queda de pie donde está
        sitPhase = SitPhase::None;
        setAnimationState(AvatarAnimState::Idle, 0.20f);
        return;
    }
    // Se incorpora hacia el punto delante del asiento (sin teletransportar a donde estaba antes)
    sitSeated = transform.Position;
    clipFeetWorld("sit", sitSeated, transform.Rotation.y, sitFeetSeated);
    for (int i = 0; i < 2; ++i) sitFeetSeated[i].y -= sitFootDrop;   // los mismos pies apoyados al sentarse
    clipFeetWorld("idle", sitStand, transform.Rotation.y, sitFeetStand);
    sitYawTo = transform.Rotation.y;
    clipHands("idle", handsStand);
    clipHands("sit", handsSeated);
    sitPhase = SitPhase::Up;
    sitTimer = 0.0f;
    setAnimationState(AvatarAnimState::Idle, 0.75f);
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

    if (sitPhase == SitPhase::Up || (sitPhase != SitPhase::None && !isSitting))
    {
        tickSit(dt);   // levantándose: termina el gesto antes de caminar
        return;
    }
    if (isSitting)
    {
        if (glm::length(glm::vec2(intendedDir.x, intendedDir.z)) > 0.001f)
        {
            standUp();
            tickSit(dt);   // se incorpora antes de caminar
            return;
        }
        else
        {
            tickSit(dt);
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

        // Cadencia según el desplazamiento físico real (con WASD las piernas no deben patinar)
        float effectiveSpeed = (dt > 1e-5f) ? (horizDisplacement / dt) : speed;
        const float vyManual = (dt > 1e-5f) ? resolvedDisplacement.y / dt : 0.0f;
        if (effectiveSpeed < 0.15f)
        {
            // Bloqueado por un muro u obstáculo: gira hacia donde se empuja pero no camina en el sitio
            // (antes seguía el clip de marcha al mínimo de cadencia y braceaba contra la pared)
            setAnimationState(AvatarAnimState::Idle, 0.20f);
            animator.setPlaybackSpeed(1.0f);
        }
        else
        {
            setGait(effectiveSpeed, 0.15f, vyManual);
        }
    }
    else
    {
        setAnimationState(gestureClip ? AvatarAnimState::Gesture : AvatarAnimState::Idle, 0.20f);
        animator.setPlaybackSpeed(1.0f);
    }

    animator.updateAnimation(dt);
    applyCrouchPose(dt);
    if (crouchWeight <= 0.0f) tickGesture(dt, horizIntended > 0.001f);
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

    setGait(speed, 0.15f);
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
        if (v < 0.05f) { tickSit(dt); return; }
        standUp();
    }
    if (sitPhase != SitPhase::None) { tickSit(dt); return; }
    transform.Position = position;
    // Filtro de primer orden (tau ~0.25 s) sobre la velocidad horizontal y histéresis 0.06 / 0.20 m/s
    const float k = std::min(1.0f, dt / 0.25f);
    driveVel += (glm::vec3(velocity.x, 0.0f, velocity.z) - driveVel) * k;
    driveVy += (velocity.y - driveVy) * k;
    const float vs = glm::length(driveVel);
    driveWalking = driveWalking ? vs > 0.06f : vs > 0.20f;
    // Alarma: antes se reproducía "Looking Around" de Mixamo (6.5 s caminando en círculo); con el agente quieto los
    // pies patinaban y al arrancar se cortaba a la mitad. Ahora: postura de reposo + la cabeza y el pecho buscan el
    // origen de la alarma (giro procedural suave, se desvanece al caminar).
    const bool alerta = alert && !driveWalking;
    if (alerta) alertClock = alertClock < 0.0f ? 0.0f : alertClock + dt;
    else if (alertClock >= 0.0f) alertClock = -1.0f;
    if (alertClock >= 0.0f)
    {
        const float t = alertClock;
        const float entra = std::min(1.0f, t / 0.4f);   // sobresalto breve y luego mirada a los lados
        const float yaw = entra * glm::radians(38.0f) * std::sin(t * 2.2f + 0.6f) * (0.6f + 0.4f * std::cos(t * 0.7f));
        const float pitch = entra * glm::radians(-6.0f) * (1.0f - std::min(1.0f, t / 1.2f));   // levanta la cabeza al oír
        animator.extraRotation["head"] = glm::angleAxis(yaw * 0.6f, glm::vec3(0, 1, 0)) * glm::angleAxis(pitch, glm::vec3(1, 0, 0));
        animator.extraRotation["neck"] = glm::angleAxis(yaw * 0.25f, glm::vec3(0, 1, 0));
        animator.extraRotation["chest"] = glm::angleAxis(yaw * 0.15f, glm::vec3(0, 1, 0));
    }
    else
    {
        animator.extraRotation.erase("head");
        animator.extraRotation.erase("neck");
        animator.extraRotation.erase("chest");
    }
    if (driveWalking)
    {
        const float targetAngle = glm::degrees(std::atan2(-driveVel.x, -driveVel.z));
        float diff = targetAngle - transform.Rotation.y;
        while (diff > 180.0f) diff -= 360.0f;
        while (diff < -180.0f) diff += 360.0f;
        transform.Rotation.y += diff * std::min(1.0f, dt * 6.0f);
        setGait(std::max(vs, 0.3f), 0.25f, driveVy);
    }
    else
    {
        setAnimationState(gestureClip ? AvatarAnimState::Gesture : AvatarAnimState::Idle, 0.35f);
        animator.setPlaybackSpeed(1.0f);
    }
    animator.updateAnimation(dt);
    if (crouchWeight > 0.0f) { crouchTarget = 0.0f; applyCrouchPose(dt); }   // vuelve al modo automatico: se incorpora
    tickGesture(dt, driveWalking);
}

void Avatar::solveLegs(const glm::vec3& offset, float leanRad, const glm::vec3* footTargets)
{
    auto model = getModelForAvatar(name);
    animator.clearPoseAdjustments();
    animator.reevaluate();   // pose limpia del clip en este instante
    if (!model) return;
    const auto& bmap = model->getBoneInfoMap();
    for (const char* b : { "pelvis", "spine", "chest", "thigh.L", "shin.L", "foot.L", "thigh.R", "shin.R", "foot.R" })
        if (!bmap.count(b)) return;
    const glm::quat pelvisRot = rotationOf(boneGlobal(*model, animator, "pelvis"));
    // Inclinación del torso repartida entre columna (60 %) y pecho (40 %): sin un quiebre único en la cintura
    if (std::abs(leanRad) > 1e-4f)
    {
        const glm::quat l1 = glm::angleAxis(-leanRad * 0.6f, glm::vec3(1, 0, 0));   // frente = -Z
        const glm::quat l2 = glm::angleAxis(-leanRad * 0.4f, glm::vec3(1, 0, 0));
        animator.extraRotation["spine"] = toParentSpace(l1, pelvisRot);
        const glm::quat spineNew = glm::normalize(l1 * rotationOf(boneGlobal(*model, animator, "spine")));
        animator.extraRotation["chest"] = toParentSpace(l2, spineNew);
    }
    int k = 0;
    for (const char* side : { "L", "R" })
    {
        const std::string s(side), thigh = "thigh." + s, shin = "shin." + s, foot = "foot." + s;
        const glm::vec3 A = bonePos(*model, animator, thigh), B = bonePos(*model, animator, shin), C = bonePos(*model, animator, foot);
        const float l1 = glm::distance(A, B), l2 = glm::distance(B, C);
        const glm::vec3 A2 = A + offset, B2 = B + offset, C2 = C + offset;
        const glm::vec3 target = footTargets ? footTargets[k] : C;   // sin objetivo: el pie queda donde lo pone el clip
        ++k;
        const float outward = A.x >= 0.0f ? 1.0f : -1.0f;
        const glm::vec3 knee = solveMidJoint(A2, target, l1, l2, glm::vec3(outward * 0.25f, 0.0f, -1.0f));   // rodilla al frente
        const glm::quat thighRot = rotationOf(boneGlobal(*model, animator, thigh));
        const glm::quat shinRot = rotationOf(boneGlobal(*model, animator, shin));
        const glm::quat Q1 = rotationBetween(B2 - A2, knee - A2);
        animator.extraRotation[thigh] = toParentSpace(Q1, pelvisRot);
        const glm::quat thighNew = glm::normalize(Q1 * thighRot);
        const glm::quat Q2 = rotationBetween(Q1 * (C2 - B2), target - knee);
        animator.extraRotation[shin] = toParentSpace(Q2, thighNew);
        const glm::quat shinNew = glm::normalize(Q2 * Q1 * shinRot);
        animator.extraRotation[foot] = toParentSpace(glm::inverse(glm::normalize(Q2 * Q1)), shinNew);   // pie plano
    }
    if (glm::length(offset) > 1e-5f) { animator.offsetBone = "pelvis"; animator.offset = offset; }
    animator.reevaluate();
}

void Avatar::clipHands(const char* clip, glm::vec3 out[2]) const
{
    auto model = getModelForAvatar(name);
    out[0] = out[1] = glm::vec3(0.0f);
    if (!model || !model->hasAnimation(clip)) return;
    Animator a;
    a.playAnimation(model->getAnimation(clip), 0.0f);
    a.updateAnimation(0.0f);
    out[0] = bonePos(*model, a, "hand.L");
    out[1] = bonePos(*model, a, "hand.R");
}

glm::vec3 Avatar::handPath(int i, float s, bool sittingDown) const
{
    // La mano rodea el muslo: va por fuera (al costado, donde cuelga de pie) mientras el muslo gira, y solo entra
    // sobre él al final (al sentarse) o sale primero hacia afuera (al levantarse). Un poco hacia arriba a mitad
    // del gesto para no rozar la cadera. Espacio de modelo: x lateral, y arriba, z atrás.
    auto smooth = [](float x) { x = glm::clamp(x, 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); };
    const glm::vec3 A = handsStand[i], B = handsSeated[i];
    const float out = A.x >= 0.0f ? 1.0f : -1.0f;
    const float lateralOut = std::max(std::abs(A.x), std::abs(B.x)) + 0.06f;   // por fuera del muslo
    glm::vec3 p;
    const float e = smooth(s);
    if (sittingDown)
    {
        const float wide = smooth(s / 0.25f) * (1.0f - smooth((s - 0.70f) / 0.30f));   // sale, baja por fuera, entra
        p = glm::mix(A, B, e);
        p.x = glm::mix(p.x, out * lateralOut, wide);
    }
    else
    {
        const float wide = smooth(s / 0.30f) * (1.0f - smooth((s - 0.65f) / 0.35f));
        p = glm::mix(B, A, e);
        p.x = glm::mix(p.x, out * lateralOut, wide);
    }
    p.y += 0.05f * std::sin(glm::pi<float>() * s);
    return p;
}

void Avatar::solveArms(const glm::vec3* hands)
{
    if (!hands) return;
    solveArm(0, hands[0]);
    solveArm(1, hands[1]);
}

void Avatar::solveArm(int sideIndex, const glm::vec3& target)
{
    auto model = getModelForAvatar(name);
    if (!model) return;
    const auto& bmap = model->getBoneInfoMap();
    {
        const std::string s(sideIndex == 0 ? "L" : "R"), upper = "upper_arm." + s, fore = "forearm." + s, hand = "hand." + s, clav = "clavicle." + s;
        if (!bmap.count(upper) || !bmap.count(fore) || !bmap.count(hand) || !bmap.count(clav)) return;
        const glm::vec3 S = bonePos(*model, animator, upper), E = bonePos(*model, animator, fore), H = bonePos(*model, animator, hand);
        const float lu = glm::distance(S, E), lf = glm::distance(E, H);
        const float outward = S.x >= 0.0f ? 1.0f : -1.0f;
        const glm::vec3 elbow = solveMidJoint(S, target, lu, lf, glm::vec3(outward * 0.6f, -0.2f, 1.0f));   // codo atrás y afuera
        animator.extraRotation[upper] = toParentSpace(rotationBetween(E - S, elbow - S), rotationOf(boneGlobal(*model, animator, clav)));
        animator.reevaluate();
        const glm::vec3 E2 = bonePos(*model, animator, fore), H2 = bonePos(*model, animator, hand);
        animator.extraRotation[fore] = toParentSpace(rotationBetween(H2 - E2, target - E2), rotationOf(boneGlobal(*model, animator, upper)));
        animator.reevaluate();
    }
}

void Avatar::playGesture(AvatarGesture g, float seconds)
{
    if (isSitting || sitPhase != SitPhase::None) return;
    if (g == gesture && gestureT < gestureDur) return;   // ya en curso
    gesture = g;
    gestureT = 0.0f;
    const char* clip = g == AvatarGesture::Wave ? "wave" : g == AvatarGesture::Talk ? "talk" : "open_door";
    auto model = getModelForAvatar(name);
    gestureClip = g != AvatarGesture::None && model && model->hasAnimation(clip);
    float porDefecto = g == AvatarGesture::Wave ? 1.8f : g == AvatarGesture::Talk ? 2.6f : 1.1f;
    if (gestureClip)
    {
        const auto a = model->getAnimation(clip);
        if (a->getTicksPerSecond() > 0.0f) porDefecto = a->getDuration() / a->getTicksPerSecond();
    }
    gestureDur = seconds > 0.0f ? seconds : porDefecto;
}

void Avatar::tickGesture(float dt, bool walking)
{
    // Girar hacia el interlocutor (solo quieto)
    if (faceTargetTime > 0.0f)
    {
        faceTargetTime -= dt;
        const glm::vec3 d = faceTarget - transform.Position;
        if (!walking && glm::length(glm::vec2(d.x, d.z)) > 0.2f)
        {
            float diff = glm::degrees(std::atan2(-d.x, -d.z)) - transform.Rotation.y;
            while (diff > 180.0f) diff -= 360.0f;
            while (diff < -180.0f) diff += 360.0f;
            transform.Rotation.y += diff * std::min(1.0f, dt * 5.0f);
        }
    }
    auto model = getModelForAvatar(name);
    if (armsAdjusted)
    {
        for (const char* b : { "upper_arm.L", "forearm.L", "upper_arm.R", "forearm.R" }) animator.extraRotation.erase(b);
        armsAdjusted = false;
        animator.reevaluate();
    }
    if (gesture == AvatarGesture::None || !model) return;
    gestureT += dt;
    if (gestureT >= gestureDur || (gestureClip && walking) || isSitting)
    {
        gesture = AvatarGesture::None;
        gestureClip = false;
        return;
    }
    if (gestureClip) return;   // lo hace el clip de Mixamo (setAnimationState(Gesture) en el reposo)
    if (walking && gesture == AvatarGesture::Talk) return;   // las manos al hablar, solo quieto (saludar y abrir: también caminando)

    // Procedural: la mano va hacia un punto relativo al hombro (espacio de modelo: frente -Z, arriba +Y)
    const float t = gestureT;
    const float w = glm::smoothstep(0.0f, 0.35f, t) * (1.0f - glm::smoothstep(gestureDur - 0.35f, gestureDur, t));
    for (int side : { 1, 0 })
    {
        if (side == 0 && gesture != AvatarGesture::Talk) continue;
        const std::string s(side == 0 ? "L" : "R");
        const glm::vec3 S = bonePos(*model, animator, "upper_arm." + s);
        const glm::vec3 H0 = bonePos(*model, animator, "hand." + s);
        const float out = S.x >= 0.0f ? 1.0f : -1.0f;
        glm::vec3 objetivo;
        if (gesture == AvatarGesture::Wave)
            objetivo = S + glm::vec3(out * (0.24f + 0.07f * std::sin(t * 9.0f)), 0.32f, -0.10f);   // mano en alto, vaivén
        else if (gesture == AvatarGesture::OpenDoor)
            objetivo = S + glm::vec3(out * 0.04f, -0.14f, -0.52f);   // empuja la hoja a la altura del pecho
        else
            // manos al hablar: codos doblados junto al cuerpo, manos delante de la cintura que acompañan la frase
            objetivo = S + glm::vec3(out * (0.03f + 0.04f * std::sin(t * 3.1f + side * 2.3f)),
                                     -0.30f + 0.05f * std::sin(t * 4.3f + side * 1.7f), -0.30f);
        solveArm(side, glm::mix(H0, objetivo, w));
    }
    armsAdjusted = true;
}

void Avatar::applyCrouchPose(float dt)
{
    if (isSitting || sitPhase != SitPhase::None) crouchTarget = 0.0f;
    crouchWeight += (crouchTarget - crouchWeight) * std::min(1.0f, dt * 9.0f);
    if (crouchTarget == 0.0f && crouchWeight < 0.01f) crouchWeight = 0.0f;
    const bool hadAdjust = !animator.extraRotation.empty() || !animator.offsetBone.empty();
    if (crouchWeight <= 0.0f || isSitting || sitPhase != SitPhase::None)
    {
        if (hadAdjust && sitPhase == SitPhase::None) { animator.clearPoseAdjustments(); animator.reevaluate(); }
        return;
    }
    // Media sentadilla (como el "crouch" de los juegos en tercera persona): rodillas ~80°, no cuclillas profundas,
    // para que el skinning lineal no aplaste rodilla y cadera
    const float w = crouchWeight;
    solveLegs(glm::vec3(0.0f, -0.30f * w, 0.06f * w), glm::radians(20.0f) * w, nullptr);
}

glm::vec3 Avatar::clipFeetWorld(const char* clip, const glm::vec3& rootPos, float yawDeg, glm::vec3 out[2]) const
{
    auto model = getModelForAvatar(name);
    Transform t = transform;
    t.Position = rootPos;
    t.Rotation.y = yawDeg;
    const glm::mat4 M = t.getModelMatrix();
    if (!model || !model->hasAnimation(clip)) { out[0] = out[1] = rootPos; return rootPos; }
    Animator a;
    a.playAnimation(model->getAnimation(clip), 0.0f);
    a.updateAnimation(0.0f);
    out[0] = glm::vec3(M * glm::vec4(bonePos(*model, a, "foot.L"), 1.0f));
    out[1] = glm::vec3(M * glm::vec4(bonePos(*model, a, "foot.R"), 1.0f));
    return rootPos;
}

void Avatar::tickSit(float dt)
{
    // Tiempos de una persona real (no de un robot): sentarse ~0.6 s, levantarse ~0.75 s
    // Entrando de costado a una carpeta el cuerpo se desplaza más hasta el asiento: algo más de tiempo
    const float slide = glm::distance(glm::vec2(sitStand.x, sitStand.z), glm::vec2(sitSeated.x, sitSeated.z));
    const float extra = 0.7f * std::max(0.0f, slide - 0.45f);
    const float kDownDur = 0.60f + extra, kUpDur = 0.75f + extra;
    auto smooth = [](float x) { x = glm::clamp(x, 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); };
    auto angleDiff = [](float from, float to) {
        float d = to - from;
        while (d > 180.0f) d -= 360.0f;
        while (d < -180.0f) d += 360.0f;
        return d;
    };
    sitTimer += dt;
    crouchWeight = 0.0f;
    switch (sitPhase)
    {
    case SitPhase::Approach:
    {
        const float t = glm::clamp(sitTimer / sitApproachDur, 0.0f, 1.0f);
        const float dist = sitPathLength();
        glm::vec3 segDir(0.0f);
        const glm::vec3 p = sitPathPoint(smooth(t) * dist, &segDir);
        transform.Position = glm::vec3(p.x, glm::mix(sitFrom.y, sitStand.y, smooth(t)), p.z);
        // Lejos: camina mirando hacia donde va (cada tramo del rodeo) y gira al llegar. Cerca: gira dando pasitos
        if (dist > 0.8f)
        {
            const float travel = glm::length(glm::vec2(segDir.x, segDir.z)) > 1e-4f ? yawForDirection(segDir) : sitYawFrom;
            // Gira progresivamente: hacia el tramo que recorre y, al final, hacia el asiento (sin saltos en los desvíos)
            const float target = t < 0.6f ? travel : sitYawTo;
            transform.Rotation.y += angleDiff(transform.Rotation.y, target) * std::min(1.0f, dt * (t < 0.6f ? 9.0f : 7.0f));
        }
        else transform.Rotation.y = sitYawFrom + angleDiff(sitYawFrom, sitYawTo) * smooth(t);
        const bool walking = dist > 0.8f && t < 0.6f;
        if (walking)
        {
            setAnimationState(AvatarAnimState::Walk, 0.15f);
            animator.setPlaybackSpeed(std::clamp(dist / sitApproachDur / clipInfo().walkSpeed, 0.5f, 1.4f));
        }
        else
        {
            setAnimationState(AvatarAnimState::Idle, 0.20f);
            animator.setPlaybackSpeed(1.0f);
        }
        animator.clearPoseAdjustments();
        animator.updateAnimation(dt);
        if (walking)
        {
            boneWorldPosition("foot.L", stepPlant[0]);   // al dejar de caminar, los pies se plantan donde quedaron
            boneWorldPosition("foot.R", stepPlant[1]);
            stepT[0] = stepT[1] = -1.0f;
        }
        else updateProceduralSteps(dt);   // gira y se acomoda dando pasitos (pies plantados)
        // Empieza a bajar cuando el giro va por el final (las fases se solapan, como al sentarse de verdad)
        if (t >= 0.88f)
        {
            sitPhase = SitPhase::Down;
            sitTimer = 0.0f;
            sitDownFrom = transform.Position;
            sitYawDown = transform.Rotation.y;
            boneWorldPosition("foot.L", sitFeetStand[0]);   // pies donde están ahora: sin saltos
            boneWorldPosition("foot.R", sitFeetStand[1]);
            clipFeetWorld("idle", sitStand, sitYawTo, sitFeetClean);   // postura de pie limpia delante del asiento
            animator.setPlaybackSpeed(1.0f);
            setAnimationState(AvatarAnimState::Sit, kDownDur);
        }
        return;
    }
    case SitPhase::Down:
    case SitPhase::Up:
    {
        const bool down = sitPhase == SitPhase::Down;
        const float t = glm::clamp(sitTimer / (down ? kDownDur : kUpDur), 0.0f, 1.0f);
        float eh, ev, lean;
        if (down)
        {
            // Termina de girar, la cadera va atrás y baja; frena al apoyar (sin "aterrizar" de golpe)
            transform.Rotation.y = sitYawDown + angleDiff(sitYawDown, sitYawTo) * smooth(t / 0.35f);
            eh = smooth(t / 0.85f);   // atrás y abajo casi a la vez (la cadera apenas se adelanta)
            ev = smooth(t);
            lean = glm::radians(24.0f) * std::sin(glm::pi<float>() * t);
        }
        else
        {
            // Primero se inclina y adelanta la cadera (el peso pasa a los pies), después se impulsa hacia arriba
            transform.Rotation.y = sitYawTo;
            eh = smooth(t / 0.60f);
            ev = smooth((t - 0.15f) / 0.70f);
            lean = glm::radians(30.0f) * std::sin(glm::pi<float>() * std::min(1.0f, t / 0.85f));
        }
        const glm::vec3 a = down ? sitDownFrom : sitSeated, b = down ? sitSeated : sitStand;
        transform.Position = glm::vec3(glm::mix(a.x, b.x, eh), glm::mix(a.y, b.y, ev), glm::mix(a.z, b.z, eh));
        animator.clearPoseAdjustments();
        animator.updateAnimation(dt);
        // Pies: del lugar de pie al de sentado (o al revés), siempre sobre el piso
        const glm::mat4 inv = glm::inverse(transform.getModelMatrix());
        glm::vec3 feet[2];
        for (int i = 0; i < 2; ++i)
        {
            glm::vec3 w;
            if (down) w = glm::mix(glm::mix(sitFeetStand[i], sitFeetClean[i], smooth(t / 0.30f)), sitFeetSeated[i], eh);
            else w = glm::mix(sitFeetSeated[i], sitFeetStand[i], smooth(t / 0.5f));
            feet[i] = glm::vec3(inv * glm::vec4(w, 1.0f));
        }
        const SeatedKnees k0 = seatedKnees();
        solveLegs(glm::vec3(0.0f), lean, feet);
        // Manos: rodean el muslo en vez de atravesarlo (la mezcla lineal de poses las metía en muslo y cadera)
        glm::vec3 hands[2] = { handPath(0, t, down), handPath(1, t, down) };
        if (down && sitFootDrop > 0.0f)
        {
            // Al final del gesto las manos acompañan al muslo que la IK bajó para apoyar los pies
            const float w = smooth((eh - 0.7f) / 0.3f);
            const SeatedKnees k1 = seatedKnees();
            for (int i = 0; i < 2; ++i) hands[i] += (k1.p[i] - k0.p[i]) * (kHandAlongThigh * w);
        }
        if (t < 1.0f) solveArms(hands);
        if (t >= 1.0f)
        {
            if (!down) { transform.Position = sitStand; animator.clearPoseAdjustments(); animator.reevaluate(); }
            else transform.Rotation.y = sitYawTo;
            sitPhase = SitPhase::None;
        }
        return;
    }
    case SitPhase::None:
        animator.clearPoseAdjustments();
        animator.updateAnimation(dt);
        if (isSitting)
        {
            // Sentado: pies plantados en el piso
            const glm::mat4 inv = glm::inverse(transform.getModelMatrix());
            glm::vec3 feet[2];
            for (int i = 0; i < 2; ++i) feet[i] = glm::vec3(inv * glm::vec4(sitFeetSeated[i], 1.0f));
            const SeatedKnees k0 = seatedKnees();
            solveLegs(glm::vec3(0.0f), 0.0f, feet);
            if (sitFootDrop > 0.0f)
            {
                // La IK bajó el muslo para apoyar los pies: las manos (apoyadas sobre el muslo del clip) lo siguen
                auto model = getModelForAvatar(name);
                const SeatedKnees k1 = seatedKnees();
                glm::vec3 hands[2];
                for (int i = 0; i < 2; ++i)
                    hands[i] = bonePos(*model, animator, i == 0 ? "hand.L" : "hand.R") + (k1.p[i] - k0.p[i]) * kHandAlongThigh;
                solveArms(hands);
            }
        }
        return;
    }
}

Avatar::SeatedKnees Avatar::seatedKnees() const
{
    SeatedKnees k;
    auto model = getModelForAvatar(name);
    if (!model) return k;
    const auto& bmap = model->getBoneInfoMap();
    if (bmap.count("shin.L")) k.p[0] = bonePos(*model, animator, "shin.L");
    if (bmap.count("shin.R")) k.p[1] = bonePos(*model, animator, "shin.R");
    return k;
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
    fixSitArms(model);
}

void Avatar::fixSitArms(Model& model)
{
    // El giro de 180° del rig deja los brazos del clip 'sit' con el codo doblado al revés. Se reconstruyen con IK
    // de dos huesos (hombro-codo-muñeca): la muñeca va a un punto SOBRE la superficie real del muslo, medida en el
    // mallado deformado de la pose (no estimada), y el codo dobla hacia atrás y afuera. Después se mide si algún
    // vértice de la mano o del antebrazo queda dentro del muslo y, si es así, se sube el objetivo y se repite.
    if (!model.hasAnimation("sit")) return;
    auto sit = model.getAnimation("sit");
    const auto& bmap = model.getBoneInfoMap();
    auto pose = [&]() { Animator a; a.playAnimation(sit, 0.0f); a.updateAnimation(0.0f); return a; };
    // Gira 'bone' para que el segmento bone->child apunte a 'target' (rotación de modelo llevada al espacio del padre)
    auto aim = [&](const std::string& bone, const std::string& parent, const std::string& child, const glm::vec3& target) {
        Bone* b = sit->findBone(bone);
        if (!b || !bmap.count(bone) || !bmap.count(child)) return;
        const Animator a = pose();
        const glm::vec3 o = bonePos(model, a, bone);
        const glm::quat Q = rotationBetween(bonePos(model, a, child) - o, target - o);
        b->premultiplyRotations(toParentSpace(Q, rotationOf(boneGlobal(model, a, parent))));
    };
    constexpr float kCell = 0.025f;
    auto cellKey = [&](float x, float z) {
        return (static_cast<long long>(std::floor(x / kCell)) << 32) ^ (static_cast<long long>(std::floor(z / kCell)) & 0xffffffffLL);
    };
    for (const char* side : { "L", "R" })
    {
        const std::string s(side), upper = "upper_arm." + s, fore = "forearm." + s, hand = "hand." + s;
        const std::string clav = "clavicle." + s, thigh = "thigh." + s, shin = "shin." + s;
        if (!bmap.count(upper) || !bmap.count(fore) || !bmap.count(hand) || !bmap.count(thigh) || !bmap.count(shin)) continue;
        const int thighId = bmap.at(thigh).id, shinId = bmap.at(shin).id;
        const int handId = bmap.at(hand).id, foreId = bmap.at(fore).id;

        const Animator a0 = pose();
        const glm::vec3 S = bonePos(model, a0, upper), T = bonePos(model, a0, thigh), K = bonePos(model, a0, shin);
        const float lu = glm::distance(S, bonePos(model, a0, fore));
        const float lf = glm::distance(bonePos(model, a0, fore), bonePos(model, a0, hand));
        const float outward = S.x >= T.x ? 1.0f : -1.0f;

        // Muslo deformado: por celda de 2.5 cm, altura mínima y máxima de la pierna (muslo y rodilla)
        std::unordered_map<long long, glm::vec2> leg;   // (minY, maxY)
        const auto& fin0 = a0.getFinalBoneMatrices();
        for (const auto& mesh : model.meshes)
            for (const auto& v : mesh.vertices)
            {
                int dom = -1;
                const glm::vec3 q = skinModelSpace(v, fin0, &dom);
                if (dom != thighId && dom != shinId) continue;
                auto& c = leg.try_emplace(cellKey(q.x, q.z), glm::vec2(1e9f, -1e9f)).first->second;
                c.x = std::min(c.x, q.y);
                c.y = std::max(c.y, q.y);
            }
        auto legTop = [&](float x, float z, float& lo, float& hi) {
            lo = 1e9f; hi = -1e9f;
            for (int dx = -1; dx <= 1; ++dx)
                for (int dz = -1; dz <= 1; ++dz)
                {
                    const auto it = leg.find(cellKey(x + dx * kCell, z + dz * kCell));
                    if (it != leg.end()) { lo = std::min(lo, it->second.x); hi = std::max(hi, it->second.y); }
                }
            return hi > lo;
        };

        // Muñeca sobre el muslo, a mitad de camino hacia la rodilla y un poco hacia afuera
        glm::vec3 target = glm::mix(T, K, 0.55f);
        target.x += outward * 0.03f;
        float lo, hi;
        target.y = legTop(target.x, target.z, lo, hi) ? hi + 0.04f : target.y + 0.12f;
        const glm::vec3 pole(outward * 0.6f, -0.2f, 1.0f);   // codo hacia atrás (+Z) y afuera

        for (int iter = 0; iter < 6; ++iter)
        {
            const glm::vec3 elbow = solveMidJoint(S, target, lu, lf, pole);
            aim(upper, clav, fore, elbow);
            aim(fore, upper, hand, target);
            // Penetración: vértices de mano/antebrazo dentro del volumen del muslo
            const Animator a = pose();
            const auto& fin = a.getFinalBoneMatrices();
            float pen = 0.0f;
            for (const auto& mesh : model.meshes)
                for (const auto& v : mesh.vertices)
                {
                    int dom = -1;
                    const glm::vec3 q = skinModelSpace(v, fin, &dom);
                    if (dom != handId && dom != foreId) continue;
                    float l, h;
                    if (legTop(q.x, q.z, l, h) && q.y < h && q.y > l) pen = std::max(pen, h - q.y);
                }
            if (pen < 0.004f) break;
            target.y += pen + 0.005f;
        }
    }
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
    const std::string memberKey = memberKeyFor(name);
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

        ClipInfo info;
        std::ifstream mf("assets/avatars/" + memberKey + "_real_manifest.json");
        if (mf.good())
        {
            const auto j = nlohmann::json::parse(mf, nullptr, false);
            if (!j.is_discarded())
            {
                info.motionCapture = j.value("animation_source", std::string()).find("Mixamo") != std::string::npos;
                if (j.contains("clip_speed_mps") && j["clip_speed_mps"].is_object())
                {
                    const auto& v = j["clip_speed_mps"];
                    if (v.value("walk", 0.0) > 0.3) info.walkSpeed = v.value("walk", 1.35f);
                    if (newModel->hasAnimation("run")) info.runSpeed = v.value("run", 0.0f);
                    if (newModel->hasAnimation("stairs_up")) info.stairsUpSpeed = v.value("stairs_up", 0.0f);
                    if (newModel->hasAnimation("stairs_down")) info.stairsDownSpeed = v.value("stairs_down", 0.0f);
                }
            }
        }
        s_clipInfo[memberKey] = info;
        // Parches pensados para los clips antiguos de Personajes_UNT (rodillas invertidas en 'sit', brazos
        // abiertos ~25°). Sobre captura de movimiento deformarían poses correctas: no se aplican. Sí se mantiene
        // el apoyo de las manos sobre la superficie real del muslo (fixSitArms): la captura viene de otro cuerpo
        // y sin él las manos se hunden 2-4 cm en el pantalón.
        if (!info.motionCapture)
        {
            fixSitClip(*newModel);
            relaxArms(*newModel);
        }
        else
        {
            fixSitArms(*newModel);
        }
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
    // Nota: hasTexture se conmuta de manera adaptativa por cada sub-malla en Mesh::draw
    shader.setBool("hasSpecularMap", false);
    shader.setBool("hasNormalMap", false);
    shader.setBool("hasRoughnessMap", false);

    // GPU Skeletal Skinning: subir las 22 matrices de transformación de huesos
    shader.setBool("u_HasAnimation", true);
    const auto& boneTransforms = animator.getFinalBoneMatrices();
    shader.setMat4Array("finalBonesMatrices[0]", boneTransforms.data(),
                        static_cast<int>(std::min<size_t>(boneTransforms.size(), 100)));

    // Brillo por material a partir de la rugosidad glTF (misma equivalencia que model.frag: s = 2/r^4 - 2).
    // Antes todo el personaje usaba especular 0.40 y s = 32: tela, pelo y piel reflejaban como plástico.
    // Mínimo r = 0.55: el mapa de rugosidad exportado de las caras (FaceBuilder) copia el color de la piel
    // (r ~ 0.15, casi espejo) y el motor no lo usa; la piel real está entre 0.5 y 0.7.
    for (const auto& mesh : model->meshes)
    {
        if (mesh.hidden) continue;
        const float r = std::clamp(mesh.roughnessFactor < 0.0f ? 0.7f : mesh.roughnessFactor, 0.55f, 1.0f);
        const float r4 = r * r * r * r;
        const float shininess = std::clamp(2.0f / r4 - 2.0f, 2.0f, 64.0f);
        const float ks = 0.04f + 0.30f * (1.0f - r) * (1.0f - r);   // reflectancia de dieléctrico (~4 %) + lóbulo
        shader.setVec3("material.specular", glm::vec3(ks));
        shader.setFloat("material.shininess", shininess);
        mesh.draw(shader);
    }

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
