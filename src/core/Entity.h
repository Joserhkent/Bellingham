#pragma once

#include <string>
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

    Entity(int id, const std::string& name, Model* model);
    Entity(int id, const std::string& name, CubeMesh* cubeMesh, const AABB& aabb);

    void setInitialTransform(const Transform& t);
    void resetTransform();

    AABB getWorldAABB() const;

    // Selección en 2 fases:
    // Fase A: Filtro espacial con AABB mundial
    // Fase B: Intersección geométrica con Möller-Trumbore sobre triángulos reales
    bool intersectRay(const Ray& ray, float& tHit, glm::vec3& hitPoint, bool useTrianglePrecision = true, Vertex* outClosestVertex = nullptr) const;

    void draw(const Shader& shader) const;

    size_t getMeshCount() const;
    size_t getVertexCount() const;
    size_t getIndexCount() const;
};
