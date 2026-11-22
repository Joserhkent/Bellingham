#include "Animation.h"
#include "HumanoidRig.h"
#include <assimp/scene.h>
#include <glm/gtc/quaternion.hpp>
#include <algorithm>

namespace
{
    glm::quat quatEuler(float pitchDeg, float yawDeg, float rollDeg)
    {
        glm::quat qPitch = glm::angleAxis(glm::radians(pitchDeg), glm::vec3(1.0f, 0.0f, 0.0f));
        glm::quat qYaw   = glm::angleAxis(glm::radians(yawDeg),   glm::vec3(0.0f, 1.0f, 0.0f));
        glm::quat qRoll  = glm::angleAxis(glm::radians(rollDeg),  glm::vec3(0.0f, 0.0f, 1.0f));
        return glm::normalize(qYaw * qPitch * qRoll);
    }

    inline std::string cleanBoneName(const std::string& str)
    {
        std::string res;
        res.reserve(str.size());
        for (char c : str)
        {
            if (c != '_' && c != '.' && c != '-' && c != ' ')
                res.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
        }
        return res;
    }
}

Animation::Animation(const std::string& name, float duration, float ticksPerSecond,
                     const std::vector<Bone>& bones,
                     const AssimpNodeData& rootNode,
                     const std::unordered_map<std::string, BoneInfo>& boneInfoMap)
    : m_Name(name), m_Duration(duration), m_TicksPerSecond(ticksPerSecond),
      m_Bones(bones), m_RootNode(rootNode), m_BoneInfoMap(boneInfoMap)
{
}

Animation::Animation(const aiAnimation* animation,
                     const std::unordered_map<std::string, BoneInfo>& boneInfoMap,
                     const AssimpNodeData& rootNode)
    : m_Name(animation ? animation->mName.C_Str() : "Unnamed"),
      m_Duration(animation ? static_cast<float>(animation->mDuration) : 0.0f),
      m_TicksPerSecond(animation && animation->mTicksPerSecond > 0 ? static_cast<float>(animation->mTicksPerSecond) : 25.0f),
      m_RootNode(rootNode),
      m_BoneInfoMap(boneInfoMap)
{
    if (animation)
    {
        m_Bones.reserve(animation->mNumChannels);
        for (unsigned int i = 0; i < animation->mNumChannels; ++i)
        {
            const aiNodeAnim* channel = animation->mChannels[i];
            std::string boneName = channel->mNodeName.C_Str();
            int boneId = -1;
            auto it = boneInfoMap.find(boneName);
            if (it != boneInfoMap.end())
            {
                boneId = it->second.id;
            }
            m_Bones.emplace_back(boneName, boneId, channel);
        }
    }
}

const Bone* Animation::findBone(const std::string& name) const
{
    for (const auto& bone : m_Bones)
    {
        if (bone.getBoneName() == name) return &bone;
    }
    std::string target = cleanBoneName(name);
    for (const auto& bone : m_Bones)
    {
        if (cleanBoneName(bone.getBoneName()) == target) return &bone;
    }
    return nullptr;
}

Bone* Animation::findBone(const std::string& name)
{
    for (auto& bone : m_Bones)
    {
        if (bone.getBoneName() == name) return &bone;
    }
    std::string target = cleanBoneName(name);
    for (auto& bone : m_Bones)
    {
        if (cleanBoneName(bone.getBoneName()) == target) return &bone;
    }
    return nullptr;
}

