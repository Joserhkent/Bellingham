#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

enum class CameraMovement
{
    FORWARD,
    BACKWARD,
    LEFT,
    RIGHT,
    UP,
    DOWN
};

// Valores predeterminados de la cámara
const glm::vec3 DEFAULT_CAMERA_POS = glm::vec3(0.0f, 1.5f, 4.0f);
const float DEFAULT_YAW = -90.0f;
const float DEFAULT_PITCH = 0.0f;
const float DEFAULT_SPEED = 3.5f;
const float DEFAULT_SENSITIVITY = 0.1f;
const float DEFAULT_FOV = 45.0f;

class Camera
{
public:
    // Atributos de cámara
    glm::vec3 Position;
    glm::vec3 Front;
    glm::vec3 Up;
    glm::vec3 Right;
    glm::vec3 WorldUp;

    // Ángulos de Euler
    float Yaw;
    float Pitch;

    // Opciones de cámara
    float MovementSpeed;
    float MouseSensitivity;
    float FOV;
    float NearPlane;
    float FarPlane;
    bool IsOrthographic;
    float OrthoSize;

    Camera(glm::vec3 position = DEFAULT_CAMERA_POS,
           glm::vec3 up = glm::vec3(0.0f, 1.0f, 0.0f),
           float yaw = DEFAULT_YAW,
           float pitch = DEFAULT_PITCH);

    glm::mat4 getViewMatrix() const;
    glm::mat4 getProjectionMatrix(float aspectRatio) const;

    void processKeyboard(CameraMovement direction, float deltaTime);
    void processMouseMovement(float xoffset, float yoffset, bool constrainPitch = true);
    void processMouseScroll(float yoffset);

    void reset(glm::vec3 position = DEFAULT_CAMERA_POS,
               float yaw = DEFAULT_YAW,
               float pitch = DEFAULT_PITCH);

    void updateCameraVectors();
};
