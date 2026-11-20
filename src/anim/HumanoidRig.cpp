#include "HumanoidRig.h"
#include <glm/gtc/matrix_transform.hpp>
#include <cmath>
#include <algorithm>

glm::vec3 HumanoidRig::getRestLocalPosition(int jointId)
{
    using namespace HumanoidJoints;
    switch (jointId)
    {
        case PELVIS:     return glm::vec3(0.0f, 0.90f, 0.0f);
        case SPINE:      return glm::vec3(0.0f, 0.20f, 0.0f);
        case CHEST:      return glm::vec3(0.0f, 0.19f, 0.0f);
        case NECK:       return glm::vec3(0.0f, 0.16f, 0.0f);
        case HEAD:       return glm::vec3(0.0f, 0.15f, 0.0f);
        case JAW:        return glm::vec3(0.0f, -0.09f, 0.08f);

        case CLAVICLE_L: return glm::vec3(0.12f, 0.05f, 0.0f);
        case UPPERARM_L: return glm::vec3(0.13f, -0.04f, 0.0f);
        case FOREARM_L:  return glm::vec3(0.0f, -0.25f, 0.0f);
        case HAND_L:     return glm::vec3(0.0f, -0.25f, 0.0f);

        case CLAVICLE_R: return glm::vec3(-0.12f, 0.05f, 0.0f);
        case UPPERARM_R: return glm::vec3(-0.13f, -0.04f, 0.0f);
        case FOREARM_R:  return glm::vec3(0.0f, -0.25f, 0.0f);
        case HAND_R:     return glm::vec3(0.0f, -0.25f, 0.0f);

        case THIGH_L:    return glm::vec3(0.105f, -0.05f, 0.0f);
        case SHIN_L:     return glm::vec3(0.0f, -0.35f, 0.0f);
        case FOOT_L:     return glm::vec3(0.0f, -0.40f, 0.0f);
        case TOE_L:      return glm::vec3(0.0f, -0.08f, 0.10f);

        case THIGH_R:    return glm::vec3(-0.105f, -0.05f, 0.0f);
        case SHIN_R:     return glm::vec3(0.0f, -0.35f, 0.0f);
        case FOOT_R:     return glm::vec3(0.0f, -0.40f, 0.0f);
        case TOE_R:      return glm::vec3(0.0f, -0.08f, 0.10f);

        default:         return glm::vec3(0.0f);
    }
}

glm::vec3 HumanoidRig::getRestGlobalPosition(int jointId)
{
    using namespace HumanoidJoints;
    switch (jointId)
    {
        case PELVIS:     return glm::vec3(0.0f, 0.90f, 0.0f);
        case SPINE:      return glm::vec3(0.0f, 1.10f, 0.0f);
        case CHEST:      return glm::vec3(0.0f, 1.29f, 0.0f);
        case NECK:       return glm::vec3(0.0f, 1.45f, 0.0f);
        case HEAD:       return glm::vec3(0.0f, 1.60f, 0.0f);
        case JAW:        return glm::vec3(0.0f, 1.51f, 0.08f);

        case CLAVICLE_L: return glm::vec3(0.12f, 1.34f, 0.0f);
        case UPPERARM_L: return glm::vec3(0.25f, 1.30f, 0.0f);
        case FOREARM_L:  return glm::vec3(0.25f, 1.05f, 0.0f);
        case HAND_L:     return glm::vec3(0.25f, 0.80f, 0.0f);

        case CLAVICLE_R: return glm::vec3(-0.12f, 1.34f, 0.0f);
        case UPPERARM_R: return glm::vec3(-0.25f, 1.30f, 0.0f);
        case FOREARM_R:  return glm::vec3(-0.25f, 1.05f, 0.0f);
        case HAND_R:     return glm::vec3(-0.25f, 0.80f, 0.0f);

        case THIGH_L:    return glm::vec3(0.105f, 0.85f, 0.0f);
        case SHIN_L:     return glm::vec3(0.105f, 0.50f, 0.0f);
        case FOOT_L:     return glm::vec3(0.105f, 0.10f, 0.0f);
        case TOE_L:      return glm::vec3(0.105f, 0.02f, 0.10f);

        case THIGH_R:    return glm::vec3(-0.105f, 0.85f, 0.0f);
        case SHIN_R:     return glm::vec3(-0.105f, 0.50f, 0.0f);
        case FOOT_R:     return glm::vec3(-0.105f, 0.10f, 0.0f);
        case TOE_R:      return glm::vec3(-0.105f, 0.02f, 0.10f);

        default:         return glm::vec3(0.0f);
    }
}

