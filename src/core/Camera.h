#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <functional>
#include "Ray.h"

// Función de consulta de colisión / oclusión para el SpringArm (GTA 5 / Unreal Engine)
using CameraObstacleQuery = std::function<bool(const Ray& ray, float& tHit, glm::vec3& hitPoint)>;

enum class CameraMovement
{
    FORWARD,
    BACKWARD,
    LEFT,
    RIGHT,
    UP,
    DOWN
};

enum class CameraMode
{
    LIBRE = 0,
    ORBITAL = 1,
    SEGUIMIENTO = 2,
    CENITAL = 3,
    INSPECCION = 4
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
    CameraMode mode{CameraMode::LIBRE};
    int followAvatarIndex{0};
    float currentFollowDistance{3.8f};   // distancia real este fotograma (se acorta ante muros)
    float desiredFollowDistance{3.8f};   // distancia elegida por el usuario (rueda del ratón); a ella se vuelve
    glm::vec3 orbitPivot{0.0f, 1.0f, 0.0f};
    float orbitDistance{8.0f};

    Camera(glm::vec3 position = SCENE_CAMERA_POS,
           glm::vec3 up = glm::vec3(0.0f, 1.0f, 0.0f),
           float yaw = SCENE_CAMERA_YAW,
           float pitch = SCENE_CAMERA_PITCH);

    glm::mat4 getViewMatrix() const;
    glm::mat4 getProjectionMatrix(float aspectRatio) const;

    void updateFollow(const glm::vec3& targetPos, float distance = 3.8f, float height = 2.0f,
                      const CameraObstacleQuery& obstacleQuery = nullptr, float deltaTime = 0.016f);
    void updateFollow(const glm::vec3& targetPos, float targetYaw, float distance, float height);
    void updateOrbital(const glm::vec3& pivot, float distance);
    void setCenital(const glm::vec3& center = glm::vec3(0.0f), float height = 25.0f, float orthoSize = 16.0f);
    void setInspection(const glm::vec3& targetPos, float distance = 5.0f);

    void processKeyboard(CameraMovement direction, float deltaTime);
    void processMouseMovement(float xoffset, float yoffset, bool constrainPitch = true);
    void processMouseScroll(float yoffset);

    void reset(glm::vec3 position = SCENE_CAMERA_POS,
               float yaw = SCENE_CAMERA_YAW,
               float pitch = SCENE_CAMERA_PITCH);

    void updateCameraVectors();
};
