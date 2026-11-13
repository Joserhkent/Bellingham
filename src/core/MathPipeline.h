#pragma once

#include <glm/glm.hpp>
#include <string>

struct VertexPipelineData
{
    glm::vec4 p_local;
    glm::vec4 p_world;
    glm::vec4 p_view;
    glm::vec4 p_clip;
    glm::vec3 p_ndc;
    glm::vec3 p_window;
    bool isInsideFrustum;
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

        // Prueba de frustum en NDC ([-1, 1] en cada eje)
        data.isInsideFrustum = (data.p_ndc.x >= -1.0f && data.p_ndc.x <= 1.0f &&
                                data.p_ndc.y >= -1.0f && data.p_ndc.y <= 1.0f &&
                                data.p_ndc.z >= -1.0f && data.p_ndc.z <= 1.0f);

        return data;
    }
};
