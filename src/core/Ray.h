#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <cmath>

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

    // Reconstruye un rayo en espacio de mundo a partir de las coordenadas del cursor en la ventana (coordenadas de pantalla del sistema operativo)
    // utilizando las dimensiones de ventana (glfwGetWindowSize) y las matrices inversas P^-1 y V^-1
    static Ray fromScreen(double mouseX, double mouseY,
                          int windowWidth, int windowHeight,
                          const glm::mat4& view,
                          const glm::mat4& projection)
    {
        if (windowWidth <= 0 || windowHeight <= 0)
            return Ray();

        // 1. Coordenadas de Ventana a Coordenadas Normalizadas de Dispositivo (NDC: [-1, 1])
        float x_ndc = (2.0f * static_cast<float>(mouseX)) / static_cast<float>(windowWidth) - 1.0f;
        float y_ndc = 1.0f - (2.0f * static_cast<float>(mouseY)) / static_cast<float>(windowHeight);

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

    // Algoritmo Möller-Trumbore para intersección Rayo-Triángulo
    // Retorna true si hay impacto a una distancia t > tMin y calcula coordenadas baricéntricas u, v
    static bool intersectTriangle(const glm::vec3& orig, const glm::vec3& dir,
                                  const glm::vec3& v0, const glm::vec3& v1, const glm::vec3& v2,
                                  float& t, float& u, float& v, float tMin = 1e-4f)
    {
        const float EPSILON = 1e-7f;
        glm::vec3 edge1 = v1 - v0;
        glm::vec3 edge2 = v2 - v0;
        glm::vec3 pvec = glm::cross(dir, edge2);
        float det = glm::dot(edge1, pvec);

        // Si det está cerca de cero, el rayo es paralelo al plano del triángulo
        if (std::abs(det) < EPSILON)
            return false;

        float invDet = 1.0f / det;
        glm::vec3 tvec = orig - v0;
        u = glm::dot(tvec, pvec) * invDet;
        if (u < 0.0f || u > 1.0f)
            return false;

        glm::vec3 qvec = glm::cross(tvec, edge1);
        v = glm::dot(dir, qvec) * invDet;
        if (v < 0.0f || (u + v) > 1.0f)
            return false;

        t = glm::dot(edge2, qvec) * invDet;
        return (t > tMin);
    }
};
