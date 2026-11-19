#include "Gizmo.h"
#include <glad/gl.h>
#include <glm/gtc/matrix_transform.hpp>
#include <cmath>
#include <vector>
#include "../core/Entity.h"
#include "../core/MathPipeline.h"

Gizmo::Gizmo()
{
}

void Gizmo::cleanup()
{
    if (VAO != 0)
    {
        glDeleteVertexArrays(1, &VAO);
        VAO = 0;
    }
    if (VBO != 0)
    {
        glDeleteBuffers(1, &VBO);
        VBO = 0;
    }
    isInitialized = false;
}

Gizmo::~Gizmo()
{
    cleanup();
}

void Gizmo::setupBuffers()
{
    if (isInitialized) return;

    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);

    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(glm::vec3), (void*)0);

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);

    isInitialized = true;
}

void Gizmo::resetInteraction()
{
    isDragging = false;
    activeAxis = GizmoAxis::None;
    hoveredAxis = GizmoAxis::None;
    lastAppliedMatrix = glm::mat4(1.0f);
    mathExplanation = "Matriz identidad I (sin transformación activa)";
}

GizmoAxis Gizmo::intersectRay(const Ray& mouseRay, const glm::vec3& pivot, float& outParam) const
{
    if (type == GizmoType::None) return GizmoAxis::None;

    const glm::vec3 axes[3] = {
        glm::vec3(1.0f, 0.0f, 0.0f), // X
        glm::vec3(0.0f, 1.0f, 0.0f), // Y
        glm::vec3(0.0f, 0.0f, 1.0f)  // Z
    };

    if (type == GizmoType::Translate || type == GizmoType::Scale)
    {
        float bestDist = 1e9f;
        GizmoAxis bestAxis = GizmoAxis::None;
        float bestS = 0.0f;

        const float THRESHOLD = 0.35f;

        for (int i = 0; i < 3; ++i)
        {
            glm::vec3 ptRay, ptAxis;
            float tRay = 0.0f, sAxis = 0.0f;
            if (MathPipeline::closestPointsBetweenLines(mouseRay.origin, mouseRay.direction,
                                                       pivot, axes[i],
                                                       ptRay, ptAxis, tRay, sAxis))
            {
                if (tRay > 0.1f && sAxis >= 0.1f && sAxis <= (axisLength + 0.3f))
                {
                    float d = glm::distance(ptRay, ptAxis);
                    if (d < THRESHOLD && d < bestDist)
                    {
                        bestDist = d;
                        bestAxis = static_cast<GizmoAxis>(i + 1);
                        bestS = sAxis;
                    }
                }
            }
        }

        if (bestAxis != GizmoAxis::None)
        {
            outParam = bestS;
            return bestAxis;
        }
    }
    else if (type == GizmoType::Rotate)
    {
        // Intersección con planos ortogonales X, Y, Z en el pivot
        float bestDist = 1e9f;
        GizmoAxis bestAxis = GizmoAxis::None;
        float bestAngle = 0.0f;

        for (int i = 0; i < 3; ++i)
        {
            glm::vec3 n = axes[i];
            float denom = glm::dot(n, mouseRay.direction);
            if (std::abs(denom) > 1e-4f)
            {
                float t = glm::dot(pivot - mouseRay.origin, n) / denom;
                if (t > 0.1f)
                {
                    glm::vec3 hit = mouseRay.getPoint(t);
                    float r = glm::distance(hit, pivot);
                    float diff = std::abs(r - axisLength);
                    if (diff < 0.40f && diff < bestDist)
                    {
                        bestDist = diff;
                        bestAxis = static_cast<GizmoAxis>(i + 1);
                        glm::vec3 rel = hit - pivot;
                        if (i == 0) bestAngle = std::atan2(rel.y, rel.z);
                        else if (i == 1) bestAngle = std::atan2(rel.z, rel.x);
                        else bestAngle = std::atan2(rel.y, rel.x);
                    }
                }
            }
        }

        if (bestAxis != GizmoAxis::None)
        {
            outParam = glm::degrees(bestAngle);
            return bestAxis;
        }
    }

    return GizmoAxis::None;
}

