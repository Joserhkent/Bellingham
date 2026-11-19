#pragma once

#include <glm/glm.hpp>

enum class LightingModel
{
    PHONG = 0,
    BLINN_PHONG = 1
};

enum class EmergencyState
{
    NORMAL = 0,
    ALERTA = 1,
    EVACUACION = 2,
    COMPLETADA = 3
};

struct DirectionalLight
{
    glm::vec3 direction{-0.35f, -0.85f, -0.40f};
    glm::vec3 color{1.0f, 0.98f, 0.92f};
    float ambientIntensity{0.25f};
    float diffuseIntensity{0.75f};
    float specularIntensity{0.50f};
    bool enabled{true};
};

struct PointLight
{
    glm::vec3 position{-6.0f, 1.8f, -2.0f}; // Sala 1 por defecto
    glm::vec3 color{1.0f, 0.75f, 0.35f};    // Tono cálido de iluminación interior
    float constant{1.0f};
    // Coeficientes calibrados para alcance efectivo de 25 metros (~1% de intensidad residual a d=25m)
    // Denominador = 1.0 + 0.18*(25) + 0.128*(625) = 1.0 + 4.5 + 80.0 = 85.5 -> Att = 1/85.5 ≈ 1.17%
    float linear{0.18f};
    float quadratic{0.128f};
    float radius{8.0f};                    // Radio de influencia máximo con ventana suave (windowed falloff)
    float ambientIntensity{0.15f};
    float diffuseIntensity{0.80f};
    float specularIntensity{0.60f};
    bool enabled{true};
};

struct SpotLight
{
    glm::vec3 position{0.0f, 4.0f, 4.0f};
    glm::vec3 direction{0.0f, -0.8f, -0.6f};
    glm::vec3 color{0.8f, 0.9f, 1.0f};     // Tono frío de reflector de inspección
    float cutOff{12.5f};                  // Grados
    float outerCutOff{17.5f};             // Grados
    float constant{1.0f};
    float linear{0.07f};
    float quadratic{0.017f};
    float ambientIntensity{0.05f};
    float diffuseIntensity{0.90f};
    float specularIntensity{0.80f};
    bool enabled{true};
};

struct EmergencyLighting
{
    EmergencyState state{EmergencyState::NORMAL};
    bool active{false};
    glm::vec3 color{1.0f, 0.08f, 0.04f}; // Rojo de alarma crítica
    float strobeFrequency{1.5f};          // Frecuencia <= 2.0 Hz (1.5 Hz por defecto)
    float intensity{1.2f};               // Intensidad de pico
};
