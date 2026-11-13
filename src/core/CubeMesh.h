#pragma once

#include <glad/gl.h>
#include <glm/glm.hpp>
#include <vector>

class CubeMesh
{
public:
    CubeMesh();
    ~CubeMesh();

    void draw() const;

    // Retorna los 8 vértices canónicos únicos del cubo en coordenadas locales
    static const std::vector<glm::vec3>& getUniqueVertices();

private:
    unsigned int VAO;
    unsigned int VBO;
    void setupMesh();
};
