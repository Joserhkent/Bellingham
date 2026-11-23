#pragma once
/**
 * Entity.h
 * Jerarquía de Nodos del Grafo de Escena (Scene Graph)
 * Basado en LearnOpenGL: "Scene Graph" por Six Jonathan (Septiembre 2021)
 * https://learnopengl.com/Guest-Articles/2021/Scene/Scene-Graph
 * Licencia: Creative Commons Attribution-NonCommercial 4.0 International (CC BY-NC 4.0)
 * https://creativecommons.org/licenses/by-nc/4.0/
 */

#include <string>
#include <vector>
#include <memory>
#include <glm/glm.hpp>

#include "Transform.h"
#include "AABB.h"
#include "Ray.h"
#include "Shader.h"
#include "Model.h"
#include "CubeMesh.h"
#include "Material.h"

class Entity
{
public:
    int id;
    std::string name;
    Transform transform;
    Transform initialTransform;
    Material material;

    Model* model;
    CubeMesh* cubeMesh;

    AABB localAABB;
    glm::vec3 tintColor;
    bool isSelected;

    mutable Vertex lastHitVertex;
    mutable bool hasHitVertex{false};
    // Picking: triángulo impactado (malla, índice, baricéntricas y vértices en mundo)
    struct HitInfo
    {
        bool valid{false};
        int mesh{-1};
        int triangle{-1};
        glm::vec3 barycentric{0.0f};
        glm::vec3 worldVertices[3]{};
        glm::vec3 worldNormal{0.0f};
    };
    mutable HitInfo lastHit;

    // Jerarquía del Grafo de Escena (Scene Graph)
    Entity* parent{nullptr};
    std::vector<Entity*> children;

    Entity(int id, const std::string& name, Model* model);
    Entity(int id, const std::string& name, CubeMesh* cubeMesh, const AABB& aabb);

    void setInitialTransform(const Transform& t);
    void resetTransform();

    // Métodos de Grafo de Escena (Scene Graph)
    void addChild(Entity* child);
    void removeChild(Entity* child);
    void setParent(Entity* newParent);
    void setDirty();
    void updateSelfAndChild();
    glm::mat4 getWorldMatrix() const;

    AABB getWorldAABB() const;

    // Selección en 2 fases:
    // Fase A: Filtro espacial con AABB mundial
    // Fase B: Intersección geométrica con Möller-Trumbore sobre triángulos reales
    bool intersectRay(const Ray& ray, float& tHit, glm::vec3& hitPoint, bool useTrianglePrecision = true, Vertex* outClosestVertex = nullptr) const;

    void draw(const Shader& shader) const;

    size_t getMeshCount() const;
    size_t getVertexCount() const;
    size_t getIndexCount() const;

private:
    mutable glm::mat4 m_worldMatrix{1.0f};
    mutable bool m_isDirty{true};
};