AssimpNodeData HumanoidRig::createHumanoidHierarchy()
{
    using namespace HumanoidJoints;

    auto makeNode = [](int id, const std::vector<AssimpNodeData>& children = {}) -> AssimpNodeData {
        AssimpNodeData node;
        node.name = getName(id);
        node.transformation = glm::translate(glm::mat4(1.0f), getRestLocalPosition(id));
        node.children = children;
        return node;
    };

    // Subárboles de extremidades inferiores
    AssimpNodeData toeL  = makeNode(TOE_L);
    AssimpNodeData footL = makeNode(FOOT_L, { toeL });
    AssimpNodeData shinL = makeNode(SHIN_L, { footL });
    AssimpNodeData thighL = makeNode(THIGH_L, { shinL });

    AssimpNodeData toeR  = makeNode(TOE_R);
    AssimpNodeData footR = makeNode(FOOT_R, { toeR });
    AssimpNodeData shinR = makeNode(SHIN_R, { footR });
    AssimpNodeData thighR = makeNode(THIGH_R, { shinR });

    // Extremidades superiores
    AssimpNodeData handL = makeNode(HAND_L);
    AssimpNodeData forearmL = makeNode(FOREARM_L, { handL });
    AssimpNodeData upperArmL = makeNode(UPPERARM_L, { forearmL });
    AssimpNodeData clavicleL = makeNode(CLAVICLE_L, { upperArmL });

    AssimpNodeData handR = makeNode(HAND_R);
    AssimpNodeData forearmR = makeNode(FOREARM_R, { handR });
    AssimpNodeData upperArmR = makeNode(UPPERARM_R, { forearmR });
    AssimpNodeData clavicleR = makeNode(CLAVICLE_R, { upperArmR });

    // Cabeza y Mandíbula
    AssimpNodeData jaw = makeNode(JAW);
    AssimpNodeData head = makeNode(HEAD, { jaw });
    AssimpNodeData neck = makeNode(NECK, { head });

    // Tronco superior
    AssimpNodeData chest = makeNode(CHEST, { neck, clavicleL, clavicleR });
    AssimpNodeData spine = makeNode(SPINE, { chest });

    // Raíz: Pelvis
    AssimpNodeData pelvis = makeNode(PELVIS, { spine, thighL, thighR });

    return pelvis;
}

std::unordered_map<std::string, BoneInfo> HumanoidRig::createBoneInfoMap()
{
    using namespace HumanoidJoints;
    std::unordered_map<std::string, BoneInfo> map;

    for (int i = 0; i < TOTAL_JOINTS; ++i)
    {
        std::string name = getName(i);
        glm::vec3 globalPos = getRestGlobalPosition(i);
        // Inverse bind pose: traslada del espacio modelo al espacio local del hueso
        glm::mat4 offset = glm::translate(glm::mat4(1.0f), -globalPos);

        BoneInfo info;
        info.id = i;
        info.offset = offset;
        map[name] = info;
    }

    return map;
}

