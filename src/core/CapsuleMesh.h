#pragma once

#include <glad/gl.h>
#include <glm/glm.hpp>
#include <vector>

// =============================================================================
// Malla 3D de Cápsula Procedural (Cuerpo cilíndrico con tapas semiesféricas)
// Representación visual antropomórfica para avatares de evacuación
// Parámetros canónicos: radio r = 0.22 m, altura total h = 1.65 m
// =============================================================================

class CapsuleMesh
{
public:
    CapsuleMesh(float radius = 0.22f, float height = 1.65f, int segments = 16, int rings = 8);
    ~CapsuleMesh();

    void draw() const;

private:
    unsigned int VAO{0};
    unsigned int VBO{0};
    unsigned int EBO{0};
    GLsizei indexCount{0};

    void generateCapsule(float radius, float height, int segments, int rings);
};