std::shared_ptr<Animation> Animation::createIdleAnimation()
{
    using namespace HumanoidJoints;

    float duration = 2.0f;
    float tps = 25.0f;
    float maxTicks = duration * tps; // 50 ticks

    std::vector<Bone> bones;
    bones.reserve(TOTAL_JOINTS);

    for (int i = 0; i < TOTAL_JOINTS; ++i)
    {
        std::string name = HumanoidJoints::getName(i);
        glm::vec3 restPos = HumanoidRig::getRestLocalPosition(i);

        std::vector<KeyPosition> posKeys;
        std::vector<KeyRotation> rotKeys;
        std::vector<KeyScale> scaleKeys = { { glm::vec3(1.0f), 0.0f } };

        if (i == CHEST)
        {
            // Respiración rítmica en el pecho
            rotKeys = {
                { quatEuler(0.0f, 0.0f, 0.0f), 0.0f },
                { quatEuler(1.8f, 0.0f, 0.0f), maxTicks * 0.25f },
                { quatEuler(0.0f, 0.0f, 0.0f), maxTicks * 0.50f },
                { quatEuler(-1.2f, 0.0f, 0.0f), maxTicks * 0.75f },
                { quatEuler(0.0f, 0.0f, 0.0f), maxTicks }
            };
            posKeys = { { restPos, 0.0f } };
        }
        else if (i == SPINE)
        {
            // Micro-desplazamiento vertical por respiración
            posKeys = {
                { restPos, 0.0f },
                { restPos + glm::vec3(0.0f, 0.008f, 0.0f), maxTicks * 0.25f },
                { restPos, maxTicks * 0.50f },
                { restPos - glm::vec3(0.0f, 0.005f, 0.0f), maxTicks * 0.75f },
                { restPos, maxTicks }
            };
            rotKeys = { { quatEuler(0.0f, 0.0f, 0.0f), 0.0f } };
        }
        else if (i == HEAD)
        {
            // Leve exploración visual de reposo
            rotKeys = {
                { quatEuler(0.0f, 0.0f, 0.0f), 0.0f },
                { quatEuler(0.5f, 2.0f, 0.0f), maxTicks * 0.30f },
                { quatEuler(0.0f, 0.0f, 0.0f), maxTicks * 0.50f },
                { quatEuler(-0.5f, -2.0f, 0.0f), maxTicks * 0.80f },
                { quatEuler(0.0f, 0.0f, 0.0f), maxTicks }
            };
            posKeys = { { restPos, 0.0f } };
        }
        else if (i == UPPERARM_L)
        {
            rotKeys = {
                { quatEuler(0.0f, 0.0f, 0.0f), 0.0f },
                { quatEuler(0.0f, 0.0f, 1.5f), maxTicks * 0.50f },
                { quatEuler(0.0f, 0.0f, 0.0f), maxTicks }
            };
            posKeys = { { restPos, 0.0f } };
        }
        else if (i == UPPERARM_R)
        {
            rotKeys = {
                { quatEuler(0.0f, 0.0f, 0.0f), 0.0f },
                { quatEuler(0.0f, 0.0f, -1.5f), maxTicks * 0.50f },
                { quatEuler(0.0f, 0.0f, 0.0f), maxTicks }
            };
            posKeys = { { restPos, 0.0f } };
        }
        else
        {
            posKeys = { { restPos, 0.0f } };
            rotKeys = { { quatEuler(0.0f, 0.0f, 0.0f), 0.0f } };
        }

        bones.emplace_back(name, i, posKeys, rotKeys, scaleKeys);
    }

    return std::make_shared<Animation>("Idle", maxTicks, tps, bones,
                                       HumanoidRig::createHumanoidHierarchy(),
                                       HumanoidRig::createBoneInfoMap());
}