void HumanoidRig::skinHumanoidVertices(std::vector<Vertex>& vertices)
{
    using namespace HumanoidJoints;

    for (auto& v : vertices)
    {
        const glm::vec3& p = v.Position;

        // Limpiar influencias previas
        for (int i = 0; i < MAX_BONE_INFLUENCE; ++i)
        {
            v.BoneIDs[i] = -1;
            v.Weights[i] = 0.0f;
        }

        // Vector de pares (id_hueso, peso_provisional)
        std::vector<std::pair<int, float>> candidates;

        if (p.y >= 1.48f)
        {
            // Cabeza y mandíbula
            if (p.y <= 1.54f && p.z >= 0.06f)
            {
                // Zona de boca/mandíbula
                candidates.push_back({ JAW, 0.65f });
                candidates.push_back({ HEAD, 0.35f });
            }
            else
            {
                candidates.push_back({ HEAD, 0.85f });
                candidates.push_back({ NECK, 0.15f });
            }
        }
        else if (p.y >= 1.38f && p.y < 1.48f && std::abs(p.x) < 0.15f)
        {
            // Cuello
            float t = (p.y - 1.38f) / 0.10f;
            candidates.push_back({ NECK, 0.70f });
            candidates.push_back({ CHEST, (1.0f - t) * 0.30f });
            candidates.push_back({ HEAD, t * 0.30f });
        }
        else if (p.x > 0.18f)
        {
            // Brazo izquierdo
            if (p.y > 1.20f)
            {
                float t = std::clamp((p.y - 1.20f) / 0.15f, 0.0f, 1.0f);
                candidates.push_back({ UPPERARM_L, 0.60f });
                candidates.push_back({ CLAVICLE_L, t * 0.30f });
                candidates.push_back({ CHEST, (1.0f - t) * 0.10f });
            }
            else if (p.y > 0.95f)
            {
                // Codo izquierdo (mezcla UpperArm y Forearm)
                float t = std::clamp((p.y - 0.95f) / 0.25f, 0.0f, 1.0f);
                candidates.push_back({ UPPERARM_L, t * 0.70f + 0.15f });
                candidates.push_back({ FOREARM_L, (1.0f - t) * 0.70f + 0.15f });
            }
            else if (p.y > 0.75f)
            {
                // Antebrazo y muñeca izquierda
                float t = std::clamp((p.y - 0.75f) / 0.20f, 0.0f, 1.0f);
                candidates.push_back({ FOREARM_L, t * 0.60f + 0.20f });
                candidates.push_back({ HAND_L, (1.0f - t) * 0.60f + 0.20f });
            }
            else
            {
                // Mano y dedos izquierdos
                candidates.push_back({ HAND_L, 0.90f });
                candidates.push_back({ FOREARM_L, 0.10f });
            }
        }
        else if (p.x < -0.18f)
        {
            // Brazo derecho
            if (p.y > 1.20f)
            {
                float t = std::clamp((p.y - 1.20f) / 0.15f, 0.0f, 1.0f);
                candidates.push_back({ UPPERARM_R, 0.60f });
                candidates.push_back({ CLAVICLE_R, t * 0.30f });
                candidates.push_back({ CHEST, (1.0f - t) * 0.10f });
            }
            else if (p.y > 0.95f)
            {
                // Codo derecho
                float t = std::clamp((p.y - 0.95f) / 0.25f, 0.0f, 1.0f);
                candidates.push_back({ UPPERARM_R, t * 0.70f + 0.15f });
                candidates.push_back({ FOREARM_R, (1.0f - t) * 0.70f + 0.15f });
            }
            else if (p.y > 0.75f)
            {
                // Antebrazo y muñeca derecha
                float t = std::clamp((p.y - 0.75f) / 0.20f, 0.0f, 1.0f);
                candidates.push_back({ FOREARM_R, t * 0.60f + 0.20f });
                candidates.push_back({ HAND_R, (1.0f - t) * 0.60f + 0.20f });
            }
            else
            {
                // Mano derecha
                candidates.push_back({ HAND_R, 0.90f });
                candidates.push_back({ FOREARM_R, 0.10f });
            }
        }
        else if (p.y >= 0.85f)
        {
            // Torso (Pecho, Columna, Pelvis)
            if (p.y > 1.20f)
            {
                float t = std::clamp((p.y - 1.20f) / 0.18f, 0.0f, 1.0f);
                candidates.push_back({ CHEST, 0.60f + t * 0.25f });
                candidates.push_back({ SPINE, 0.40f - t * 0.25f });
            }
            else if (p.y > 1.00f)
            {
                float t = std::clamp((p.y - 1.00f) / 0.20f, 0.0f, 1.0f);
                candidates.push_back({ SPINE, 0.60f });
                candidates.push_back({ CHEST, t * 0.30f });
                candidates.push_back({ PELVIS, (1.0f - t) * 0.30f });
            }
            else
            {
                float t = std::clamp((p.y - 0.85f) / 0.15f, 0.0f, 1.0f);
                candidates.push_back({ PELVIS, 0.85f - t * 0.25f });
                candidates.push_back({ SPINE, 0.15f + t * 0.25f });
            }
        }
        else
        {
            // Piernas (Izquierda x >= 0, Derecha x < 0)
            if (p.x >= 0.0f)
            {
                // Pierna izquierda
                if (p.y > 0.50f)
                {
                    // Muslo izquierdo
                    float t = std::clamp((p.y - 0.50f) / 0.35f, 0.0f, 1.0f);
                    candidates.push_back({ THIGH_L, 0.75f });
                    candidates.push_back({ PELVIS, t * 0.20f });
                    candidates.push_back({ SHIN_L, (1.0f - t) * 0.20f });
                }
                else if (p.y > 0.12f)
                {
                    // Rodilla y pantorrilla izquierda
                    float t = std::clamp((p.y - 0.12f) / 0.38f, 0.0f, 1.0f);
                    candidates.push_back({ SHIN_L, 0.75f });
                    candidates.push_back({ THIGH_L, t * 0.20f });
                    candidates.push_back({ FOOT_L, (1.0f - t) * 0.20f });
                }
                else
                {
                    // Pie y dedos izquierdos
                    if (p.z > 0.05f)
                    {
                        candidates.push_back({ TOE_L, 0.55f });
                        candidates.push_back({ FOOT_L, 0.45f });
                    }
                    else
                    {
                        candidates.push_back({ FOOT_L, 0.85f });
                        candidates.push_back({ SHIN_L, 0.15f });
                    }
                }
            }
            else
            {
                // Pierna derecha
                if (p.y > 0.50f)
                {
                    // Muslo derecho
                    float t = std::clamp((p.y - 0.50f) / 0.35f, 0.0f, 1.0f);
                    candidates.push_back({ THIGH_R, 0.75f });
                    candidates.push_back({ PELVIS, t * 0.20f });
                    candidates.push_back({ SHIN_R, (1.0f - t) * 0.20f });
                }
                else if (p.y > 0.12f)
                {
                    // Rodilla y pantorrilla derecha
                    float t = std::clamp((p.y - 0.12f) / 0.38f, 0.0f, 1.0f);
                    candidates.push_back({ SHIN_R, 0.75f });
                    candidates.push_back({ THIGH_R, t * 0.20f });
                    candidates.push_back({ FOOT_R, (1.0f - t) * 0.20f });
                }
                else
                {
                    // Pie y dedos derechos
                    if (p.z > 0.05f)
                    {
                        candidates.push_back({ TOE_R, 0.55f });
                        candidates.push_back({ FOOT_R, 0.45f });
                    }
                    else
                    {
                        candidates.push_back({ FOOT_R, 0.85f });
                        candidates.push_back({ SHIN_R, 0.15f });
                    }
                }
            }
        }

        // Normalizar los pesos a suma = 1.0 y asignar a v
        float sum = 0.0f;
        for (const auto& c : candidates) sum += c.second;
        if (sum > 1e-5f)
        {
            for (const auto& c : candidates)
            {
                v.addBoneData(c.first, c.second / sum);
            }
        }
        else
        {
            v.addBoneData(PELVIS, 1.0f);
        }
    }
}
