#pragma once

#include <string>
#include <vector>
#include <unordered_map>
#include <memory>
#include <glm/glm.hpp>
#include "AnimData.h"
#include "Bone.h"

class Model;

class Animation
{
public:
    Animation() = default;
    Animation(const std::string& name, float duration, float ticksPerSecond,
              const std::vector<Bone>& bones,
              const AssimpNodeData& rootNode,
              const std::unordered_map<std::string, BoneInfo>& boneInfoMap);

    // Constructor directo desde estructura aiAnimation de Assimp
    Animation(const aiAnimation* animation,
              const std::unordered_map<std::string, BoneInfo>& boneInfoMap,
              const AssimpNodeData& rootNode);

    // Carga de archivo de animación independiente mediante Assimp (FBX, glTF, DAE)
    Animation(const std::string& animationPath, Model* model);

    ~Animation() = default;

    const Bone* findBone(const std::string& name) const;
    Bone* findBone(const std::string& name);

    float getTicksPerSecond() const { return m_TicksPerSecond; }
    float getDuration() const { return m_Duration; }
    const std::string& getName() const { return m_Name; }
    const AssimpNodeData& getRootNode() const { return m_RootNode; }
    const std::unordered_map<std::string, BoneInfo>& getBoneIDMap() const { return m_BoneInfoMap; }
    const std::vector<Bone>& getBones() const { return m_Bones; }

    // Generadores procedurales de clips para los 22 huesos anatómicos
    static std::shared_ptr<Animation> createIdleAnimation();
    static std::shared_ptr<Animation> createWalkAnimation();
    static std::shared_ptr<Animation> createTurnAnimation();
    static std::shared_ptr<Animation> createAlertAnimation();
    static std::shared_ptr<Animation> createSitAnimation();

private:
    std::string m_Name{ "Default" };
    float m_Duration{ 0.0f };
    float m_TicksPerSecond{ 25.0f };
    std::vector<Bone> m_Bones;
    AssimpNodeData m_RootNode;
    std::unordered_map<std::string, BoneInfo> m_BoneInfoMap;
};
