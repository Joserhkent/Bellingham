#include "Bone.h"
#include <algorithm>
#include <cassert>

namespace
{
    inline glm::vec3 toGlmVec3(const aiVector3D& v)
    {
        return glm::vec3(v.x, v.y, v.z);
    }

    inline glm::quat toGlmQuat(const aiQuaternion& q)
    {
        return glm::quat(q.w, q.x, q.y, q.z);
    }
}

Bone::Bone(const std::string& name, int ID, const aiNodeAnim* channel)
    : m_Name(name), m_ID(ID), m_LocalTransform(1.0f)
{
    if (channel)
    {
        for (unsigned int i = 0; i < channel->mNumPositionKeys; ++i)
        {
            m_Positions.push_back({
                toGlmVec3(channel->mPositionKeys[i].mValue),
                static_cast<float>(channel->mPositionKeys[i].mTime)
            });
        }

        for (unsigned int i = 0; i < channel->mNumRotationKeys; ++i)
        {
            m_Rotations.push_back({
                toGlmQuat(channel->mRotationKeys[i].mValue),
                static_cast<float>(channel->mRotationKeys[i].mTime)
            });
        }

        for (unsigned int i = 0; i < channel->mNumScalingKeys; ++i)
        {
            m_Scales.push_back({
                toGlmVec3(channel->mScalingKeys[i].mValue),
                static_cast<float>(channel->mScalingKeys[i].mTime)
            });
        }
    }
}

Bone::Bone(const std::string& name, int ID,
           const std::vector<KeyPosition>& positions,
           const std::vector<KeyRotation>& rotations,
           const std::vector<KeyScale>& scales)
    : m_Name(name), m_ID(ID), m_LocalTransform(1.0f),
      m_Positions(positions), m_Rotations(rotations), m_Scales(scales)
{
}

void Bone::update(float animationTime)
{
    glm::mat4 translation = interpolatePosition(animationTime);
    glm::mat4 rotation = interpolateRotation(animationTime);
    glm::mat4 scale = interpolateScaling(animationTime);
    m_LocalTransform = translation * rotation * scale;
}

int Bone::getPositionIndex(float animationTime) const
{
    if (m_Positions.empty()) return -1;
    for (size_t index = 0; index < m_Positions.size() - 1; ++index)
    {
        if (animationTime < m_Positions[index + 1].timeStamp)
            return static_cast<int>(index);
    }
    return static_cast<int>(m_Positions.size() - 2);
}

int Bone::getRotationIndex(float animationTime) const
{
    if (m_Rotations.empty()) return -1;
    for (size_t index = 0; index < m_Rotations.size() - 1; ++index)
    {
        if (animationTime < m_Rotations[index + 1].timeStamp)
            return static_cast<int>(index);
    }
    return static_cast<int>(m_Rotations.size() - 2);
}

int Bone::getScaleIndex(float animationTime) const
{
    if (m_Scales.empty()) return -1;
    for (size_t index = 0; index < m_Scales.size() - 1; ++index)
    {
        if (animationTime < m_Scales[index + 1].timeStamp)
            return static_cast<int>(index);
    }
    return static_cast<int>(m_Scales.size() - 2);
}

float Bone::getScaleFactor(float lastTimeStamp, float nextTimeStamp, float animationTime) const
{
    float diff = nextTimeStamp - lastTimeStamp;
    if (diff <= 1e-6f) return 0.0f;
    return std::clamp((animationTime - lastTimeStamp) / diff, 0.0f, 1.0f);
}

glm::vec3 Bone::getInterpolatedPosition(float animationTime) const
{
    if (m_Positions.empty()) return glm::vec3(0.0f);
    if (m_Positions.size() == 1) return m_Positions[0].position;

    int p0Index = getPositionIndex(animationTime);
    if (p0Index < 0) return m_Positions[0].position;
    int p1Index = p0Index + 1;
    float factor = getScaleFactor(m_Positions[p0Index].timeStamp, m_Positions[p1Index].timeStamp, animationTime);
    return glm::mix(m_Positions[p0Index].position, m_Positions[p1Index].position, factor);
}

glm::quat Bone::getInterpolatedRotation(float animationTime) const
{
    if (m_Rotations.empty()) return glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    if (m_Rotations.size() == 1) return glm::normalize(m_Rotations[0].orientation);

    int r0Index = getRotationIndex(animationTime);
    if (r0Index < 0) return glm::normalize(m_Rotations[0].orientation);
    int r1Index = r0Index + 1;
    float factor = getScaleFactor(m_Rotations[r0Index].timeStamp, m_Rotations[r1Index].timeStamp, animationTime);
    glm::quat finalRot = glm::slerp(m_Rotations[r0Index].orientation, m_Rotations[r1Index].orientation, factor);
    return glm::normalize(finalRot);
}

glm::vec3 Bone::getInterpolatedScale(float animationTime) const
{
    if (m_Scales.empty()) return glm::vec3(1.0f);
    if (m_Scales.size() == 1) return m_Scales[0].scale;

    int s0Index = getScaleIndex(animationTime);
    if (s0Index < 0) return m_Scales[0].scale;
    int s1Index = s0Index + 1;
    float factor = getScaleFactor(m_Scales[s0Index].timeStamp, m_Scales[s1Index].timeStamp, animationTime);
    return glm::mix(m_Scales[s0Index].scale, m_Scales[s1Index].scale, factor);
}

glm::mat4 Bone::interpolatePosition(float animationTime) const
{
    return glm::translate(glm::mat4(1.0f), getInterpolatedPosition(animationTime));
}

glm::mat4 Bone::interpolateRotation(float animationTime) const
{
    return glm::toMat4(getInterpolatedRotation(animationTime));
}

glm::mat4 Bone::interpolateScaling(float animationTime) const
{
    return glm::scale(glm::mat4(1.0f), getInterpolatedScale(animationTime));
}
