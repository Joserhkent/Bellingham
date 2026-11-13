#pragma once

#include <glad/gl.h>
#include <glm/glm.hpp>
#include <vector>
#include "Ray.h"

class CubeMesh
{
public:
    CubeMesh();
    ~CubeMesh();

    void draw() const;
    bool intersectRayTriangles(const Ray& worldRay, const glm::mat4& modelMatrix, float& tHit, glm::vec3& hitPoint) const;

    // Retorna los 8 vértices canónicos únicos del cubo en coordenadas locales
    static const std::vector<glm::vec3>& getUniqueVertices();

private:
    unsigned int VAO;
    unsigned int VBO;
    void setupMesh();
};