std::shared_ptr<Animation> Animation::createWalkAnimation()
{
    using namespace HumanoidJoints;

    float duration = 1.0f;
    float tps = 30.0f;
    float maxTicks = duration * tps; // 30 ticks

    std::vector<Bone> bones;
    bones.reserve(TOTAL_JOINTS);

    for (int i = 0; i < TOTAL_JOINTS; ++i)
    {
        std::string name = HumanoidJoints::getName(i);
        glm::vec3 restPos = HumanoidRig::getRestLocalPosition(i);

        std::vector<KeyPosition> posKeys;
        std::vector<KeyRotation> rotKeys;
        std::vector<KeyScale> scaleKeys = { { glm::vec3(1.0f), 0.0f } };

        if (i == PELVIS)
        {
            // Rebote vertical de marcha bípeda (frecuencia doble)
            posKeys = {
                { restPos + glm::vec3(0.0f, -0.015f, 0.0f), 0.0f },
                { restPos + glm::vec3(0.0f, 0.020f, 0.0f), maxTicks * 0.25f },
                { restPos + glm::vec3(0.0f, -0.015f, 0.0f), maxTicks * 0.50f },
                { restPos + glm::vec3(0.0f, 0.020f, 0.0f), maxTicks * 0.75f },
                { restPos + glm::vec3(0.0f, -0.015f, 0.0f), maxTicks }
            };
            // Balanceo lateral pélvico (roll)
            rotKeys = {
                { quatEuler(0.0f, 0.0f, -2.0f), 0.0f },
                { quatEuler(0.0f, 0.0f, 0.0f), maxTicks * 0.25f },
                { quatEuler(0.0f, 0.0f, 2.0f), maxTicks * 0.50f },
                { quatEuler(0.0f, 0.0f, 0.0f), maxTicks * 0.75f },
                { quatEuler(0.0f, 0.0f, -2.0f), maxTicks }
            };
        }
        else if (i == THIGH_L)
        {
            // Oscilación de zancada pierna izquierda (Pitch)
            rotKeys = {
                { quatEuler(25.0f, 0.0f, 0.0f), 0.0f },
                { quatEuler(0.0f, 0.0f, 0.0f), maxTicks * 0.25f },
                { quatEuler(-22.0f, 0.0f, 0.0f), maxTicks * 0.50f },
                { quatEuler(0.0f, 0.0f, 0.0f), maxTicks * 0.75f },
                { quatEuler(25.0f, 0.0f, 0.0f), maxTicks }
            };
            posKeys = { { restPos, 0.0f } };
        }
        else if (i == THIGH_R)
        {
            // Antifase exacta pierna derecha
            rotKeys = {
                { quatEuler(-22.0f, 0.0f, 0.0f), 0.0f },
                { quatEuler(0.0f, 0.0f, 0.0f), maxTicks * 0.25f },
                { quatEuler(25.0f, 0.0f, 0.0f), maxTicks * 0.50f },
                { quatEuler(0.0f, 0.0f, 0.0f), maxTicks * 0.75f },
                { quatEuler(-22.0f, 0.0f, 0.0f), maxTicks }
            };
            posKeys = { { restPos, 0.0f } };
        }
        else if (i == SHIN_L)
        {
            // Flexión de rodilla izquierda en fase de avance
            rotKeys = {
                { quatEuler(0.0f, 0.0f, 0.0f), 0.0f },
                { quatEuler(5.0f, 0.0f, 0.0f), maxTicks * 0.25f },
                { quatEuler(12.0f, 0.0f, 0.0f), maxTicks * 0.50f },
                { quatEuler(45.0f, 0.0f, 0.0f), maxTicks * 0.75f },
                { quatEuler(0.0f, 0.0f, 0.0f), maxTicks }
            };
            posKeys = { { restPos, 0.0f } };
        }
        else if (i == SHIN_R)
        {
            // Flexión de rodilla derecha en fase de avance
            rotKeys = {
                { quatEuler(12.0f, 0.0f, 0.0f), 0.0f },
                { quatEuler(45.0f, 0.0f, 0.0f), maxTicks * 0.25f },
                { quatEuler(0.0f, 0.0f, 0.0f), maxTicks * 0.50f },
                { quatEuler(5.0f, 0.0f, 0.0f), maxTicks * 0.75f },
                { quatEuler(12.0f, 0.0f, 0.0f), maxTicks }
            };
            posKeys = { { restPos, 0.0f } };
        }
        else if (i == UPPERARM_L)
        {
            // Contrafase brazo izquierdo con pierna izquierda
            rotKeys = {
                { quatEuler(-20.0f, 0.0f, 0.0f), 0.0f },
                { quatEuler(0.0f, 0.0f, 0.0f), maxTicks * 0.25f },
                { quatEuler(20.0f, 0.0f, 0.0f), maxTicks * 0.50f },
                { quatEuler(0.0f, 0.0f, 0.0f), maxTicks * 0.75f },
                { quatEuler(-20.0f, 0.0f, 0.0f), maxTicks }
            };
            posKeys = { { restPos, 0.0f } };
        }
        else if (i == UPPERARM_R)
        {
            // Brazo derecho
            rotKeys = {
                { quatEuler(20.0f, 0.0f, 0.0f), 0.0f },
                { quatEuler(0.0f, 0.0f, 0.0f), maxTicks * 0.25f },
                { quatEuler(-20.0f, 0.0f, 0.0f), maxTicks * 0.50f },
                { quatEuler(0.0f, 0.0f, 0.0f), maxTicks * 0.75f },
                { quatEuler(20.0f, 0.0f, 0.0f), maxTicks }
            };
            posKeys = { { restPos, 0.0f } };
        }
        else if (i == FOREARM_L || i == FOREARM_R)
        {
            // Ligera flexión natural de codos
            rotKeys = {
                { quatEuler(15.0f, 0.0f, 0.0f), 0.0f },
                { quatEuler(25.0f, 0.0f, 0.0f), maxTicks * 0.50f },
                { quatEuler(15.0f, 0.0f, 0.0f), maxTicks }
            };
            posKeys = { { restPos, 0.0f } };
        }
        else if (i == SPINE)
        {
            // Contratorsión sutil de la columna (Yaw)
            rotKeys = {
                { quatEuler(0.0f, 3.0f, 0.0f), 0.0f },
                { quatEuler(0.0f, 0.0f, 0.0f), maxTicks * 0.25f },
                { quatEuler(0.0f, -3.0f, 0.0f), maxTicks * 0.50f },
                { quatEuler(0.0f, 0.0f, 0.0f), maxTicks * 0.75f },
                { quatEuler(0.0f, 3.0f, 0.0f), maxTicks }
            };
            posKeys = { { restPos, 0.0f } };
        }
        else
        {
            posKeys = { { restPos, 0.0f } };
            rotKeys = { { quatEuler(0.0f, 0.0f, 0.0f), 0.0f } };
        }

        bones.emplace_back(name, i, posKeys, rotKeys, scaleKeys);
    }

    return std::make_shared<Animation>("Walk", maxTicks, tps, bones,
                                       HumanoidRig::createHumanoidHierarchy(),
                                       HumanoidRig::createBoneInfoMap());
}