bool Gizmo::updateInteraction(const Ray& mouseRay, Entity* targetEntity, bool isMouseDown)
{
    if (!targetEntity || type == GizmoType::None)
    {
        resetInteraction();
        return false;
    }

    glm::vec3 pivot = targetEntity->transform.Position;

    if (!isDragging)
    {
        float param = 0.0f;
        hoveredAxis = intersectRay(mouseRay, pivot, param);

        if (isMouseDown && hoveredAxis != GizmoAxis::None)
        {
            isDragging = true;
            activeAxis = hoveredAxis;
            dragInitialParam = param;
            initialEntityPos = targetEntity->transform.Position;
            initialEntityRot = targetEntity->transform.Rotation;
            initialEntityScale = targetEntity->transform.Scale;
            dragPivot = pivot;
            return true;
        }
    }
    else
    {
        if (!isMouseDown)
        {
            isDragging = false;
            activeAxis = GizmoAxis::None;
            return false;
        }

        // Procesar arrastre continuo a lo largo del eje activo
        const glm::vec3 axes[3] = {
            glm::vec3(1.0f, 0.0f, 0.0f),
            glm::vec3(0.0f, 1.0f, 0.0f),
            glm::vec3(0.0f, 0.0f, 1.0f)
        };
        int axIdx = static_cast<int>(activeAxis) - 1;
        if (axIdx < 0 || axIdx > 2) return false;

        glm::vec3 axisDir = axes[axIdx];

        if (type == GizmoType::Translate)
        {
            glm::vec3 ptRay, ptAxis;
            float tRay = 0.0f, sAxis = 0.0f;
            if (MathPipeline::closestPointsBetweenLines(mouseRay.origin, mouseRay.direction,
                                                       dragPivot, axisDir,
                                                       ptRay, ptAxis, tRay, sAxis))
            {
                float deltaS = sAxis - dragInitialParam;
                glm::vec3 deltaPos = axisDir * deltaS;
                targetEntity->transform.Position = initialEntityPos + deltaPos;

                lastAppliedMatrix = glm::translate(glm::mat4(1.0f), deltaPos);
                mathExplanation = "Traslación afín: T(dx=" + std::to_string(deltaPos.x) +
                                  ", dy=" + std::to_string(deltaPos.y) +
                                  ", dz=" + std::to_string(deltaPos.z) + ")";
                return true;
            }
        }
        else if (type == GizmoType::Rotate)
        {
            float denom = glm::dot(axisDir, mouseRay.direction);
            if (std::abs(denom) > 1e-4f)
            {
                float t = glm::dot(dragPivot - mouseRay.origin, axisDir) / denom;
                if (t > 0.0f)
                {
                    glm::vec3 hit = mouseRay.getPoint(t);
                    glm::vec3 rel = hit - dragPivot;
                    float curAngle = 0.0f;
                    if (axIdx == 0) curAngle = glm::degrees(std::atan2(rel.y, rel.z));
                    else if (axIdx == 1) curAngle = glm::degrees(std::atan2(rel.z, rel.x));
                    else curAngle = glm::degrees(std::atan2(rel.y, rel.x));

                    float deltaAngle = curAngle - dragInitialParam;
                    if (axIdx == 0) targetEntity->transform.Rotation.x = initialEntityRot.x + deltaAngle;
                    else if (axIdx == 1) targetEntity->transform.Rotation.y = initialEntityRot.y + deltaAngle;
                    else targetEntity->transform.Rotation.z = initialEntityRot.z + deltaAngle;

                    lastAppliedMatrix = glm::rotate(glm::mat4(1.0f), glm::radians(deltaAngle), axisDir);
                    mathExplanation = "Rotación afín sobre eje: R(theta=" + std::to_string(deltaAngle) + " deg)";
                    return true;
                }
            }
        }
        else if (type == GizmoType::Scale)
        {
            glm::vec3 ptRay, ptAxis;
            float tRay = 0.0f, sAxis = 0.0f;
            if (MathPipeline::closestPointsBetweenLines(mouseRay.origin, mouseRay.direction,
                                                       dragPivot, axisDir,
                                                       ptRay, ptAxis, tRay, sAxis))
            {
                float scaleFactor = std::max(0.1f, 1.0f + (sAxis - dragInitialParam) / axisLength);
                glm::vec3 newScale = initialEntityScale;
                if (axIdx == 0) newScale.x = initialEntityScale.x * scaleFactor;
                else if (axIdx == 1) newScale.y = initialEntityScale.y * scaleFactor;
                else newScale.z = initialEntityScale.z * scaleFactor;

                targetEntity->transform.Scale = newScale;
                lastAppliedMatrix = glm::scale(glm::mat4(1.0f), glm::vec3(
                    axIdx == 0 ? scaleFactor : 1.0f,
                    axIdx == 1 ? scaleFactor : 1.0f,
                    axIdx == 2 ? scaleFactor : 1.0f
                ));
                mathExplanation = "Escalamiento afín no uniforme: S(factor=" + std::to_string(scaleFactor) + ")";
                return true;
            }
        }
    }

    return false;
}

