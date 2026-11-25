#include "SceneRenderer.h"

#include "../core/Frustum.h"
#include "../core/MathPipeline.h"

#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <cmath>

namespace app
{
    // -------------------------------------------------------------------- utilidades de dibujo de depuración
    void drawLines(const std::vector<glm::vec3>& pts, const glm::vec3& color, const glm::mat4& view, const glm::mat4& proj, const Shader& s)
    {
        static unsigned int vao = 0, vbo = 0;
        if (pts.empty()) return;
        if (!vao)
        {
            glGenVertexArrays(1, &vao);
            glGenBuffers(1, &vbo);
            glBindVertexArray(vao);
            glBindBuffer(GL_ARRAY_BUFFER, vbo);
            glEnableVertexAttribArray(0);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(glm::vec3), nullptr);
        }
        s.use();
        s.setMat4("view", view);
        s.setMat4("projection", proj);
        s.setMat4("model", glm::mat4(1.0f));
        s.setVec3("lineColor", color);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(pts.size() * sizeof(glm::vec3)), pts.data(), GL_DYNAMIC_DRAW);
        glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(pts.size()));
        glBindVertexArray(0);
    }

    void drawFrustumWireframe(const std::vector<glm::vec3>& c, const glm::vec3& eye, const glm::mat4& view, const glm::mat4& proj, const Shader& s)
    {
        if (c.size() < 8) return;
        drawLines({ c[0], c[1], c[1], c[2], c[2], c[3], c[3], c[0] }, glm::vec3(0, 1, 1), view, proj, s);
        drawLines({ c[4], c[5], c[5], c[6], c[6], c[7], c[7], c[4] }, glm::vec3(1, 0.2f, 1), view, proj, s);
        drawLines({ c[0], c[4], c[1], c[5], c[2], c[6], c[3], c[7], eye, c[0], eye, c[1], eye, c[2], eye, c[3] }, glm::vec3(1, 0.95f, 0.15f), view, proj, s);
    }

    void drawEntityNormalsAndTangents(const Entity* e, const glm::mat4& view, const glm::mat4& proj, const Shader& s, bool normals, bool tangents)
    {
        if (!e) return;
        const glm::mat4 M = e->getWorldMatrix();
        const glm::mat3 N = glm::mat3(glm::transpose(glm::inverse(M)));
        std::vector<glm::vec3> nl, tl;
        auto add = [&](const glm::vec3& p, const glm::vec3& n, const glm::vec3& t) {
            const glm::vec3 pw = glm::vec3(M * glm::vec4(p, 1.0f));
            if (normals) { nl.push_back(pw); nl.push_back(pw + glm::normalize(N * n) * 0.45f); }
            if (tangents) { tl.push_back(pw); tl.push_back(pw + glm::normalize(glm::vec3(M * glm::vec4(t, 0.0f))) * 0.45f); }
        };
        if (e->cubeMesh)
            for (const auto& v : CubeMesh::getUniqueVertices()) add(v, glm::normalize(v), glm::vec3(1, 0, 0));
        else if (e->model)
            for (const auto& mesh : e->model->meshes)
            {
                const size_t step = std::max<size_t>(1, mesh.vertices.size() / 40);
                for (size_t i = 0; i < mesh.vertices.size(); i += step) add(mesh.vertices[i].Position, mesh.vertices[i].Normal, mesh.vertices[i].Tangent);
            }
        drawLines(nl, glm::vec3(0.1f, 0.95f, 0.95f), view, proj, s);
        drawLines(tl, glm::vec3(1.0f, 0.55f, 0.1f), view, proj, s);
    }

    void setLightingUniforms(const Shader& s, const ShadowMap& shadowMap, const glm::mat4& lightSpace, bool blackout, bool emergencyOn,
                             const std::vector<glm::vec3>& emergencyPos, const HazardState& hz, float time, int fbW, int fbH)
    {
        s.setMat4("lightSpaceMatrix", lightSpace);
        s.setBool("u_HideRoof", hideRoof);
        s.setInt("u_LightingModel", lightingModel == LightingModel::PHONG ? 0 : 1);
        s.setBool("u_ShadowsEnabled", shadowMap.enabled);
        s.setFloat("u_ShadowBias", shadowMap.bias);
        s.setBool("u_Blackout", blackout);
        s.setBool("u_GammaCorrection", true);
        s.setInt("u_ToneMap", g_pDisplay ? g_pDisplay->toneMap : 1);
        s.setFloat("u_Exposure", g_pDisplay ? g_pDisplay->exposureEV : 1.3f);
        s.setBool("u_EmergencyActive", emergency.active);
        s.setVec3("u_EmergencyColor", emergency.color);
        s.setFloat("u_EmergencyStrobeFreq", emergency.strobeFrequency);
        s.setFloat("u_EmergencyIntensity", emergency.intensity * 0.12f);   // destello de la sirena, sin teñir todo el edificio
        s.setFloat("u_Time", time);
        s.setVec3("dirLight.direction", dirLight.direction);
        s.setVec3("dirLight.color", dirLight.color);
        s.setFloat("dirLight.ambientIntensity", dirLight.ambientIntensity);
        s.setFloat("dirLight.diffuseIntensity", dirLight.diffuseIntensity);
        s.setFloat("dirLight.specularIntensity", dirLight.specularIntensity);
        s.setBool("dirLight.enabled", dirLight.enabled);
        s.setInt("u_NumPointLights", static_cast<int>(std::min<size_t>(4, pointLights.size())));
        for (size_t i = 0; i < pointLights.size() && i < 4; ++i)
        {
            const std::string b = "pointLights[" + std::to_string(i) + "].";
            const auto& L = pointLights[i];
            s.setVec3(b + "position", L.position);
            s.setVec3(b + "color", L.color);
            s.setFloat(b + "constant", L.constant);
            s.setFloat(b + "linear", L.linear);
            s.setFloat(b + "quadratic", L.quadratic);
            s.setFloat(b + "radius", L.radius);
            s.setFloat(b + "ambientIntensity", L.ambientIntensity);
            s.setFloat(b + "diffuseIntensity", L.diffuseIntensity);
            s.setFloat(b + "specularIntensity", L.specularIntensity);
            s.setBool(b + "enabled", L.enabled);
        }
        s.setVec2("u_Resolution", glm::vec2(static_cast<float>(fbW), static_cast<float>(fbH)));
        s.setBool("u_VignetteEnabled", enableVignette);
        // Linterna: el shader convierte grados con cos(radians()); aquí se pasan grados
        s.setVec3("spotLight.position", spotLight.position);
        s.setVec3("spotLight.direction", spotLight.direction);
        s.setVec3("spotLight.color", spotLight.color);
        s.setFloat("spotLight.cutOff", spotLight.cutOff);
        s.setFloat("spotLight.outerCutOff", spotLight.outerCutOff);
        s.setFloat("spotLight.constant", spotLight.constant);
        s.setFloat("spotLight.linear", spotLight.linear);
        s.setFloat("spotLight.quadratic", spotLight.quadratic);
        s.setFloat("spotLight.ambientIntensity", spotLight.ambientIntensity);
        s.setFloat("spotLight.diffuseIntensity", spotLight.diffuseIntensity);
        s.setFloat("spotLight.specularIntensity", spotLight.specularIntensity);
        s.setBool("spotLight.enabled", spotLight.enabled);
        s.setBool("u_EmergencyLightsOn", emergencyOn);
        s.setInt("u_NumEmergencyLights", static_cast<int>(std::min<size_t>(12, emergencyPos.size())));
        for (size_t i = 0; i < emergencyPos.size() && i < 12; ++i) s.setVec3("u_EmergencyLightPos[" + std::to_string(i) + "]", emergencyPos[i]);
        s.setVec3("u_EmergencyLightColor", glm::vec3(0.95f, 1.0f, 0.92f));
        s.setBool("u_SmokeActive", hz.fireActive);
        s.setVec3("u_SmokeOrigin", hz.fireOrigin);
        s.setFloat("u_SmokeRadius", hz.smokeRadius);
        s.setFloat("u_SmokeOtherFloors", hz.smokeOtherFloors);
        s.setFloat("u_SmokeExtinction", 0.35f);   // visibilidad ≈ 3/σ ≈ 8 m en humo denso (Jin 1978, señal reflectante)
    }

    // Pase 1: mapa de sombras (capa estática en caché + personajes cada fotograma)
    void renderShadowPass(const std::vector<Entity*>& entities, const std::vector<Avatar>& avatars, CrowdSimulator& sim, DoorSystem& doorSystem,
                          ShadowMap& shadowMap, const Shader& shader, const glm::mat4& lightSpace, int fbW, int fbH)
    {
        shader.use();
        shader.setMat4("lightSpaceMatrix", lightSpace);
        shader.setBool("u_HasAnimation", false);
        // El edificio y las entidades estáticas se rasterizan solo si cambió la luz o alguna entidad se
        // movió (gizmo / inspector); antes costaba ~14 ms por fotograma repetir siempre lo mismo
        static std::vector<float> s_shadowKey;
        std::vector<float> key(glm::value_ptr(lightSpace), glm::value_ptr(lightSpace) + 16);
        for (auto* e : entities)
        {
            const glm::mat4 m = e->getWorldMatrix();
            key.insert(key.end(), glm::value_ptr(m), glm::value_ptr(m) + 16);
        }
        for (const auto& l : doorSystem.leaves) key.push_back(l.currentAngle);   // puertas: solo al girar
        if (!shadowMap.staticValid || key != s_shadowKey)
        {
            shadowMap.bindStaticForWriting();
            for (auto* e : entities)
            {
                shader.setMat4("model", e->getWorldMatrix());
                if (e->model) e->model->draw(shader);
                else if (e->cubeMesh) e->cubeMesh->draw();
            }
            doorSystem.drawShadow(shader);
            shadowMap.staticValid = true;
            s_shadowKey = std::move(key);
        }
        shadowMap.bindForWritingFromStatic();
        for (const auto& av : avatars) av.drawShadow(shader);
        if (showCrowd) sim.draw(shader, false, true);
        shadowMap.unbindWriting(fbW, fbH);
    }

    // Pase 3: vista cenital con el frustum de la cámara principal (encuadrada sobre el edificio real)
    void renderOverview(const std::vector<Entity*>& entities, const std::vector<Avatar>& avatars, CrowdSimulator& sim, NavMesh& nav,
                        const Shader& modelShader, const Shader& lineShader, const glm::mat4& view, const glm::mat4& projection,
                        const glm::vec3& navCenter, const glm::vec2& navHalf, int fbW, int fbH)
    {
        const int pipW = fbW / 3, pipH = fbH / 3, pipX = fbW - pipW - 20, pipY = fbH - pipH - 20;
        // La vista cenital se dibuja en una textura propia a 10 Hz y cada fotograma solo se copia a pantalla:
        // repintar el edificio entero aquí costaba ~12 ms por fotograma
        static GLuint pipFBO = 0, pipColor = 0, pipDepth = 0;
        static int pipFboW = 0, pipFboH = 0;
        static float pipTimer = 1e9f;
        if (pipW != pipFboW || pipH != pipFboH)
        {
            if (!pipFBO) { glGenFramebuffers(1, &pipFBO); glGenRenderbuffers(1, &pipColor); glGenRenderbuffers(1, &pipDepth); }
            glBindRenderbuffer(GL_RENDERBUFFER, pipColor);
            glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, std::max(1, pipW), std::max(1, pipH));
            glBindRenderbuffer(GL_RENDERBUFFER, pipDepth);
            glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, std::max(1, pipW), std::max(1, pipH));
            glBindFramebuffer(GL_FRAMEBUFFER, pipFBO);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, pipColor);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, pipDepth);
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            pipFboW = pipW; pipFboH = pipH; pipTimer = 1e9f;
        }
        pipTimer += deltaTime;
        if (pipTimer >= 0.1f)
        {
        pipTimer = 0.0f;
        glBindFramebuffer(GL_FRAMEBUFFER, pipFBO);
        glViewport(0, 0, pipW, pipH);
        glClearColor(0.04f, 0.05f, 0.08f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        const float pipAspect = pipH > 0 ? static_cast<float>(pipW) / static_cast<float>(pipH) : 1.0f;
        const float halfH = std::max(navHalf.y, navHalf.x / pipAspect);
        const glm::mat4 cenView = glm::lookAt(glm::vec3(navCenter.x, 45.0f, navCenter.z), glm::vec3(navCenter.x, 0.0f, navCenter.z), glm::vec3(0, 0, -1));
        const glm::mat4 cenProj = glm::ortho(-halfH * pipAspect, halfH * pipAspect, -halfH, halfH, 0.1f, 120.0f);
        modelShader.use();
        modelShader.setMat4("view", cenView);
        modelShader.setMat4("projection", cenProj);
        modelShader.setVec3("viewPos", glm::vec3(navCenter.x, 45.0f, navCenter.z));
        modelShader.setBool("u_SmokeActive", false);
        modelShader.setBool("u_HideRoof", true);
        for (auto* e : entities) e->draw(modelShader);
        for (const auto& av : avatars) av.draw(modelShader);
        if (showCrowd) sim.draw(modelShader, false);   // ya animada en el pase principal (antes iba al doble)
        sim.drawHazards(modelShader);
        glDisable(GL_DEPTH_TEST);
        drawFrustumWireframe(MathPipeline::computeFrustumCorners(view, projection), camera.Position, cenView, cenProj, lineShader);
        nav.draw(cenView, cenProj, lineShader, sim.activePaths(), false);
        glEnable(GL_DEPTH_TEST);
        }
        glBindFramebuffer(GL_READ_FRAMEBUFFER, pipFBO);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
        glBlitFramebuffer(0, 0, pipW, pipH, pipX, pipY, pipX + pipW, pipY + pipH, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, fbW, fbH);
    }
}
