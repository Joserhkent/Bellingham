#pragma once

#include <glad/gl.h>
#include <glm/glm.hpp>
#include <string>
#include <vector>

#include "Shader.h"
#include "AABB.h"
#include "Ray.h"
#include "Vertex.h"
#include "BVH.h"

struct Texture
{
    unsigned int id;
    std::string type;
    std::string path;
};

struct MorphTarget
{
    std::string name;
    std::vector<glm::vec3> positionDeltas;
    std::vector<glm::vec3> normalDeltas;
    float weight{0.0f};
};

class Mesh
{
public:
    std::vector<Vertex> vertices;
    std::vector<Vertex> baseVertices;
    std::vector<unsigned int> indices;
    std::vector<Texture> textures;
    std::vector<MorphTarget> morphTargets;
    bool hasMorphTargets{false};
    mutable bool morphDirty{false};

    // Material glTF: alphaMode MASK (cejas, pestañas, cabello en tarjetas) y doubleSided
    bool alphaMask{false};
    float alphaCutoff{0.5f};
    bool doubleSided{false};

    AABB localAABB;
    BVH bvh;
    bool useBVH{true};

    Mesh(const std::vector<Vertex>& vertices,
         const std::vector<unsigned int>& indices,
         const std::vector<Texture>& textures);
    ~Mesh();

    // Soporte para movimiento en contenedores std::vector
    Mesh(Mesh&& other) noexcept;
    Mesh& operator=(Mesh&& other) noexcept;

    // Deshabilitar copia para prevenir destrucción prematura de buffers OpenGL
    Mesh(const Mesh&) = delete;
    Mesh& operator=(const Mesh&) = delete;

    void addMorphTarget(const MorphTarget& target);
    void setMorphWeight(size_t index, float weight);
    void setMorphWeight(const std::string& name, float weight);
    void updateMorphBuffers();

    void draw(const Shader& shader) const;
    bool intersectRayTriangles(const Ray& worldRay, const glm::mat4& modelMatrix, float& tHit, glm::vec3& hitPoint, Vertex* outClosestVertex = nullptr) const;

private:
    unsigned int VAO{0};
    unsigned int VBO{0};
    unsigned int EBO{0};

    void setupMesh();
    void computeAABB();
};
