#pragma once

#include <glm/glm.hpp>
#include <string>
#include "../core/Ray.h"
#include "../core/Shader.h"

class Entity;

enum class GizmoType
{
    None = 0,
    Translate = 1,
    Rotate = 2,
    Scale = 3
};

enum class GizmoAxis
{
    None = 0,
    X = 1,
    Y = 2,
    Z = 3
};

class Gizmo
{
public:
    GizmoType type{GizmoType::Translate};
    GizmoAxis hoveredAxis{GizmoAxis::None};
    GizmoAxis activeAxis{GizmoAxis::None};
    bool isDragging{false};
    float axisLength{2.0f};

    // Matriz de transformación 4x4 aplicada en el fotograma actual y su explicación matemática
    glm::mat4 lastAppliedMatrix{1.0f};
    std::string mathExplanation{"Matriz identidad I (sin transformación activa)"};

    Gizmo();
    ~Gizmo();
    void cleanup();

    // Renderizado 3D de los ejes y aros del gizmo en la posición del pivot
    void draw(const glm::mat4& view, const glm::mat4& proj, const glm::vec3& pivot, const Shader& lineShader) const;

    // Prueba analítica de ray casting contra los ejes utilizando distancia mínima entre dos rectas 3D
    GizmoAxis intersectRay(const Ray& mouseRay, const glm::vec3& pivot, float& outParam) const;

    // Actualización de arrastre e interacción con la entidad seleccionada
    bool updateInteraction(const Ray& mouseRay, Entity* targetEntity, bool isMouseDown);

    void resetInteraction();

private:
    unsigned int VAO{0};
    unsigned int VBO{0};
    bool isInitialized{false};

    float dragInitialParam{0.0f};
    glm::vec3 initialEntityPos{0.0f};
    glm::vec3 initialEntityRot{0.0f};
    glm::vec3 initialEntityScale{1.0f};
    glm::vec3 dragPivot{0.0f};

    void setupBuffers();
};
