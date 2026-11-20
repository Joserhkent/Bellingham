#pragma once

#include <vector>
#include <string>
#include <memory>
#include <glm/glm.hpp>
#include "Animation.h"
#include "AnimData.h"

class Animator
{
public:
    Animator();
    explicit Animator(std::shared_ptr<Animation> animation);
    ~Animator() = default;

    void updateAnimation(float dt);
    void playAnimation(std::shared_ptr<Animation> animation, float blendDuration = 0.20f);

    const std::vector<glm::mat4>& getFinalBoneMatrices() const { return m_FinalBoneMatrices; }
    std::string getCurrentClipName() const;
    float getCurrentTime() const { return m_CurrentTime; }
    float getPlaybackSpeed() const { return m_PlaybackSpeed; }
    void setPlaybackSpeed(float speed) { m_PlaybackSpeed = speed; }
    void setLooping(bool loop) { m_IsLooping = loop; }
    bool isLooping() const { return m_IsLooping; }

private:
    void calculateBoneTransform(const AssimpNodeData* node, const glm::mat4& parentTransform);

    std::shared_ptr<Animation> m_CurrentAnimation{ nullptr };
    std::shared_ptr<Animation> m_PreviousAnimation{ nullptr };
    float m_CurrentTime{ 0.0f };
    float m_PreviousTime{ 0.0f };
    float m_PlaybackSpeed{ 1.0f };
    bool m_IsLooping{ true };
    bool m_IsPlaying{ true };

    // Suavizado / Cross-fading entre animaciones
    bool m_IsBlending{ false };
    float m_BlendTimer{ 0.0f };
    float m_BlendDuration{ 0.20f };
    float m_BlendFactor{ 1.0f };

    std::vector<glm::mat4> m_FinalBoneMatrices;
};
