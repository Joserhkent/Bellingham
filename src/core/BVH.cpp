#include "BVH.h"
#include <algorithm>
#include <cmath>

BVH::BVH()
{
}

BVH::~BVH()
{
}

void BVH::build(const std::vector<Vertex>& vertices, const std::vector<unsigned int>& indices)
{
    nodes.clear();
    triangles.clear();
    isBuilt = false;

    if (vertices.empty()) return;

    // Extraer triángulos indexados o consecutivos
    if (!indices.empty())
    {
        for (size_t i = 0; i + 2 < indices.size(); i += 3)
        {
            BVHTriangle tri;
            tri.v0 = vertices[indices[i]];
            tri.v1 = vertices[indices[i + 1]];
            tri.v2 = vertices[indices[i + 2]];

            tri.centroid = (tri.v0.Position + tri.v1.Position + tri.v2.Position) / 3.0f;

            glm::vec3 bMin = glm::min(tri.v0.Position, glm::min(tri.v1.Position, tri.v2.Position));
            glm::vec3 bMax = glm::max(tri.v0.Position, glm::max(tri.v1.Position, tri.v2.Position));
            tri.bounds = AABB(bMin - glm::vec3(1e-4f), bMax + glm::vec3(1e-4f));
            tri.index = static_cast<int>(triangles.size());

            triangles.push_back(tri);
        }
    }
    else
    {
        for (size_t i = 0; i + 2 < vertices.size(); i += 3)
        {
            BVHTriangle tri;
            tri.v0 = vertices[i];
            tri.v1 = vertices[i + 1];
            tri.v2 = vertices[i + 2];

            tri.centroid = (tri.v0.Position + tri.v1.Position + tri.v2.Position) / 3.0f;

            glm::vec3 bMin = glm::min(tri.v0.Position, glm::min(tri.v1.Position, tri.v2.Position));
            glm::vec3 bMax = glm::max(tri.v0.Position, glm::max(tri.v1.Position, tri.v2.Position));
            tri.bounds = AABB(bMin - glm::vec3(1e-4f), bMax + glm::vec3(1e-4f));
            tri.index = static_cast<int>(triangles.size());

            triangles.push_back(tri);
        }
    }

    if (triangles.empty()) return;

    // Crear nodo raíz que encapsula todos los triángulos
    BVHNode root;
    root.firstTriIndex = 0;
    root.triCount = static_cast<int>(triangles.size());

    glm::vec3 rootMin(1e9f), rootMax(-1e9f);
    for (const auto& tri : triangles)
    {
        rootMin = glm::min(rootMin, tri.bounds.min);
        rootMax = glm::max(rootMax, tri.bounds.max);
    }
    root.bounds = AABB(rootMin, rootMax);
    nodes.push_back(root);

    // Subdividir recursivamente
    subdivide(0, 0);
    isBuilt = true;
}

void BVH::subdivide(int nodeIdx, int depth)
{
    BVHNode& node = nodes[nodeIdx];
    // Criterio de parada: hojas de 8 a 16 triángulos (promedio 8-12) o profundidad máxima
    if (node.triCount <= 8 || depth >= 22)
    {
        return; // Nodo hoja
    }

    // Determinar el eje de mayor extensión de la caja envolvente (eje de máxima varianza espacial)
    glm::vec3 size = node.bounds.getSize();
    int axis = 0;
    if (size.y > size.x && size.y > size.z) axis = 1;
    else if (size.z > size.x && size.z > size.y) axis = 2;

    // Partición espacial por plano medio del eje mayor (Spatial Median Split)
    float splitPos = 0.5f * (node.bounds.min[axis] + node.bounds.max[axis]);

    // Particionar triángulos alrededor del plano medio del eje mayor
    int mid = node.firstTriIndex;
    int end = node.firstTriIndex + node.triCount;

    for (int i = node.firstTriIndex; i < end; ++i)
    {
        if (triangles[i].centroid[axis] < splitPos)
        {
            std::swap(triangles[i], triangles[mid]);
            mid++;
        }
    }

    // Si la partición queda desbalanceada, forzar división por la mitad exacta
    if (mid == node.firstTriIndex || mid == end)
    {
        mid = node.firstTriIndex + node.triCount / 2;
    }

    int leftCount = mid - node.firstTriIndex;
    int rightCount = end - mid;

    // Crear nodo izquierdo
    BVHNode leftNode;
    leftNode.firstTriIndex = node.firstTriIndex;
    leftNode.triCount = leftCount;
    glm::vec3 lMin(1e9f), lMax(-1e9f);
    for (int i = leftNode.firstTriIndex; i < mid; ++i)
    {
        lMin = glm::min(lMin, triangles[i].bounds.min);
        lMax = glm::max(lMax, triangles[i].bounds.max);
    }
    leftNode.bounds = AABB(lMin, lMax);
    int leftIdx = static_cast<int>(nodes.size());
    nodes.push_back(leftNode);

    // Crear nodo derecho
    BVHNode rightNode;
    rightNode.firstTriIndex = mid;
    rightNode.triCount = rightCount;
    glm::vec3 rMin(1e9f), rMax(-1e9f);
    for (int i = mid; i < end; ++i)
    {
        rMin = glm::min(rMin, triangles[i].bounds.min);
        rMax = glm::max(rMax, triangles[i].bounds.max);
    }
    rightNode.bounds = AABB(rMin, rMax);
    int rightIdx = static_cast<int>(nodes.size());
    nodes.push_back(rightNode);

    // Actualizar nodo padre
    nodes[nodeIdx].leftChild = leftIdx;
    nodes[nodeIdx].rightChild = rightIdx;
    nodes[nodeIdx].triCount = 0; // Se convierte en nodo interno

    subdivide(leftIdx, depth + 1);
    subdivide(rightIdx, depth + 1);
}

