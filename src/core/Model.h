#pragma once

#include <string>
#include <vector>
#include <unordered_map>
#include <memory>
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>

#include "Mesh.h"
#include "Shader.h"
#include "AABB.h"
#include "../anim/AnimData.h"

class Animation;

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

    // Huesos y esqueletos cargados genéricamente vía Assimp (glTF / FBX hasta 100 huesos)
    std::unordered_map<std::string, BoneInfo> boneInfoMap;
    int boneCounter{0};
    AssimpNodeData rootNode;
    std::unordered_map<std::string, std::shared_ptr<Animation>> animations;
    bool hasSkeleton{false};

    Model(const std::string& path);
    ~Model();

    void draw(const Shader& shader) const;
    bool intersectRayTriangles(const Ray& worldRay, const glm::mat4& modelMatrix, float& tHit, glm::vec3& hitPoint, Vertex* outClosestVertex = nullptr) const;
    mutable int lastHitMesh{-1};   // malla del último impacto (su bvh guarda triángulo y baricéntricas)

    const AABB& getAABB() const { return localAABB; }
    size_t getMeshCount() const { return meshes.size(); }
    size_t getTotalVertices() const { return totalVertices; }
    size_t getTotalIndices() const { return totalIndices; }
    bool isLoaded() const { return !meshes.empty(); }

    // Consultas de animación y clips
    bool hasAnimation(const std::string& name) const;
    std::shared_ptr<Animation> getAnimation(const std::string& name) const;
    const std::unordered_map<std::string, std::shared_ptr<Animation>>& getAnimations() const { return animations; }
    const std::unordered_map<std::string, BoneInfo>& getBoneInfoMap() const { return boneInfoMap; }
    const AssimpNodeData& getRootNode() const { return rootNode; }

    // Control de Morph Targets / Visemas faciales
    void setViseme(int visemeId, float weight);
    void setViseme(const std::string& name, float weight);
    void resetVisemes();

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
    std::vector<Texture> loadMaterialTextures(aiMaterial* mat, aiTextureType type, const std::string& typeName, const aiScene* scene);
    static unsigned int TextureFromAssimp(const aiTexture* embeddedTex);
    static unsigned int TextureFromFile(const char* path, const std::string& directory);
    void readNodeHierarchy(aiNode* node, AssimpNodeData& destNode);
};
