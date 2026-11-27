#include "Animator.h"
#include <cmath>
#include <algorithm>
#include <glm/gtc/matrix_transform.hpp>

Animator::Animator()
    : m_FinalBoneMatrices(100, glm::mat4(1.0f))
{
}

Animator::Animator(std::shared_ptr<Animation> animation)
    : m_CurrentAnimation(animation),
      m_FinalBoneMatrices(100, glm::mat4(1.0f))
{
    if (m_CurrentAnimation)
    {
        updateAnimation(0.0f);
    }
}

void Animator::playAnimation(std::shared_ptr<Animation> animation, float blendDuration)
{
    if (!animation || animation == m_CurrentAnimation) return;

    if (m_CurrentAnimation && blendDuration > 0.0f)
    {
        m_PreviousAnimation = m_CurrentAnimation;
        m_PreviousTime = m_CurrentTime;
        m_BlendDuration = blendDuration;
        m_BlendTimer = 0.0f;
        m_BlendFactor = 0.0f;
        m_IsBlending = true;
    }
    else
    {
        m_IsBlending = false;
        m_PreviousAnimation = nullptr;
    }

    m_CurrentAnimation = animation;
    m_CurrentTime = 0.0f;
}

std::string Animator::getCurrentClipName() const
{
    if (m_CurrentAnimation) return m_CurrentAnimation->getName();
    return "None";
}

void Animator::updateAnimation(float dt)
{
    if (!m_CurrentAnimation)
    {
        std::fill(m_FinalBoneMatrices.begin(), m_FinalBoneMatrices.end(), glm::mat4(1.0f));
        return;
    }

    // Actualización de tiempos
    float tickDelta = m_CurrentAnimation->getTicksPerSecond() * dt * m_PlaybackSpeed;
    m_CurrentTime += tickDelta;

    float duration = m_CurrentAnimation->getDuration();
    if (duration > 0.0f)
    {
        if (m_IsLooping)
        {
            m_CurrentTime = std::fmod(m_CurrentTime, duration);
        }
        else if (m_CurrentTime > duration)
        {
            m_CurrentTime = duration;
        }
    }

    // Gestión de transición suave (cross-fade / blend)
    if (m_IsBlending && m_PreviousAnimation)
    {
        m_BlendTimer += dt;
        m_BlendFactor = std::clamp(m_BlendTimer / m_BlendDuration, 0.0f, 1.0f);

        float prevTickDelta = m_PreviousAnimation->getTicksPerSecond() * dt * m_PlaybackSpeed;
        m_PreviousTime += prevTickDelta;
        float prevDuration = m_PreviousAnimation->getDuration();
        if (prevDuration > 0.0f)
        {
            m_PreviousTime = std::fmod(m_PreviousTime, prevDuration);
        }

        if (m_BlendFactor >= 1.0f)
        {
            m_IsBlending = false;
            m_PreviousAnimation = nullptr;
        }
    }

    calculateBoneTransform(&m_CurrentAnimation->getRootNode(), glm::mat4(1.0f));
}

void Animator::reevaluate()
{
    if (m_CurrentAnimation) calculateBoneTransform(&m_CurrentAnimation->getRootNode(), glm::mat4(1.0f));
}

void Animator::calculateBoneTransform(const AssimpNodeData* node, const glm::mat4& parentTransform)
{
    if (!node || !m_CurrentAnimation) return;

    const std::string& nodeName = node->name;
    glm::mat4 nodeTransform = node->transformation;

    const Bone* currentBone = m_CurrentAnimation->findBone(nodeName);

    if (m_IsBlending && m_PreviousAnimation)
    {
        const Bone* prevBone = m_PreviousAnimation->findBone(nodeName);

        if (currentBone && prevBone)
        {
            glm::vec3 posA = prevBone->getInterpolatedPosition(m_PreviousTime);
            glm::quat rotA = prevBone->getInterpolatedRotation(m_PreviousTime);
            glm::vec3 scaleA = prevBone->getInterpolatedScale(m_PreviousTime);

            glm::vec3 posB = currentBone->getInterpolatedPosition(m_CurrentTime);
            glm::quat rotB = currentBone->getInterpolatedRotation(m_CurrentTime);
            glm::vec3 scaleB = currentBone->getInterpolatedScale(m_CurrentTime);

            glm::vec3 blendedPos = glm::mix(posA, posB, m_BlendFactor);
            glm::quat blendedRot = glm::normalize(glm::slerp(rotA, rotB, m_BlendFactor));
            glm::vec3 blendedScale = glm::mix(scaleA, scaleB, m_BlendFactor);

            nodeTransform = glm::translate(glm::mat4(1.0f), blendedPos) *
                            glm::toMat4(blendedRot) *
                            glm::scale(glm::mat4(1.0f), blendedScale);
        }
        else if (currentBone)
        {
            nodeTransform = glm::translate(glm::mat4(1.0f), currentBone->getInterpolatedPosition(m_CurrentTime)) *
                            glm::toMat4(currentBone->getInterpolatedRotation(m_CurrentTime)) *
                            glm::scale(glm::mat4(1.0f), currentBone->getInterpolatedScale(m_CurrentTime));
        }
    }
    else
    {
        if (currentBone)
        {
            nodeTransform = glm::translate(glm::mat4(1.0f), currentBone->getInterpolatedPosition(m_CurrentTime)) *
                            glm::toMat4(currentBone->getInterpolatedRotation(m_CurrentTime)) *
                            glm::scale(glm::mat4(1.0f), currentBone->getInterpolatedScale(m_CurrentTime));
        }
    }

    if (!extraRotation.empty())
    {
        const auto e = extraRotation.find(nodeName);
        if (e != extraRotation.end())
        {
            const glm::vec3 pivot(nodeTransform[3]);
            nodeTransform = glm::translate(glm::mat4(1.0f), pivot) * glm::toMat4(e->second) *
                            glm::translate(glm::mat4(1.0f), -pivot) * nodeTransform;
        }
    }
    glm::mat4 globalTransformation = parentTransform * nodeTransform;
    if (!offsetBone.empty() && nodeName == offsetBone) globalTransformation = glm::translate(glm::mat4(1.0f), offset) * globalTransformation;

    const auto& boneInfoMap = m_CurrentAnimation->getBoneIDMap();
    auto it = boneInfoMap.find(nodeName);
    if (it != boneInfoMap.end())
    {
        int index = it->second.id;
        if (index >= 0 && index < static_cast<int>(m_FinalBoneMatrices.size()))
        {
            // Matriz final de skinning = Global Transform * Inverse Bind Pose
            m_FinalBoneMatrices[index] = globalTransformation * it->second.offset;
        }
    }

    for (const auto& child : node->children)
    {
        calculateBoneTransform(&child, globalTransformation);
    }
}
