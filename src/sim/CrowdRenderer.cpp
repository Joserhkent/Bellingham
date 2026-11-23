#include "CrowdRenderer.h"

#include "CrowdAgent.h"
#include "../anim/Animator.h"
#include "../core/Model.h"
#include "../core/Shader.h"
#include "../nav/Avatar.h"

#include <glm/gtc/matrix_transform.hpp>

#include <array>
#include <cmath>
#include <filesystem>
#include <string>

CrowdRenderer::CrowdRenderer() = default;
CrowdRenderer::~CrowdRenderer() = default;

bool CrowdRenderer::load()
{
    m_variants.clear();
    for (const char* member : { "joserh", "jean", "joaquin", "alex", "arnold" })
        for (int v = 0; v < 2; ++v)
        {
            const std::string path = std::string("assets/avatars/crowd/crowd_") + member + "_" + std::to_string(v) + ".glb";
            if (!std::filesystem::exists(path)) continue;
            Variant var;
            var.model = std::make_shared<Model>(path);
            if (!var.model->hasAnimation("walk") || !var.model->hasAnimation("idle")) continue;
            Avatar::relaxArms(*var.model);   // misma corrección de brazos que los integrantes
            for (int p = 0; p < kWalkPhases; ++p)
            {
                auto a = std::make_unique<Animator>();
                a->playAnimation(var.model->getAnimation("walk"), 0.0f);
                // desfase: cada grupo arranca en otro punto del ciclo de paso
                a->updateAnimation(0.37f * static_cast<float>(p) + 0.11f * static_cast<float>(m_variants.size()));
                var.walk.push_back(std::move(a));
            }
            var.idle = std::make_unique<Animator>();
            var.idle->playAnimation(var.model->getAnimation("idle"), 0.0f);
            var.idle->updateAnimation(0.5f * static_cast<float>(m_variants.size()));
            m_variants.push_back(std::move(var));
        }
    return ready();
}

void CrowdRenderer::update(float dt)
{
    for (auto& v : m_variants)
    {
        for (auto& w : v.walk) w->updateAnimation(dt);
        v.idle->updateAnimation(dt);
    }
}

void CrowdRenderer::draw(const Shader& shader, const std::vector<CrowdAgent>& agents, const std::vector<int>& toDraw, float alpha, bool shadow) const
{
    if (!ready()) return;
    if (m_yaw.size() != agents.size()) m_yaw.assign(agents.size(), 0.0f);

    // Agrupar por (variante, clip/fase)
    const int clipsPerVariant = kWalkPhases + 1;
    std::vector<std::vector<int>> groups(m_variants.size() * clipsPerVariant);
    for (int idx : toDraw)
    {
        const CrowdAgent& a = agents[idx];
        const int variant = (a.id * 7 + 3) % static_cast<int>(m_variants.size());
        const float speed = std::hypot(a.velocity.x, a.velocity.z);
        const bool lying = a.state == AgentState::Incapacitated;
        const int clip = (speed > 0.15f && !lying) ? (a.id % kWalkPhases) : kWalkPhases;
        groups[variant * clipsPerVariant + clip].push_back(idx);
        if (speed > 0.15f)   // mirar hacia donde camina (los GLB miran a -Z), con giro suave
        {
            const float target = std::atan2(-a.velocity.x, -a.velocity.z);
            float d = target - m_yaw[idx];
            while (d > glm::pi<float>()) d -= glm::two_pi<float>();
            while (d < -glm::pi<float>()) d += glm::two_pi<float>();
            m_yaw[idx] += d * 0.25f;
        }
    }

    if (!shadow)
    {
        shader.setBool("isSelected", false);
        shader.setVec3("tintColor", glm::vec3(1.0f));
        shader.setVec3("material.ambient", glm::vec3(0.35f));
        shader.setVec3("material.diffuse", glm::vec3(0.85f));
        shader.setVec3("material.specular", glm::vec3(0.25f));
        shader.setFloat("material.shininess", 24.0f);
        shader.setBool("hasSpecularMap", false);
        shader.setBool("hasNormalMap", false);
        shader.setBool("hasRoughnessMap", false);
    }
    shader.setBool("u_HasAnimation", true);
    static std::array<std::string, 100> boneNames = [] {
        std::array<std::string, 100> n;
        for (size_t i = 0; i < n.size(); ++i) n[i] = "finalBonesMatrices[" + std::to_string(i) + "]";
        return n;
    }();
    for (size_t g = 0; g < groups.size(); ++g)
    {
        if (groups[g].empty()) continue;
        const Variant& var = m_variants[g / clipsPerVariant];
        const int clip = static_cast<int>(g % clipsPerVariant);
        const Animator& anim = clip < kWalkPhases ? *var.walk[clip] : *var.idle;
        const auto& bones = anim.getFinalBoneMatrices();
        for (size_t i = 0; i < bones.size() && i < boneNames.size(); ++i) shader.setMat4(boneNames[i], bones[i]);
        for (int idx : groups[g])
        {
            const CrowdAgent& a = agents[idx];
            const float h = 0.94f + 0.12f * static_cast<float>((a.id * 37) % 11) / 10.0f;   // estaturas variadas
            glm::mat4 m = glm::translate(glm::mat4(1.0f), a.renderPosition(alpha));
            m = glm::rotate(m, m_yaw[idx], glm::vec3(0, 1, 0));
            if (a.state == AgentState::Incapacitated)
            {
                // tendido en el piso
                m = glm::translate(m, glm::vec3(0.0f, 0.14f, 0.0f));
                m = glm::rotate(m, glm::half_pi<float>(), glm::vec3(1, 0, 0));
            }
            shader.setMat4("model", glm::scale(m, glm::vec3(h)));
            var.model->draw(shader);
        }
    }
    shader.setBool("u_HasAnimation", false);
}
