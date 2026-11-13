#pragma once

#include <glm/glm.hpp>
#include <algorithm>
#include <limits>
#include <vector>

struct AABB
{
    glm::vec3 min;
    glm::vec3 max;

    AABB()
        : min(std::numeric_limits<float>::max()),
          max(std::numeric_limits<float>::lowest())
    {
    }

    AABB(const glm::vec3& minPoint, const glm::vec3& maxPoint)
        : min(minPoint), max(maxPoint)
    {
    }

    bool isValid() const
    {
        return min.x <= max.x && min.y <= max.y && min.z <= max.z;
    }

    void expand(const glm::vec3& p)
    {
        min.x = std::min(min.x, p.x);
        min.y = std::min(min.y, p.y);
        min.z = std::min(min.z, p.z);

        max.x = std::max(max.x, p.x);
        max.y = std::max(max.y, p.y);
        max.z = std::max(max.z, p.z);
    }

    void expand(const AABB& other)
    {
        if (!other.isValid()) return;
        expand(other.min);
        expand(other.max);
    }

    glm::vec3 getCenter() const
    {
        return (min + max) * 0.5f;
    }

    glm::vec3 getSize() const
    {
        return max - min;
    }

    bool contains(const glm::vec3& p) const
    {
        return p.x >= min.x && p.x <= max.x &&
               p.y >= min.y && p.y <= max.y &&
               p.z >= min.z && p.z <= max.z;
    }

    // Transforma los 8 vértices del AABB por una matriz 4x4 y calcula la nueva caja envolvente
    AABB transform(const glm::mat4& m) const
    {
        if (!isValid()) return *this;

        glm::vec3 corners[8] = {
            glm::vec3(min.x, min.y, min.z),
            glm::vec3(max.x, min.y, min.z),
            glm::vec3(min.x, max.y, min.z),
            glm::vec3(max.x, max.y, min.z),
            glm::vec3(min.x, min.y, max.z),
            glm::vec3(max.x, min.y, max.z),
            glm::vec3(min.x, max.y, max.z),
            glm::vec3(max.x, max.y, max.z)
        };

        AABB result;
        for (int i = 0; i < 8; ++i)
        {
            glm::vec4 transformed = m * glm::vec4(corners[i], 1.0f);
            if (std::abs(transformed.w) > 1e-6f)
            {
                result.expand(glm::vec3(transformed) / transformed.w);
            }
            else
            {
                result.expand(glm::vec3(transformed));
            }
        }
        return result;
    }

    // Algoritmo de intersección Ray-AABB (Slab Method de Kay-Kajiya / Smits)
    // Retorna true si hay impacto y escribe la distancia tHit en el rayo
    bool intersectRay(const glm::vec3& rayOrigin, const glm::vec3& rayDir, float& tHit, float tMinLimit = 0.0f, float tMaxLimit = 1e9f) const
    {
        float tmin = tMinLimit;
        float tmax = tMaxLimit;

        for (int i = 0; i < 3; ++i)
        {
            float invD = 1.0f / (std::abs(rayDir[i]) > 1e-8f ? rayDir[i] : (rayDir[i] >= 0.0f ? 1e-8f : -1e-8f));
            float t0 = (min[i] - rayOrigin[i]) * invD;
            float t1 = (max[i] - rayOrigin[i]) * invD;

            if (invD < 0.0f)
                std::swap(t0, t1);

            tmin = std::max(tmin, t0);
            tmax = std::min(tmax, t1);

            if (tmax < tmin)
                return false;
        }

        tHit = tmin;
        return true;
    }
};
