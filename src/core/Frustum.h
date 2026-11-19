#pragma once
/**
 * Frustum.h
 * Implementación de Frustum Culling basada en el artículo de LearnOpenGL:
 * "Frustum Culling" por Six Jonathan (Septiembre 2021)
 * https://learnopengl.com/Guest-Articles/2021/Scene/Frustum-Culling
 * Licencia: Creative Commons Attribution-NonCommercial 4.0 International (CC BY-NC 4.0)
 * https://creativecommons.org/licenses/by-nc/4.0/
 */

#include <glm/glm.hpp>
#include "AABB.h"

struct Plane
{
    glm::vec3 normal{0.0f, 1.0f, 0.0f};
    float distance{0.0f}; // Distancia con signo desde el origen

    Plane() = default;
    Plane(const glm::vec3& p1, const glm::vec3& norm)
        : normal(glm::normalize(norm)),
          distance(-glm::dot(normal, p1))
    {
    }

    Plane(float a, float b, float c, float d)
    {
        float len = glm::length(glm::vec3(a, b, c));
        if (len > 1e-6f)
        {
            normal = glm::vec3(a, b, c) / len;
            distance = d / len;
        }
    }

    float getSignedDistanceToPlane(const glm::vec3& point) const
    {
        return glm::dot(normal, point) + distance;
    }
};

struct Frustum
{
    Plane topFace;
    Plane bottomFace;
    Plane rightFace;
    Plane leftFace;
    Plane farFace;
    Plane nearFace;

    // Extracción analítica de los 6 planos del Frustum a partir de la matriz View-Projection
    // Método clásico de Gribb-Hartmann documentado en LearnOpenGL
    static Frustum createFrustumFromMatrix(const glm::mat4& mat)
    {
        Frustum frustum;

        // Plano Izquierdo: row4 + row1
        frustum.leftFace = Plane(
            mat[0][3] + mat[0][0],
            mat[1][3] + mat[1][0],
            mat[2][3] + mat[2][0],
            mat[3][3] + mat[3][0]
        );

        // Plano Derecho: row4 - row1
        frustum.rightFace = Plane(
            mat[0][3] - mat[0][0],
            mat[1][3] - mat[1][0],
            mat[2][3] - mat[2][0],
            mat[3][3] - mat[3][0]
        );

        // Plano Inferior: row4 + row2
        frustum.bottomFace = Plane(
            mat[0][3] + mat[0][1],
            mat[1][3] + mat[1][1],
            mat[2][3] + mat[2][1],
            mat[3][3] + mat[3][1]
        );

        // Plano Superior: row4 - row2
        frustum.topFace = Plane(
            mat[0][3] - mat[0][1],
            mat[1][3] - mat[1][1],
            mat[2][3] - mat[2][1],
            mat[3][3] - mat[3][1]
        );

        // Plano Cercano (Near): row4 + row3
        frustum.nearFace = Plane(
            mat[0][3] + mat[0][2],
            mat[1][3] + mat[1][2],
            mat[2][3] + mat[2][2],
            mat[3][3] + mat[3][2]
        );

        // Plano Lejano (Far): row4 - row3
        frustum.farFace = Plane(
            mat[0][3] - mat[0][2],
            mat[1][3] - mat[1][2],
            mat[2][3] - mat[2][2],
            mat[3][3] - mat[3][2]
        );

        return frustum;
    }

    // Comprueba si una caja AABB está dentro o interseca el Frustum (prueba con p-vertex)
    // Retorna true si está visible, false si está completamente descartada fuera de algún plano
    bool isBoxVisible(const AABB& aabb) const
    {
        if (!aabb.isValid()) return false;

        const Plane* planes[6] = {
            &leftFace, &rightFace, &bottomFace, &topFace, &nearFace, &farFace
        };

        for (int i = 0; i < 6; ++i)
        {
            const Plane& p = *planes[i];

            // Vértice extremo de la caja más alejado en la dirección de la normal del plano (P-vertex)
            glm::vec3 pVertex = aabb.min;
            if (p.normal.x >= 0) pVertex.x = aabb.max.x;
            if (p.normal.y >= 0) pVertex.y = aabb.max.y;
            if (p.normal.z >= 0) pVertex.z = aabb.max.z;

            // Si el p-vertex está detrás del plano, toda la caja está fuera del frustum
            if (p.getSignedDistanceToPlane(pVertex) < 0.0f)
            {
                return false; // Culled (Descartado)
            }
        }

        return true; // Visible o intersección
    }
};

// Estadísticas de Frustum Culling para inspección y métricas
struct CullStatistics
{
    size_t processedCPU{0};
    size_t sentToGPU{0};
    size_t culledEntities{0};
};