std::shared_ptr<Animation> Animation::createTurnAnimation()
{
    using namespace HumanoidJoints;

    float duration = 1.0f;
    float tps = 30.0f;
    float maxTicks = duration * tps;

    std::vector<Bone> bones;
    bones.reserve(TOTAL_JOINTS);

    for (int i = 0; i < TOTAL_JOINTS; ++i)
    {
        std::string name = HumanoidJoints::getName(i);
        glm::vec3 restPos = HumanoidRig::getRestLocalPosition(i);

        std::vector<KeyPosition> posKeys = { { restPos, 0.0f } };
        std::vector<KeyRotation> rotKeys;
        std::vector<KeyScale> scaleKeys = { { glm::vec3(1.0f), 0.0f } };

        if (i == PELVIS)
        {
            // Giro de torsión pélvica
            rotKeys = {
                { quatEuler(0.0f, 0.0f, 0.0f), 0.0f },
                { quatEuler(0.0f, 18.0f, 0.0f), maxTicks * 0.35f },
                { quatEuler(0.0f, -5.0f, 0.0f), maxTicks * 0.70f },
                { quatEuler(0.0f, 0.0f, 0.0f), maxTicks }
            };
        }
        else if (i == SPINE || i == CHEST)
        {
            // Anticipación del tronco
            rotKeys = {
                { quatEuler(0.0f, 0.0f, 0.0f), 0.0f },
                { quatEuler(0.0f, 12.0f, 0.0f), maxTicks * 0.30f },
                { quatEuler(0.0f, 0.0f, 0.0f), maxTicks }
            };
        }
        else if (i == HEAD)
        {
            // La cabeza guía la dirección de giro
            rotKeys = {
                { quatEuler(0.0f, 0.0f, 0.0f), 0.0f },
                { quatEuler(0.0f, 25.0f, 0.0f), maxTicks * 0.25f },
                { quatEuler(0.0f, 10.0f, 0.0f), maxTicks * 0.65f },
                { quatEuler(0.0f, 0.0f, 0.0f), maxTicks }
            };
        }
        else if (i == THIGH_L || i == THIGH_R)
        {
            float sign = (i == THIGH_L) ? 1.0f : -1.0f;
            rotKeys = {
                { quatEuler(0.0f, 0.0f, 0.0f), 0.0f },
                { quatEuler(12.0f * sign, 10.0f * sign, 0.0f), maxTicks * 0.40f },
                { quatEuler(0.0f, 0.0f, 0.0f), maxTicks }
            };
        }
        else
        {
            rotKeys = { { quatEuler(0.0f, 0.0f, 0.0f), 0.0f } };
        }

        bones.emplace_back(name, i, posKeys, rotKeys, scaleKeys);
    }

    return std::make_shared<Animation>("Turn", maxTicks, tps, bones,
                                       HumanoidRig::createHumanoidHierarchy(),
                                       HumanoidRig::createBoneInfoMap());
}

