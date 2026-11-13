#pragma once

#include <glad/gl.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "Shader.h"
#include "AABB.h"

class AABBRenderer
{
public:
    AABBRenderer();
    ~AABBRenderer();

    void draw(const AABB& aabb, const Shader& lineShader, const glm::vec3& color = glm::vec3(1.0f, 0.9f, 0.2f)) const;

private:
    unsigned int VAO;
    unsigned int VBO;
    unsigned int EBO;

    void setupBuffers();
};
