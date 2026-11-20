#include "Camera.h"
#include <algorithm>
#include <cmath>

Camera::Camera(glm::vec3 position, glm::vec3 up, float yaw, float pitch)
    : Position(position),
      Front(glm::vec3(0.0f, 0.0f, -1.0f)),
      WorldUp(up),
      Yaw(yaw),
      Pitch(pitch),
      MovementSpeed(DEFAULT_SPEED),
      MouseSensitivity(DEFAULT_SENSITIVITY),
      FOV(DEFAULT_FOV),
      NearPlane(0.1f),
      FarPlane(100.0f),
      IsOrthographic(false),
      OrthoSize(3.0f)
{
    updateCameraVectors();
}

glm::mat4 Camera::getViewMatrix() const
{
    return glm::lookAt(Position, Position + Front, Up);
}

glm::mat4 Camera::getProjectionMatrix(float aspectRatio) const
{
    if (IsOrthographic)
    {
        float halfW = OrthoSize * aspectRatio;
        float halfH = OrthoSize;
        return glm::ortho(-halfW, halfW, -halfH, halfH, NearPlane, FarPlane);
    }
    return glm::perspective(glm::radians(FOV), aspectRatio, NearPlane, FarPlane);
}

void Camera::processKeyboard(CameraMovement direction, float deltaTime)
{
    float velocity = MovementSpeed * deltaTime;
    if (direction == CameraMovement::FORWARD)
        Position += Front * velocity;
    if (direction == CameraMovement::BACKWARD)
        Position -= Front * velocity;
    if (direction == CameraMovement::LEFT)
        Position -= Right * velocity;
    if (direction == CameraMovement::RIGHT)
        Position += Right * velocity;
    if (direction == CameraMovement::UP)
        Position += WorldUp * velocity;
    if (direction == CameraMovement::DOWN)
        Position -= WorldUp * velocity;
}

void Camera::processMouseMovement(float xoffset, float yoffset, bool constrainPitch)
{
    xoffset *= MouseSensitivity;
    yoffset *= MouseSensitivity;

    Yaw += xoffset;
    Pitch += yoffset;

    if (constrainPitch)
    {
        if (Pitch > 89.0f)
            Pitch = 89.0f;
        if (Pitch < -89.0f)
            Pitch = -89.0f;
    }

    updateCameraVectors();
}

void Camera::processMouseScroll(float yoffset)
{
    FOV -= yoffset;
    if (FOV < 1.0f)
        FOV = 1.0f;
    if (FOV > 90.0f)
        FOV = 90.0f;
}

void Camera::updateFollow(const glm::vec3& targetPos, float distance, float height,
                          const CameraObstacleQuery& obstacleQuery, float deltaTime)
{
    // Limitar pitch vertical para vista orbital de 3ra persona cómoda (-65° a +25°)
    Pitch = std::clamp(Pitch, -65.0f, 25.0f);
    updateCameraVectors();

    // Punto focal en el pecho/cabeza del avatar (e.g. 1.40m sobre el piso si height=2.0m)
    glm::vec3 lookTarget = targetPos + glm::vec3(0.0f, height * 0.70f, 0.0f);
    glm::vec3 camDir = -Front; // Vector hacia atrás (donde se ubica la cámara respecto al avatar)

    float targetDistance = distance;

    if (obstacleQuery)
    {
        // Sistema SpringArm con detección de oclusión por sondas volumétricas (GTA 5 / Unreal Engine)
        // Lanza un haz de sondas volumétricas para proteger el volumen de la cámara contra paredes, esquinas y techos
        const float probeRadius = 0.16f;
        const glm::vec3 probeOffsets[5] = {
            glm::vec3(0.0f),                     // Sonda central principal
            Up * (probeRadius * 0.75f),          // Sonda superior (protección de techos y vigas)
            -Up * (probeRadius * 0.50f),         // Sonda inferior (protección contra escalones)
            Right * probeRadius,                 // Sonda lateral derecha (marcos de puertas / esquinas)
            -Right * probeRadius                 // Sonda lateral izquierda
        };

        float minHitT = distance;
        bool hitObstacle = false;

        for (int i = 0; i < 5; ++i)
        {
            glm::vec3 probeOrigin = lookTarget + probeOffsets[i];
            Ray ray(probeOrigin, camDir);
            float tHit = 0.0f;
            glm::vec3 hitPt(0.0f);

            if (obstacleQuery(ray, tHit, hitPt))
            {
                // Ignorar impactos a quemarropa (< 0.25m) contra el propio modelo del avatar
                if (tHit > 0.25f && tHit < minHitT)
                {
                    minHitT = tHit;
                    hitObstacle = true;
                }
            }
        }

        if (hitObstacle)
        {
            // Margen de seguridad (0.22 m) superior a NearPlane (0.10 m) para garantizar
            // que los planos de recorte de la cámara nunca penetren el interior de muros o techos
            const float wallMargin = 0.22f;
            targetDistance = std::max(0.40f, minHitT - wallMargin);
        }
    }

    // Dinámica SpringArm tipo GTA V:
    // - Compresión inmediata al detectar un obstáculo (evita atravesar paredes en 0 fotogramas)
    // - Descompresión suave con amortiguamiento exponencial al salir a espacio despejado
    if (targetDistance < currentFollowDistance)
    {
        currentFollowDistance = targetDistance;
    }
    else
    {
        float lerpRate = 1.0f - std::exp(-8.0f * std::max(0.001f, deltaTime));
        currentFollowDistance = glm::mix(currentFollowDistance, targetDistance, lerpRate);
    }

    Position = lookTarget + camDir * currentFollowDistance;
}

void Camera::updateFollow(const glm::vec3& targetPos, float targetYaw, float distance, float height)
{
    // Versión de compatibilidad
    (void)targetYaw;
    updateFollow(targetPos, distance, height, nullptr, 0.016f);
}

void Camera::updateOrbital(const glm::vec3& pivot, float distance)
{
    orbitPivot = pivot;
    orbitDistance = std::max(distance, 0.5f);
    Position = orbitPivot - Front * orbitDistance;
}

void Camera::setCenital(const glm::vec3& center, float height, float orthoSize)
{
    Position = center + glm::vec3(0.0f, height, 0.01f);
    Yaw = -90.0f;
    Pitch = -89.9f;
    IsOrthographic = true;
    OrthoSize = orthoSize;
    updateCameraVectors();
}

void Camera::setInspection(const glm::vec3& targetPos, float distance)
{
    orbitPivot = targetPos;
    orbitDistance = distance;
    Position = orbitPivot + glm::vec3(distance * 0.7f, distance * 0.5f, distance * 0.7f);
    Front = glm::normalize(orbitPivot - Position);
    Yaw = glm::degrees(std::atan2(Front.z, Front.x));
    Pitch = glm::degrees(std::asin(Front.y));
    updateCameraVectors();
}

void Camera::reset(glm::vec3 position, float yaw, float pitch)
{
    Position = position;
    Yaw = yaw;
    Pitch = pitch;
    FOV = DEFAULT_FOV;
    updateCameraVectors();
}

void Camera::updateCameraVectors()
{
    glm::vec3 front;
    front.x = cos(glm::radians(Yaw)) * cos(glm::radians(Pitch));
    front.y = sin(glm::radians(Pitch));
    front.z = sin(glm::radians(Yaw)) * cos(glm::radians(Pitch));
    Front = glm::normalize(front);

    Right = glm::normalize(glm::cross(Front, WorldUp));
    Up = glm::normalize(glm::cross(Right, Front));
}