std::shared_ptr<Animation> Animation::createAlertAnimation()
{
    using namespace HumanoidJoints;

    float duration = 1.5f;
    float tps = 30.0f;
    float maxTicks = duration * tps; // 45 ticks

    std::vector<Bone> bones;
    bones.reserve(TOTAL_JOINTS);

    for (int i = 0; i < TOTAL_JOINTS; ++i)
    {
        std::string name = HumanoidJoints::getName(i);
        glm::vec3 restPos = HumanoidRig::getRestLocalPosition(i);

        std::vector<KeyPosition> posKeys;
        std::vector<KeyRotation> rotKeys;
        std::vector<KeyScale> scaleKeys = { { glm::vec3(1.0f), 0.0f } };

        if (i == PELVIS)
        {
            // Descenso rápido a postura de alerta / semicrouch defensivo
            posKeys = {
                { restPos, 0.0f },
                { restPos - glm::vec3(0.0f, 0.06f, 0.0f), maxTicks * 0.20f },
                { restPos - glm::vec3(0.0f, 0.05f, 0.0f), maxTicks }
            };
            rotKeys = { { quatEuler(0.0f, 0.0f, 0.0f), 0.0f } };
        }
        else if (i == CHEST)
        {
            // Tensión e inclinación del pecho hacia adelante
            rotKeys = {
                { quatEuler(0.0f, 0.0f, 0.0f), 0.0f },
                { quatEuler(-6.0f, 0.0f, 0.0f), maxTicks * 0.20f },
                { quatEuler(-5.0f, 0.0f, 0.0f), maxTicks }
            };
            posKeys = { { restPos, 0.0f } };
        }
        else if (i == UPPERARM_L)
        {
            // Alza el brazo izquierdo en guardia / protección
            rotKeys = {
                { quatEuler(0.0f, 0.0f, 0.0f), 0.0f },
                { quatEuler(42.0f, 0.0f, 22.0f), maxTicks * 0.25f },
                { quatEuler(38.0f, 0.0f, 18.0f), maxTicks }
            };
            posKeys = { { restPos, 0.0f } };
        }
        else if (i == UPPERARM_R)
        {
            // Alza el brazo derecho en guardia / protección
            rotKeys = {
                { quatEuler(0.0f, 0.0f, 0.0f), 0.0f },
                { quatEuler(42.0f, 0.0f, -22.0f), maxTicks * 0.25f },
                { quatEuler(38.0f, 0.0f, -18.0f), maxTicks }
            };
            posKeys = { { restPos, 0.0f } };
        }
        else if (i == FOREARM_L || i == FOREARM_R)
        {
            // Flexión defensiva de antebrazos
            rotKeys = {
                { quatEuler(15.0f, 0.0f, 0.0f), 0.0f },
                { quatEuler(65.0f, 0.0f, 0.0f), maxTicks * 0.25f },
                { quatEuler(60.0f, 0.0f, 0.0f), maxTicks }
            };
            posKeys = { { restPos, 0.0f } };
        }
        else if (i == HEAD)
        {
            // Escaneo rápido de emergencia: mira izquierda, derecha, y al centro
            rotKeys = {
                { quatEuler(0.0f, 0.0f, 0.0f), 0.0f },
                { quatEuler(4.0f, 28.0f, 0.0f), maxTicks * 0.25f },
                { quatEuler(4.0f, -28.0f, 0.0f), maxTicks * 0.60f },
                { quatEuler(2.0f, 5.0f, 0.0f), maxTicks * 0.85f },
                { quatEuler(0.0f, 0.0f, 0.0f), maxTicks }
            };
            posKeys = { { restPos, 0.0f } };
        }
        else if (i == JAW)
        {
            // Apertura de mandíbula por sobresalto / jadeo de alarma
            rotKeys = {
                { quatEuler(0.0f, 0.0f, 0.0f), 0.0f },
                { quatEuler(-10.0f, 0.0f, 0.0f), maxTicks * 0.20f },
                { quatEuler(-6.0f, 0.0f, 0.0f), maxTicks * 0.60f },
                { quatEuler(-2.0f, 0.0f, 0.0f), maxTicks }
            };
            posKeys = { { restPos, 0.0f } };
        }
        else
        {
            posKeys = { { restPos, 0.0f } };
            rotKeys = { { quatEuler(0.0f, 0.0f, 0.0f), 0.0f } };
        }

        bones.emplace_back(name, i, posKeys, rotKeys, scaleKeys);
    }

    return std::make_shared<Animation>("Alert", maxTicks, tps, bones,
                                       HumanoidRig::createHumanoidHierarchy(),
                                       HumanoidRig::createBoneInfoMap());
}