bool BVH::intersectRay(const Ray& localRay, float& outT, glm::vec3& outLocalHit, Vertex* outClosestVertex) const
{
    lastAABBTests = 0;
    lastTriTests = 0;
    lastHitTriangle = -1;

    if (!isBuilt || nodes.empty()) return false;

    float closestT = 1e9f;
    bool hitFound = false;
    Vertex bestVertex;

    // Recorrido de árbol con pila estática (sin llamadas recursivas)
    int stack[64];
    int stackPtr = 0;
    stack[stackPtr++] = 0; // Nodo raíz

    while (stackPtr > 0)
    {
        int nodeIdx = stack[--stackPtr];
        const BVHNode& node = nodes[nodeIdx];

        lastAABBTests++;
        float tAABB = 0.0f;
        if (!node.bounds.intersectRay(localRay.origin, localRay.direction, tAABB))
        {
            continue;
        }

        if (tAABB > closestT)
        {
            continue;
        }

        if (node.isLeaf())
        {
            for (int i = 0; i < node.triCount; ++i)
            {
                lastTriTests++;
                const auto& tri = triangles[node.firstTriIndex + i];
                float t, u, v;
                if (Ray::intersectTriangle(localRay.origin, localRay.direction,
                                           tri.v0.Position, tri.v1.Position, tri.v2.Position,
                                           t, u, v))
                {
                    if (t > 1e-4f && t < closestT)
                    {
                        closestT = t;
                        hitFound = true;
                        outLocalHit = localRay.getPoint(t);
                        lastHitTriangle = tri.index;
                        lastHitUV = glm::vec2(u, v);
                        lastHitTri[0] = tri.v0.Position; lastHitTri[1] = tri.v1.Position; lastHitTri[2] = tri.v2.Position;

                        float d0 = glm::distance(tri.v0.Position, outLocalHit);
                        float d1 = glm::distance(tri.v1.Position, outLocalHit);
                        float d2 = glm::distance(tri.v2.Position, outLocalHit);

                        if (d0 <= d1 && d0 <= d2) bestVertex = tri.v0;
                        else if (d1 <= d0 && d1 <= d2) bestVertex = tri.v1;
                        else bestVertex = tri.v2;
                    }
                }
            }
        }
        else
        {
            if (node.leftChild >= 0 && stackPtr < 63) stack[stackPtr++] = node.leftChild;
            if (node.rightChild >= 0 && stackPtr < 63) stack[stackPtr++] = node.rightChild;
        }
    }

    if (hitFound)
    {
        outT = closestT;
        outLocalHit = localRay.getPoint(closestT);
        if (outClosestVertex) *outClosestVertex = bestVertex;
        return true;
    }

    return false;
}

bool BVH::intersectRayLinear(const Ray& localRay, float& outT, glm::vec3& outLocalHit, Vertex* outClosestVertex) const
{
    lastAABBTests = 0;
    lastTriTests = 0;
    lastHitTriangle = -1;

    float closestT = 1e9f;
    bool hitFound = false;
    Vertex bestVertex;

    for (const auto& tri : triangles)
    {
        lastTriTests++;
        float t, u, v;
        if (Ray::intersectTriangle(localRay.origin, localRay.direction,
                                   tri.v0.Position, tri.v1.Position, tri.v2.Position,
                                   t, u, v))
        {
            if (t > 1e-4f && t < closestT)
            {
                closestT = t;
                hitFound = true;
                outLocalHit = localRay.getPoint(t);
                lastHitTriangle = tri.index;
                lastHitUV = glm::vec2(u, v);
                lastHitTri[0] = tri.v0.Position; lastHitTri[1] = tri.v1.Position; lastHitTri[2] = tri.v2.Position;

                float d0 = glm::distance(tri.v0.Position, outLocalHit);
                float d1 = glm::distance(tri.v1.Position, outLocalHit);
                float d2 = glm::distance(tri.v2.Position, outLocalHit);

                if (d0 <= d1 && d0 <= d2) bestVertex = tri.v0;
                else if (d1 <= d0 && d1 <= d2) bestVertex = tri.v1;
                else bestVertex = tri.v2;
            }
        }
    }

    if (hitFound)
    {
        outT = closestT;
        outLocalHit = localRay.getPoint(closestT);
        if (outClosestVertex) *outClosestVertex = bestVertex;
        return true;
    }

    return false;
}
