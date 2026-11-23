#pragma once

#include <vector>
#include <glm/glm.hpp>
#include "AABB.h"
#include "Ray.h"
#include "Vertex.h"

struct BVHTriangle
{
    Vertex v0;
    Vertex v1;
    Vertex v2;
    glm::vec3 centroid;
    AABB bounds;
    int index{-1};          // índice del triángulo en la malla original (antes de reordenar)
};

struct BVHNode
{
    AABB bounds;
    int leftChild{-1};
    int rightChild{-1};
    int firstTriIndex{0};
    int triCount{0};

    bool isLeaf() const { return triCount > 0; }
};

class BVH
{
public:
    std::vector<BVHNode> nodes;
    std::vector<BVHTriangle> triangles;
    bool isBuilt{false};

    // Métricas de rendimiento y auditoría de la aceleración espacial
    mutable size_t lastAABBTests{0};
    mutable size_t lastTriTests{0};
    // Último impacto: triángulo original y coordenadas baricéntricas (w0 = 1-u-v, w1 = u, w2 = v)
    mutable int lastHitTriangle{-1};
    mutable glm::vec2 lastHitUV{0.0f};
    mutable glm::vec3 lastHitTri[3]{};

    BVH();
    ~BVH();

    // Construye la jerarquía binaria de volúmenes envolventes
    void build(const std::vector<Vertex>& vertices, const std::vector<unsigned int>& indices);

    // Búsqueda acelerada O(log N) de intersección de rayo en espacio local
    bool intersectRay(const Ray& localRay, float& outT, glm::vec3& outLocalHit, Vertex* outClosestVertex = nullptr) const;

    // Búsqueda lineal O(N) sin BVH para comparación y métricas comparativas
    bool intersectRayLinear(const Ray& localRay, float& outT, glm::vec3& outLocalHit, Vertex* outClosestVertex = nullptr) const;

private:
    void subdivide(int nodeIdx, int depth = 0);
};
