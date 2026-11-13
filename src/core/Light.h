#pragma once

#include <glm/glm.hpp>

enum class LightingModel
{
    PHONG = 0,
    BLINN_PHONG = 1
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
    glm::vec3 position{-6.0f, 1.8f, -2.0f}; // Ubicada en Sala 1
    glm::vec3 color{1.0f, 0.75f, 0.35f}; // Tono cálido de iluminación interior
    float constant{1.0f};
    // Coeficientes estándar Ogre3D/LearnOpenGL para alcance efectivo de ~50 metros
    float linear{0.09f};
    float quadratic{0.032f};
    float ambientIntensity{0.15f};
    float diffuseIntensity{0.80f};
    float specularIntensity{0.60f};
    bool enabled{true};
};

struct SpotLight
{
    glm::vec3 position{0.0f, 4.0f, 4.0f};
    glm::vec3 direction{0.0f, -0.8f, -0.6f};
    glm::vec3 color{0.8f, 0.9f, 1.0f}; // Tono frío de reflector de inspección
    float cutOff{12.5f};      // Grados
    float outerCutOff{17.5f}; // Grados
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
    bool active{false};
    glm::vec3 color{1.0f, 0.08f, 0.04f}; // Rojo de alarma crítica
    float strobeFrequency{1.5f};          // Frecuencia <= 2.0 Hz (1.5 Hz por defecto)
    float intensity{1.2f};               // Intensidad de pico
};
