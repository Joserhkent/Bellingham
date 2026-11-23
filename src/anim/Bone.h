#pragma once

#include <string>
#include <vector>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/quaternion.hpp>
#include <assimp/scene.h>

struct KeyPosition
{
    glm::vec3 position{ 0.0f };
    float timeStamp{ 0.0f };
};

struct KeyRotation
{
    glm::quat orientation{ 1.0f, 0.0f, 0.0f, 0.0f };
    float timeStamp{ 0.0f };
};

struct KeyScale
{
    glm::vec3 scale{ 1.0f };
    float timeStamp{ 0.0f };
};

class Bone
{
public:
    Bone(const std::string& name, int ID, const aiNodeAnim* channel);
    Bone(const std::string& name, int ID,
         const std::vector<KeyPosition>& positions,
         const std::vector<KeyRotation>& rotations,
         const std::vector<KeyScale>& scales);

    void update(float animationTime);

    const glm::mat4& getLocalTransform() const { return m_LocalTransform; }
    const std::string& getBoneName() const { return m_Name; }
    int getBoneID() const { return m_ID; }

    int getPositionIndex(float animationTime) const;
    int getRotationIndex(float animationTime) const;
    int getScaleIndex(float animationTime) const;

    glm::vec3 getInterpolatedPosition(float animationTime) const;
    glm::quat getInterpolatedRotation(float animationTime) const;
    glm::vec3 getInterpolatedScale(float animationTime) const;
    // Refleja las rotaciones adelante/atrás (z -> -z en el espacio del padre): R' = S R S, S = diag(1,1,-1)
    void premultiplyRotations(const glm::quat& q)
    {
        for (auto& k : m_Rotations) k.orientation = glm::normalize(q * k.orientation);
    }
    void mirrorRotationsFrontBack()
    {
        for (auto& k : m_Rotations) { k.orientation.x = -k.orientation.x; k.orientation.y = -k.orientation.y; }
    }

private:
    float getScaleFactor(float lastTimeStamp, float nextTimeStamp, float animationTime) const;
    glm::mat4 interpolatePosition(float animationTime) const;
    glm::mat4 interpolateRotation(float animationTime) const;
    glm::mat4 interpolateScaling(float animationTime) const;

    std::string m_Name;
    int m_ID{ -1 };
    glm::mat4 m_LocalTransform{ 1.0f };

    std::vector<KeyPosition> m_Positions;
    std::vector<KeyRotation> m_Rotations;
    std::vector<KeyScale> m_Scales;
};
