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

class Entity
{
public:
    int id;
    std::string name;
    Transform transform;

    Model* model;
    CubeMesh* cubeMesh;

    AABB localAABB;
    glm::vec3 tintColor;
    bool isSelected;

    Entity(int id, const std::string& name, Model* model);
    Entity(int id, const std::string& name, CubeMesh* cubeMesh, const AABB& aabb);

    AABB getWorldAABB() const;
    bool intersectRay(const Ray& ray, float& tHit) const;
    void draw(const Shader& shader) const;

    size_t getMeshCount() const;
    size_t getVertexCount() const;
    size_t getIndexCount() const;
};
