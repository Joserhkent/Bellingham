#pragma once

#include <glm/glm.hpp>
#include <glad/gl.h>

struct Material
{
    glm::vec3 ambient{0.3f, 0.3f, 0.3f};
    glm::vec3 diffuse{0.8f, 0.8f, 0.8f};
    glm::vec3 specular{0.5f, 0.5f, 0.5f};
    float shininess{32.0f};

    unsigned int diffuseMap{0};
    unsigned int specularMap{0};
    unsigned int normalMap{0};
    unsigned int roughnessMap{0};
    bool hasDiffuseMap{false};
    bool hasSpecularMap{false};
    bool hasNormalMap{false};
    bool hasRoughnessMap{false};
};
