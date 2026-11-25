#pragma once

// Pases de dibujo fuera del principal: sombras, vista cenital, uniformes de iluminación y líneas de depuración
#include "AppState.h"
#include "../core/Shader.h"
#include "../core/ShadowMap.h"

namespace app
{
    void drawLines(const std::vector<glm::vec3>& pts, const glm::vec3& color, const glm::mat4& view, const glm::mat4& proj, const Shader& s);
    void drawFrustumWireframe(const std::vector<glm::vec3>& c, const glm::vec3& eye, const glm::mat4& view, const glm::mat4& proj, const Shader& s);
    void drawEntityNormalsAndTangents(const Entity* e, const glm::mat4& view, const glm::mat4& proj, const Shader& s, bool normals, bool tangents);
    void setLightingUniforms(const Shader& s, const ShadowMap& shadowMap, const glm::mat4& lightSpace, bool blackout, bool emergencyOn,
                             const std::vector<glm::vec3>& emergencyPos, const HazardState& hz, float time, int fbW, int fbH);
    void renderShadowPass(const std::vector<Entity*>& entities, const std::vector<Avatar>& avatars, CrowdSimulator& sim, DoorSystem& doorSystem,
                          ShadowMap& shadowMap, const Shader& shader, const glm::mat4& lightSpace, int fbW, int fbH);
    void renderOverview(const std::vector<Entity*>& entities, const std::vector<Avatar>& avatars, CrowdSimulator& sim, NavMesh& nav,
                        const Shader& modelShader, const Shader& lineShader, const glm::mat4& view, const glm::mat4& projection,
                        const glm::vec3& navCenter, const glm::vec2& navHalf, int fbW, int fbH);
}
