#pragma once

#include <glad/gl.h>
#include <glm/glm.hpp>
#include <string>
#include <vector>

#include "Shader.h"
#include "AABB.h"
#include "Ray.h"

struct Vertex
{
    glm::vec3 Position{0.0f};
    glm::vec3 Normal{0.0f, 1.0f, 0.0f};
    glm::vec2 TexCoords{0.0f};
    glm::vec3 Color{1.0f};
    glm::vec3 Tangent{1.0f, 0.0f, 0.0f};
    glm::vec3 Bitangent{0.0f, 0.0f, 1.0f};
};

struct Texture
{
    unsigned int id;
    std::string type;
    std::string path;
};

class Mesh
{
public:
    std::vector<Vertex> vertices;
    std::vector<unsigned int> indices;
    std::vector<Texture> textures;
    AABB localAABB;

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

    void draw(const Shader& shader) const;
    bool intersectRayTriangles(const Ray& worldRay, const glm::mat4& modelMatrix, float& tHit, glm::vec3& hitPoint, Vertex* outClosestVertex = nullptr) const;

private:
    unsigned int VAO;
    unsigned int VBO;
    unsigned int EBO;

    void setupMesh();
    void computeAABB();
};