void Gizmo::draw(const glm::mat4& view, const glm::mat4& proj, const glm::vec3& pivot, const Shader& lineShader) const
{
    if (type == GizmoType::None) return;

    const_cast<Gizmo*>(this)->setupBuffers();

    lineShader.use();
    lineShader.setMat4("view", view);
    lineShader.setMat4("projection", proj);
    lineShader.setMat4("model", glm::mat4(1.0f));

    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);

    // Desactivar Depth Test temporalmente para dibujar el gizmo encima de la escena
    glDisable(GL_DEPTH_TEST);
    glLineWidth(3.0f);

    const glm::vec3 colors[3] = {
        glm::vec3(0.95f, 0.20f, 0.20f), // X: Rojo
        glm::vec3(0.20f, 0.90f, 0.25f), // Y: Verde
        glm::vec3(0.25f, 0.45f, 0.95f)  // Z: Azul
    };
    const glm::vec3 highlightColor(1.0f, 0.95f, 0.20f); // Amarillo para eje seleccionado/hover

    if (type == GizmoType::Translate || type == GizmoType::Scale)
    {
        const glm::vec3 dirs[3] = {
            glm::vec3(axisLength, 0.0f, 0.0f),
            glm::vec3(0.0f, axisLength, 0.0f),
            glm::vec3(0.0f, 0.0f, axisLength)
        };

        for (int i = 0; i < 3; ++i)
        {
            GizmoAxis ax = static_cast<GizmoAxis>(i + 1);
            glm::vec3 col = (hoveredAxis == ax || activeAxis == ax) ? highlightColor : colors[i];
            lineShader.setVec3("lineColor", col);

            glm::vec3 linePts[2] = { pivot, pivot + dirs[i] };
            glBufferData(GL_ARRAY_BUFFER, sizeof(linePts), linePts, GL_DYNAMIC_DRAW);
            glDrawArrays(GL_LINES, 0, 2);
        }
    }
    else if (type == GizmoType::Rotate)
    {
        const int SEGMENTS = 36;
        const float PI = 3.14159265358979323846f;

        for (int ax = 0; ax < 3; ++ax)
        {
            GizmoAxis axisEnum = static_cast<GizmoAxis>(ax + 1);
            glm::vec3 col = (hoveredAxis == axisEnum || activeAxis == axisEnum) ? highlightColor : colors[ax];
            lineShader.setVec3("lineColor", col);

            std::vector<glm::vec3> ringPts;
            ringPts.reserve(SEGMENTS * 2);

            for (int i = 0; i < SEGMENTS; ++i)
            {
                float a0 = (static_cast<float>(i) / static_cast<float>(SEGMENTS)) * 2.0f * PI;
                float a1 = (static_cast<float>(i + 1) / static_cast<float>(SEGMENTS)) * 2.0f * PI;

                glm::vec3 p0(0.0f), p1(0.0f);
                if (ax == 0) // YZ plane
                {
                    p0 = pivot + glm::vec3(0.0f, std::cos(a0) * axisLength, std::sin(a0) * axisLength);
                    p1 = pivot + glm::vec3(0.0f, std::cos(a1) * axisLength, std::sin(a1) * axisLength);
                }
                else if (ax == 1) // XZ plane
                {
                    p0 = pivot + glm::vec3(std::cos(a0) * axisLength, 0.0f, std::sin(a0) * axisLength);
                    p1 = pivot + glm::vec3(std::cos(a1) * axisLength, 0.0f, std::sin(a1) * axisLength);
                }
                else // XY plane
                {
                    p0 = pivot + glm::vec3(std::cos(a0) * axisLength, std::sin(a0) * axisLength, 0.0f);
                    p1 = pivot + glm::vec3(std::cos(a1) * axisLength, std::sin(a1) * axisLength, 0.0f);
                }
                ringPts.push_back(p0);
                ringPts.push_back(p1);
            }

            glBufferData(GL_ARRAY_BUFFER, ringPts.size() * sizeof(glm::vec3), ringPts.data(), GL_DYNAMIC_DRAW);
            glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(ringPts.size()));
        }
    }

    glLineWidth(1.0f);
    glEnable(GL_DEPTH_TEST);

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);
}
