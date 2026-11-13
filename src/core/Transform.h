#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

class Transform
{
public:
    glm::vec3 Position;
    glm::vec3 Rotation; // En grados: (Pitch, Yaw, Roll) o (X, Y, Z)
    glm::vec3 Scale;

    Transform(glm::vec3 position = glm::vec3(0.0f),
              glm::vec3 rotation = glm::vec3(0.0f),
              glm::vec3 scale = glm::vec3(1.0f));

    glm::mat4 getModelMatrix() const;
    void reset();
};
