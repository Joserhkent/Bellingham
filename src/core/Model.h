#pragma once

#include <string>
#include <vector>
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>

#include "Mesh.h"
#include "Shader.h"
#include "AABB.h"

class Model
{
public:
    std::vector<Mesh> meshes;
    std::string directory;
    std::vector<Texture> textures_loaded;
    AABB localAABB;
    std::string filePath;
    size_t totalVertices;
    size_t totalIndices;

    Model(const std::string& path);
    ~Model();

    void draw(const Shader& shader) const;
    bool intersectRayTriangles(const Ray& worldRay, const glm::mat4& modelMatrix, float& tHit, glm::vec3& hitPoint, Vertex* outClosestVertex = nullptr) const;

    const AABB& getAABB() const { return localAABB; }
    size_t getMeshCount() const { return meshes.size(); }
    size_t getTotalVertices() const { return totalVertices; }
    size_t getTotalIndices() const { return totalIndices; }
    bool isLoaded() const { return !meshes.empty(); }

    void setUseBVH(bool enable) {
        for (auto& m : meshes) m.useBVH = enable;
    }
    bool getUseBVH() const {
        return meshes.empty() ? false : meshes[0].useBVH;
    }
    size_t getLastAABBTests() const {
        size_t count = 0;
        for (const auto& m : meshes) count += m.bvh.lastAABBTests;
        return count;
    }
    size_t getLastTriTests() const {
        size_t count = 0;
        for (const auto& m : meshes) count += m.bvh.lastTriTests;
        return count;
    }

private:
    void loadModel(const std::string& path);
    void processNode(aiNode* node, const aiScene* scene);
    Mesh processMesh(aiMesh* mesh, const aiScene* scene);
    std::vector<Texture> loadMaterialTextures(aiMaterial* mat, aiTextureType type, const std::string& typeName);
    static unsigned int TextureFromFile(const char* path, const std::string& directory);
};
