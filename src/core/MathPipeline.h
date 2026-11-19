#pragma once

#include <vector>
#include <string>
#include <cmath>
#include <glm/glm.hpp>

struct ClippingPlanes
{
    bool clippedLeft{false};
    bool clippedRight{false};
    bool clippedBottom{false};
    bool clippedTop{false};
    bool clippedNear{false};
    bool clippedFar{false};

    bool isClipped() const
    {
        return clippedLeft || clippedRight || clippedBottom || clippedTop || clippedNear || clippedFar;
    }
};

struct VertexPipelineData
{
    glm::vec4 p_local;
    glm::vec4 p_world;
    glm::vec4 p_view;
    glm::vec4 p_clip;
    glm::vec3 p_ndc;
    glm::vec3 p_window;
    bool isInsideFrustum;
    ClippingPlanes planes;
};

class MathPipeline
{
public:
    static VertexPipelineData computeStages(
        const glm::vec3& localPos,
        const glm::mat4& model,
        const glm::mat4& view,
        const glm::mat4& projection,
        int windowWidth,
        int windowHeight,
        int viewportX = 0,
        int viewportY = 0)
    {
        VertexPipelineData data;

        // 1. Coordenadas Locales (homogéneas con w = 1.0)
        data.p_local = glm::vec4(localPos, 1.0f);

        // 2. Coordenadas de Mundo: p_mundo = M * p_local
        data.p_world = model * data.p_local;

        // 3. Coordenadas de Vista / Cámara: p_vista = V * p_mundo
        data.p_view = view * data.p_world;

        // 4. Coordenadas de Recorte (Clip): p_clip = P * p_vista
        data.p_clip = projection * data.p_view;

        // 5. Coordenadas Normalizadas de Dispositivo (NDC): p_ndc = p_clip / w_clip
        if (std::abs(data.p_clip.w) > 1e-6f)
        {
            data.p_ndc = glm::vec3(data.p_clip) / data.p_clip.w;
        }
        else
        {
            data.p_ndc = glm::vec3(0.0f);
        }

        // 6. Coordenadas de Ventana (Window / Screen Coordinates):
        // x_win = (x_ndc + 1) * 0.5 * width + x_viewport
        // y_win = (y_ndc + 1) * 0.5 * height + y_viewport
        // z_win = (z_ndc + 1) * 0.5 * (farVal - nearVal) + nearVal (con rango [0, 1])
        data.p_window.x = (data.p_ndc.x + 1.0f) * 0.5f * static_cast<float>(windowWidth) + static_cast<float>(viewportX);
        data.p_window.y = (data.p_ndc.y + 1.0f) * 0.5f * static_cast<float>(windowHeight) + static_cast<float>(viewportY);
        data.p_window.z = (data.p_ndc.z + 1.0f) * 0.5f;

        // Evaluación de clipping plano a plano en espacio de recorte (Clip Space)
        // Condición canónica de inclusión: -w <= coord <= w
        float w = data.p_clip.w;
        data.planes.clippedLeft   = (data.p_clip.x < -w);
        data.planes.clippedRight  = (data.p_clip.x >  w);
        data.planes.clippedBottom = (data.p_clip.y < -w);
        data.planes.clippedTop    = (data.p_clip.y >  w);
        data.planes.clippedNear   = (data.p_clip.z < -w);
        data.planes.clippedFar    = (data.p_clip.z >  w);

        // Prueba de frustum en NDC ([-1, 1] en cada eje)
        data.isInsideFrustum = !data.planes.isClipped();

        return data;
    }

    // Calcula los 8 vértices en espacio de mundo del frustum de la cámara desproyectando los vértices canónicos de NDC
    static std::vector<glm::vec3> computeFrustumCorners(const glm::mat4& view, const glm::mat4& projection)
    {
        glm::mat4 invPV = glm::inverse(projection * view);
        std::vector<glm::vec3> corners(8);
        const glm::vec4 ndc[8] = {
            {-1.0f, -1.0f, -1.0f, 1.0f}, // 0: Near Bottom-Left
            { 1.0f, -1.0f, -1.0f, 1.0f}, // 1: Near Bottom-Right
            { 1.0f,  1.0f, -1.0f, 1.0f}, // 2: Near Top-Right
            {-1.0f,  1.0f, -1.0f, 1.0f}, // 3: Near Top-Left
            {-1.0f, -1.0f,  1.0f, 1.0f}, // 4: Far Bottom-Left
            { 1.0f, -1.0f,  1.0f, 1.0f}, // 5: Far Bottom-Right
            { 1.0f,  1.0f,  1.0f, 1.0f}, // 6: Far Top-Right
            {-1.0f,  1.0f,  1.0f, 1.0f}  // 7: Far Top-Left
        };

        for (int i = 0; i < 8; ++i)
        {
            glm::vec4 p = invPV * ndc[i];
            if (std::abs(p.w) > 1e-6f)
            {
                corners[i] = glm::vec3(p) / p.w;
            }
            else
            {
                corners[i] = glm::vec3(p);
            }
        }
        return corners;
    }

    // Cálculo analítico del punto más cercano entre dos rectas 3D (Rayo del ratón vs Eje del Gizmo)
    // R1(t) = P1 + t * D1,  R2(s) = P2 + s * D2
    static bool closestPointsBetweenLines(
        const glm::vec3& p1, const glm::vec3& d1,
        const glm::vec3& p2, const glm::vec3& d2,
        glm::vec3& outPt1, glm::vec3& outPt2,
        float& outT, float& outS)
    {
        glm::vec3 w0 = p1 - p2;
        float a = glm::dot(d1, d1);
        float b = glm::dot(d1, d2);
        float c = glm::dot(d2, d2);
        float d = glm::dot(d1, w0);
        float e = glm::dot(d2, w0);

        float denom = a * c - b * b;
        if (std::abs(denom) < 1e-6f)
        {
            // Rectas paralelas o casi paralelas
            return false;
        }

        outT = (b * e - c * d) / denom;
        outS = (a * e - b * d) / denom;

        outPt1 = p1 + outT * d1;
        outPt2 = p2 + outS * d2;
        return true;
    }
};
