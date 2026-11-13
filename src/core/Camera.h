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

// Valores iniciales y predeterminados para la cámara de la escena
constexpr glm::vec3 SCENE_CAMERA_POS = glm::vec3(0.0f, 6.0f, 15.0f);
constexpr float SCENE_CAMERA_YAW = -90.0f;
constexpr float SCENE_CAMERA_PITCH = -20.0f;

const glm::vec3 DEFAULT_CAMERA_POS = SCENE_CAMERA_POS;
constexpr float DEFAULT_YAW = SCENE_CAMERA_YAW;
constexpr float DEFAULT_PITCH = SCENE_CAMERA_PITCH;
constexpr float DEFAULT_SPEED = 4.0f;
constexpr float DEFAULT_SENSITIVITY = 0.1f;
constexpr float DEFAULT_FOV = 45.0f;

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

    Camera(glm::vec3 position = SCENE_CAMERA_POS,
           glm::vec3 up = glm::vec3(0.0f, 1.0f, 0.0f),
           float yaw = SCENE_CAMERA_YAW,
           float pitch = SCENE_CAMERA_PITCH);

    glm::mat4 getViewMatrix() const;
    glm::mat4 getProjectionMatrix(float aspectRatio) const;

    void processKeyboard(CameraMovement direction, float deltaTime);
    void processMouseMovement(float xoffset, float yoffset, bool constrainPitch = true);
    void processMouseScroll(float yoffset);

    void reset(glm::vec3 position = SCENE_CAMERA_POS,
               float yaw = SCENE_CAMERA_YAW,
               float pitch = SCENE_CAMERA_PITCH);

    void updateCameraVectors();
};