std::shared_ptr<Animation> Animation::createSitAnimation()
{
    using namespace HumanoidJoints;

    float duration = 1.0f;
    float tps = 30.0f;
    float maxTicks = duration * tps; // 30 ticks

    std::vector<Bone> bones;
    bones.reserve(TOTAL_JOINTS);

    for (int i = 0; i < TOTAL_JOINTS; ++i)
    {
        std::string name = HumanoidJoints::getName(i);
        glm::vec3 restPos = HumanoidRig::getRestLocalPosition(i);

        std::vector<KeyPosition> posKeys;
        std::vector<KeyRotation> rotKeys;
        std::vector<KeyScale> scaleKeys = { { glm::vec3(1.0f), 0.0f } };

        if (i == PELVIS)
        {
            // Descenso y postura de asiento en carpeta o silla
            posKeys = { { restPos - glm::vec3(0.0f, 0.40f, 0.0f), 0.0f } };
            rotKeys = { { quatEuler(0.0f, 0.0f, 0.0f), 0.0f } };
        }
        else if (i == THIGH_L || i == THIGH_R)
        {
            // Muslos horizontales sobre el asiento de la carpeta
            rotKeys = { { quatEuler(82.0f, 0.0f, 0.0f), 0.0f } };
            posKeys = { { restPos, 0.0f } };
        }
        else if (i == SHIN_L || i == SHIN_R)
        {
            // Pantorrillas verticales descendentes hacia el piso
            rotKeys = { { quatEuler(-85.0f, 0.0f, 0.0f), 0.0f } };
            posKeys = { { restPos, 0.0f } };
        }
        else if (i == UPPERARM_L || i == UPPERARM_R)
        {
            // Brazos descansando sobre el pupitre/carpeta
            rotKeys = { { quatEuler(-25.0f, 0.0f, 0.0f), 0.0f } };
            posKeys = { { restPos, 0.0f } };
        }
        else if (i == FOREARM_L || i == FOREARM_R)
        {
            // Antebrazos flexionados sobre la mesa
            rotKeys = { { quatEuler(35.0f, 0.0f, 0.0f), 0.0f } };
            posKeys = { { restPos, 0.0f } };
        }
        else if (i == CHEST)
        {
            // Torso erguido atento a clase
            rotKeys = { { quatEuler(6.0f, 0.0f, 0.0f), 0.0f } };
            posKeys = { { restPos, 0.0f } };
        }
        else
        {
            posKeys = { { restPos, 0.0f } };
            rotKeys = { { quatEuler(0.0f, 0.0f, 0.0f), 0.0f } };
        }

        bones.emplace_back(name, i, posKeys, rotKeys, scaleKeys);
    }

    return std::make_shared<Animation>("Sit", maxTicks, tps, bones,
                                       HumanoidRig::createHumanoidHierarchy(),
                                       HumanoidRig::createBoneInfoMap());
}
