#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/matrix_inverse.hpp>

struct Ray
{
    glm::vec3 origin;
    glm::vec3 direction; // Vector normalizado

    Ray() : origin(0.0f), direction(0.0f, 0.0f, -1.0f) {}
    Ray(const glm::vec3& orig, const glm::vec3& dir)
        : origin(orig), direction(glm::normalize(dir)) {}

    glm::vec3 getPoint(float t) const
    {
        return origin + direction * t;
    }

    // Reconstruye un rayo en espacio de mundo a partir de las coordenadas del cursor en la ventana
    // utilizando las matrices inversas P^-1 y V^-1
    static Ray fromScreen(double mouseX, double mouseY,
                          int screenWidth, int screenHeight,
                          const glm::mat4& view,
                          const glm::mat4& projection)
    {
        if (screenWidth <= 0 || screenHeight <= 0)
            return Ray();

        // 1. Coordenadas de Ventana a Coordenadas Normalizadas de Dispositivo (NDC: [-1, 1])
        float x_ndc = (2.0f * static_cast<float>(mouseX)) / static_cast<float>(screenWidth) - 1.0f;
        float y_ndc = 1.0f - (2.0f * static_cast<float>(mouseY)) / static_cast<float>(screenHeight);

        // 2. Coordenadas homogéneas en los planos cercano (-1) y lejano (+1) de recorte
        glm::vec4 clipNear = glm::vec4(x_ndc, y_ndc, -1.0f, 1.0f);
        glm::vec4 clipFar  = glm::vec4(x_ndc, y_ndc,  1.0f, 1.0f);

        // 3. Matriz inversa combinada de Proyección y Vista: (P * V)^-1 = V^-1 * P^-1
        glm::mat4 invPV = glm::inverse(projection * view);

        glm::vec4 worldNear = invPV * clipNear;
        glm::vec4 worldFar  = invPV * clipFar;

        // 4. División de perspectiva
        if (std::abs(worldNear.w) > 1e-6f) worldNear /= worldNear.w;
        if (std::abs(worldFar.w)  > 1e-6f) worldFar  /= worldFar.w;

        glm::vec3 rayOrig = glm::vec3(worldNear);
        glm::vec3 rayDir  = glm::normalize(glm::vec3(worldFar - worldNear));

        return Ray(rayOrig, rayDir);
    }
};
