#include "Model.h"
#include "TextureGenerator.h"

#include <iostream>
#include <fstream>
#include <algorithm>
#include <stb/stb_image.h>
#include <assimp/GltfMaterial.h>
#include "../anim/HumanoidRig.h"
#include "../anim/Animation.h"

namespace
{
    inline glm::mat4 convertAiMatrix(const aiMatrix4x4& from)
    {
        glm::mat4 to;
        to[0][0] = from.a1; to[1][0] = from.a2; to[2][0] = from.a3; to[3][0] = from.a4;
        to[0][1] = from.b1; to[1][1] = from.b2; to[2][1] = from.b3; to[3][1] = from.b4;
        to[0][2] = from.c1; to[1][2] = from.c2; to[2][2] = from.c3; to[3][2] = from.c4;
        to[0][3] = from.d1; to[1][3] = from.d2; to[2][3] = from.d3; to[3][3] = from.d4;
        return to;
    }
}

Model::Model(const std::string& path)
    : totalVertices(0), totalIndices(0)
{
    loadModel(path);
}

Model::~Model()
{
    for (const auto& tex : textures_loaded)
    {
        if (tex.id != 0)
        {
            glDeleteTextures(1, &tex.id);
        }
    }
}

void Model::draw(const Shader& shader) const
{
    for (const auto& mesh : meshes)
    {
        mesh.draw(shader);
    }
}

bool Model::intersectRayTriangles(const Ray& worldRay, const glm::mat4& modelMatrix, float& tHit, glm::vec3& hitPoint, Vertex* outClosestVertex) const
{
    float closestT = 1e9f;
    glm::vec3 bestPoint(0.0f);
    bool hitFound = false;
    Vertex bestVertex;
    lastHitMesh = -1;

    for (size_t mi = 0; mi < meshes.size(); ++mi)
    {
        const auto& mesh = meshes[mi];
        float meshT = 0.0f;
        glm::vec3 meshPoint(0.0f);
        Vertex meshVertex;
        if (mesh.intersectRayTriangles(worldRay, modelMatrix, meshT, meshPoint, &meshVertex))
        {
            if (meshT < closestT)
            {
                closestT = meshT;
                bestPoint = meshPoint;
                bestVertex = meshVertex;
                hitFound = true;
                lastHitMesh = static_cast<int>(mi);
            }
        }
    }

    if (hitFound)
    {
        tHit = closestT;
        hitPoint = bestPoint;
        if (outClosestVertex)
        {
            *outClosestVertex = bestVertex;
        }
        return true;
    }
    return false;
}

void Model::loadModel(const std::string& path)
{
    filePath = path;

    // Verificar si el archivo existe directamente o relativo a la carpeta raíz
    std::string actualPath = path;
    std::ifstream testFile(actualPath);
    if (!testFile.is_open())
    {
        std::string fallback = "../" + path;
        testFile.open(fallback);
        if (testFile.is_open())
        {
            actualPath = fallback;
        }
    }
    testFile.close();

    Assimp::Importer importer;
    // Configurar ángulo máximo de suavizado a 60 grados para preservar aristas duras arquitectónicas
    importer.SetPropertyFloat(AI_CONFIG_PP_GSN_MAX_SMOOTHING_ANGLE, 60.0f);
    const aiScene* scene = importer.ReadFile(
        actualPath,
        aiProcess_Triangulate |
        aiProcess_GenSmoothNormals |
        aiProcess_CalcTangentSpace |
        aiProcess_FlipUVs |
        aiProcess_JoinIdenticalVertices
    );

    if (!scene || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) || !scene->mRootNode)
    {
        std::cerr << "[Model ERROR] Fallo al cargar modelo con Assimp (" << path << "): "
                  << importer.GetErrorString() << std::endl;
        return;
    }

    size_t lastSlash = actualPath.find_last_of("/\\");
    if (lastSlash != std::string::npos)
    {
        directory = actualPath.substr(0, lastSlash);
    }
    else
    {
        directory = ".";
    }

    localAABB = AABB();
    totalVertices = 0;
    totalIndices = 0;

    processNode(scene->mRootNode, scene);

    if (boneCounter > 100)
    {
        // shaders/model.vert y shadow_depth.vert declaran finalBonesMatrices[100]: los vértices de huesos con
        // índice >= 100 se quedarían sin deformar. Usar el rig 'game_engine' de MPFB (53 huesos), no 'default'.
        std::cerr << "[Model AVISO] " << path << " tiene " << boneCounter
                  << " huesos y el shader admite 100 (MAX_BONES): parte de la malla no se animará\n";
    }

    // Leer jerarquía completa de nodos para esqueletos y animación
    readNodeHierarchy(scene->mRootNode, rootNode);

    // Cargar animaciones esqueléticas presentes en el archivo (glTF, FBX, DAE)
    for (unsigned int i = 0; i < scene->mNumAnimations; ++i)
    {
        const aiAnimation* anim = scene->mAnimations[i];
        std::string origName = anim->mName.C_Str();
        auto animationObj = std::make_shared<Animation>(anim, boneInfoMap, rootNode);
        animations[origName] = animationObj;

        // Normalizar nombres de clips estándar para búsqueda directa sin prefijos de armature
        std::string lowerName = origName;
        std::transform(lowerName.begin(), lowerName.end(), lowerName.begin(), ::tolower);
        if (lowerName.find("idle") != std::string::npos) animations["idle"] = animationObj;
        if (lowerName.find("walk") != std::string::npos) animations["walk"] = animationObj;
        if (lowerName.find("turn") != std::string::npos) animations["turn"] = animationObj;
        if (lowerName.find("react") != std::string::npos || lowerName.find("alert") != std::string::npos)
        {
            animations["react"] = animationObj;
            animations["alert"] = animationObj;
        }
    }

    // =====================================================================
    // REPORTE DIAGNOSTICO DE GEOMETRIA OBJ (Fase 3b)
    // Valida: mallas, triangulos, AABB por sub-malla, caras degeneradas,
    // consistencia de normales/winding y cobertura de coordenadas UV.
    // =====================================================================
    size_t totalDegenerate = 0;
    size_t totalFlippedWinding = 0;
    size_t totalMissingUVs = 0;

    std::cout << "\n========================================================\n"
              << "[Model DIAGNOSTICO OBJ] Reporte de Validacion: " << actualPath << "\n"
              << "========================================================\n"
              << "  Sub-mallas cargadas: " << meshes.size() << "\n"
              << "  Vertices totales:    " << totalVertices << "\n"
              << "  Triangulos totales:  " << (totalIndices / 3) << "\n"
              << "  AABB Global Min:    (" << localAABB.min.x << ", " << localAABB.min.y << ", " << localAABB.min.z << ")\n"
              << "  AABB Global Max:    (" << localAABB.max.x << ", " << localAABB.max.y << ", " << localAABB.max.z << ")\n"
              << "  Dimensiones (m):     Largo=" << localAABB.getSize().x
              << " m | Alto=" << localAABB.getSize().y
              << " m | Ancho=" << localAABB.getSize().z << " m\n";

    for (size_t m = 0; m < meshes.size(); ++m)
    {
        const auto& mesh = meshes[m];
        size_t triCount = mesh.indices.size() / 3;
        size_t degenInMesh = 0;
        size_t flippedInMesh = 0;
        size_t missingUvInMesh = 0;

        for (size_t t = 0; t < triCount; ++t)
        {
            unsigned int i0 = mesh.indices[t * 3];
            unsigned int i1 = mesh.indices[t * 3 + 1];
            unsigned int i2 = mesh.indices[t * 3 + 2];

            const glm::vec3& v0 = mesh.vertices[i0].Position;
            const glm::vec3& v1 = mesh.vertices[i1].Position;
            const glm::vec3& v2 = mesh.vertices[i2].Position;

            glm::vec3 e1 = v1 - v0;
            glm::vec3 e2 = v2 - v0;
            glm::vec3 crossNorm = glm::cross(e1, e2);
            float area2 = glm::length(crossNorm);

            if (area2 < 1e-7f)
            {
                degenInMesh++;
            }
            else
            {
                glm::vec3 geomNorm = crossNorm / area2;
                glm::vec3 vertNorm = mesh.vertices[i0].Normal;
                if (glm::dot(geomNorm, vertNorm) < -0.1f)
                {
                    flippedInMesh++;
                }
            }
        }

        for (const auto& v : mesh.vertices)
        {
            if (v.TexCoords.x == 0.0f && v.TexCoords.y == 0.0f)
            {
                missingUvInMesh++;
            }
        }

        totalDegenerate += degenInMesh;
        totalFlippedWinding += flippedInMesh;
        totalMissingUVs += missingUvInMesh;

        std::cout << "  -> Sub-malla [" << m << "]: Triangulos=" << triCount
                  << " | Vertices=" << mesh.vertices.size()
                  << " | AABB: (" << mesh.localAABB.getSize().x << " x "
                  << mesh.localAABB.getSize().y << " x " << mesh.localAABB.getSize().z << ") m\n";
    }

    std::cout << "  Triangulos degenerados (area nula): " << totalDegenerate << " (0 esperado)\n"
              << "  Normales invertidas / winding flip:  " << totalFlippedWinding << " (0 esperado)\n"
              << "  Estado de geometria: " << (totalDegenerate == 0 ? "OPTIMA (Sin defectos topologicos)" : "ADVERTENCIA: Geometria no conforme") << "\n"
              << "========================================================\n" << std::endl;
}

void Model::processNode(aiNode* node, const aiScene* scene)
{
    // Procesar mallas contenidas en el nodo actual
    for (unsigned int i = 0; i < node->mNumMeshes; ++i)
    {
        aiMesh* mesh = scene->mMeshes[node->mMeshes[i]];
        meshes.push_back(processMesh(mesh, scene));
    }

    // Procesar recursivamente cada nodo hijo en la jerarquía
    for (unsigned int i = 0; i < node->mNumChildren; ++i)
    {
        processNode(node->mChildren[i], scene);
    }
}

Mesh Model::processMesh(aiMesh* mesh, const aiScene* scene)
{
    std::vector<Vertex> vertices;
    std::vector<unsigned int> indices;
    std::vector<Texture> textures;

    vertices.reserve(mesh->mNumVertices);

    // Obtener color difuso del material por si el modelo no tiene texturas
    glm::vec3 defaultColor(0.85f, 0.85f, 0.88f);
    if (mesh->mMaterialIndex < scene->mNumMaterials)
    {
        aiMaterial* material = scene->mMaterials[mesh->mMaterialIndex];
        aiColor3D diffuseColor(0.85f, 0.85f, 0.88f);
        if (material->Get(AI_MATKEY_COLOR_DIFFUSE, diffuseColor) == AI_SUCCESS)
        {
            defaultColor = glm::vec3(diffuseColor.r, diffuseColor.g, diffuseColor.b);
        }
        else
        {
            aiColor4D baseColor(0.85f, 0.85f, 0.88f, 1.0f);
            if (material->Get(AI_MATKEY_BASE_COLOR, baseColor) == AI_SUCCESS)
            {
                defaultColor = glm::vec3(baseColor.r, baseColor.g, baseColor.b);
            }
        }
    }

    // 1. Procesar vértices
    for (unsigned int i = 0; i < mesh->mNumVertices; ++i)
    {
        Vertex vertex;

        // Posiciones
        vertex.Position = glm::vec3(mesh->mVertices[i].x, mesh->mVertices[i].y, mesh->mVertices[i].z);

        // Normales
        if (mesh->HasNormals())
        {
            vertex.Normal = glm::vec3(mesh->mNormals[i].x, mesh->mNormals[i].y, mesh->mNormals[i].z);
        }
        else
        {
            vertex.Normal = glm::vec3(0.0f, 1.0f, 0.0f);
        }

        // Coordenadas UV de textura
        if (mesh->mTextureCoords[0])
        {
            vertex.TexCoords = glm::vec2(mesh->mTextureCoords[0][i].x, mesh->mTextureCoords[0][i].y);
        }
        else
        {
            // Generación de UVs mediante proyección planar por eje dominante
            glm::vec3 absN = glm::abs(vertex.Normal);
            if (absN.y >= absN.x && absN.y >= absN.z)
            {
                // Cara horizontal (piso, techo): proyección planar en plano XZ
                vertex.TexCoords = glm::vec2(vertex.Position.x * 0.5f, vertex.Position.z * 0.5f);
            }
            else if (absN.x >= absN.y && absN.x >= absN.z)
            {
                // Pared paralela a YZ: proyección planar en plano ZY
                vertex.TexCoords = glm::vec2(vertex.Position.z * 0.5f, vertex.Position.y * 0.5f);
            }
            else
            {
                // Pared paralela a XY: proyección planar en plano XY
                vertex.TexCoords = glm::vec2(vertex.Position.x * 0.5f, vertex.Position.y * 0.5f);
            }
        }

        // Color de vértice
        if (mesh->HasVertexColors(0))
        {
            glm::vec3 vCol(mesh->mColors[0][i].r, mesh->mColors[0][i].g, mesh->mColors[0][i].b);
            // Si el color de vértice es blanco puro o casi blanco (común en exportadores de Blender cuando no se pinta color),
            // respetar el color del material (defaultColor).
            // Si es un color intencional pintado (como barbas o detalles), modular con defaultColor.
            if (vCol.r > 0.95f && vCol.g > 0.95f && vCol.b > 0.95f)
            {
                vertex.Color = defaultColor;
            }
            else
            {
                vertex.Color = defaultColor * vCol;
            }
        }
        else
        {
            vertex.Color = defaultColor;
        }

        // Tangentes y Bitangentes para Normal Mapping
        if (mesh->HasTangentsAndBitangents() && mesh->mTangents)
        {
            vertex.Tangent = glm::vec3(mesh->mTangents[i].x, mesh->mTangents[i].y, mesh->mTangents[i].z);
            if (mesh->mBitangents)
            {
                vertex.Bitangent = glm::vec3(mesh->mBitangents[i].x, mesh->mBitangents[i].y, mesh->mBitangents[i].z);
            }
            else
            {
                vertex.Bitangent = glm::cross(vertex.Normal, vertex.Tangent);
            }
        }
        else
        {
            // Estimación de espacio tangente analítico según eje dominante
            glm::vec3 up = (std::abs(vertex.Normal.y) < 0.99f) ? glm::vec3(0.0f, 1.0f, 0.0f) : glm::vec3(0.0f, 0.0f, 1.0f);
            vertex.Tangent = glm::normalize(glm::cross(up, vertex.Normal));
            vertex.Bitangent = glm::normalize(glm::cross(vertex.Normal, vertex.Tangent));
        }

        vertices.push_back(vertex);
    }

    // 2. Procesar índices por cada cara (triángulo)
    for (unsigned int i = 0; i < mesh->mNumFaces; ++i)
    {
        aiFace face = mesh->mFaces[i];
        for (unsigned int j = 0; j < face.mNumIndices; ++j)
        {
            indices.push_back(face.mIndices[j]);
        }
    }

    // 3. Procesar materiales y texturas
    const bool isGltf = filePath.size() > 4 && (filePath.compare(filePath.size() - 4, 4, ".glb") == 0 ||
                                                filePath.compare(filePath.size() - 5, 5, ".gltf") == 0);
    bool alphaMaskMat = false, doubleSidedMat = false;
    float alphaCutoffMat = 0.5f;
    float roughnessMat = -1.0f;
    if (mesh->mMaterialIndex < scene->mNumMaterials)
    {
        aiMaterial* material = scene->mMaterials[mesh->mMaterialIndex];

        // Mapas difusos / base color (glTF PBR)
        std::vector<Texture> diffuseMaps = loadMaterialTextures(material, aiTextureType_DIFFUSE, "texture_diffuse", scene);
        textures.insert(textures.end(), diffuseMaps.begin(), diffuseMaps.end());
        if (diffuseMaps.empty())
        {
            std::vector<Texture> baseColorMaps = loadMaterialTextures(material, aiTextureType_BASE_COLOR, "texture_diffuse", scene);
            textures.insert(textures.end(), baseColorMaps.begin(), baseColorMaps.end());
        }

        // Mapas especulares
        std::vector<Texture> specularMaps = loadMaterialTextures(material, aiTextureType_SPECULAR, "texture_specular", scene);
        textures.insert(textures.end(), specularMaps.begin(), specularMaps.end());

        // Normal maps solo en glTF: los MTL del edificio declaran bump maps que no son normal maps en tangente
        if (isGltf)
        {
            std::vector<Texture> normalMaps = loadMaterialTextures(material, aiTextureType_NORMALS, "texture_normal", scene);
            textures.insert(textures.end(), normalMaps.begin(), normalMaps.end());

            aiString alphaMode;
            if (material->Get(AI_MATKEY_GLTF_ALPHAMODE, alphaMode) == AI_SUCCESS && std::string(alphaMode.C_Str()) == "MASK")
            {
                alphaMaskMat = true;
                material->Get(AI_MATKEY_GLTF_ALPHACUTOFF, alphaCutoffMat);
            }
            int twoSided = 0;
            if (material->Get(AI_MATKEY_TWOSIDED, twoSided) == AI_SUCCESS) doubleSidedMat = twoSided != 0;
            float rough = -1.0f;
            if (material->Get(AI_MATKEY_ROUGHNESS_FACTOR, rough) == AI_SUCCESS) roughnessMat = rough;
        }
        else if (!diffuseMaps.empty())
        {
            // Revestimientos del edificio: relieve y rugosidad calculados con el mismo despiece de su textura difusa
            struct Cladding { const char* name; TextureGenerator::Masonry m; };
            static const Cladding claddings[] = {
                // piezaW, piezaH, junta, bisel, profundidad, traba, grano, rugosidad pieza / junta
                { "MAT_LADRILLO_ROJO", { 128, 64, 1.5f, 4.0f, 3.0f, true, 0.12f, 0.65f, 0.80f } },
                { "MAT_CERAMICA_AMARILLA", { 64, 128, 0.5f, 3.0f, 2.2f, false, 0.0f, 0.38f, 0.75f } },
                { "MAT_TERRAZO_PISO", { 512, 512, 1.0f, 3.0f, 2.0f, false, 0.03f, 0.45f, 0.75f } },
            };
            for (const auto& c : claddings)
            {
                if (diffuseMaps[0].path.find(c.name) == std::string::npos) continue;
                auto generated = [&](const std::string& type, auto create) {
                    const std::string key = std::string("generado:") + c.name + ":" + type;
                    for (const auto& t : textures_loaded)
                        if (t.path == key) { textures.push_back(t); return; }
                    const Texture t{ create(512, c.m), type, key };
                    textures_loaded.push_back(t);
                    textures.push_back(t);
                };
                generated("texture_normal", TextureGenerator::createMasonryNormalMap);
                generated("texture_roughness", TextureGenerator::createMasonryRoughnessMap);
            }
        }
    }

    totalVertices += vertices.size();
    totalIndices += indices.size();

    // 4. Carga genérica de huesos y pesos de skinning desde Assimp (glTF / FBX / DAE)
    if (mesh->mNumBones > 0)
    {
        hasSkeleton = true;
        for (unsigned int b = 0; b < mesh->mNumBones; ++b)
        {
            aiBone* bone = mesh->mBones[b];
            std::string boneName = bone->mName.C_Str();
            int boneId = -1;
            auto it = boneInfoMap.find(boneName);
            if (it == boneInfoMap.end())
            {
                BoneInfo info;
                info.id = boneCounter++;
                info.offset = convertAiMatrix(bone->mOffsetMatrix);
                boneInfoMap[boneName] = info;
                boneId = info.id;
            }
            else
            {
                boneId = it->second.id;
            }

            for (unsigned int w = 0; w < bone->mNumWeights; ++w)
            {
                unsigned int vId = bone->mWeights[w].mVertexId;
                float weight = bone->mWeights[w].mWeight;
                if (vId < vertices.size())
                {
                    vertices[vId].addBoneData(boneId, weight);
                }
            }
        }

        // Normalizar pesos de huesos a suma unitaria (1.0) por vértice
        for (auto& v : vertices)
        {
            float totalW = v.Weights[0] + v.Weights[1] + v.Weights[2] + v.Weights[3];
            if (totalW > 1e-5f)
            {
                for (int k = 0; k < MAX_BONE_INFLUENCE; ++k) v.Weights[k] /= totalW;
            }
        }
    }
    else if (filePath.find("humanoid") != std::string::npos)
    {
        // Respaldo procedimental C++ (Fase 4)
        HumanoidRig::skinHumanoidVertices(vertices);
    }

    Mesh resultMesh(vertices, indices, textures);
    resultMesh.alphaMask = alphaMaskMat;
    resultMesh.alphaCutoff = alphaCutoffMat;
    resultMesh.doubleSided = doubleSidedMat;
    resultMesh.roughnessFactor = roughnessMat;
    if (mesh->mMaterialIndex < scene->mNumMaterials) resultMesh.materialName = scene->mMaterials[mesh->mMaterialIndex]->GetName().C_Str();

    // 5. Carga de Morph Targets (Shape Keys / Visemas faciales) desde Assimp
    // Assimp entrega cada aiAnimMesh con posiciones y normales ABSOLUTAS (el importador glTF2 suma el
    // delta del archivo a la base). El shader espera deltas, así que se resta la base:
    // sumarlas tal cual duplicaba la geometría del rostro en cuanto un visema tenía peso > 0.
    for (unsigned int k = 0; k < mesh->mNumAnimMeshes; ++k)
    {
        const aiAnimMesh* animMesh = mesh->mAnimMeshes[k];
        MorphTarget target;
        target.name = animMesh->mName.C_Str();
        target.weight = 0.0f;
        target.positionDeltas.resize(mesh->mNumVertices, glm::vec3(0.0f));
        target.normalDeltas.resize(mesh->mNumVertices, glm::vec3(0.0f));

        const unsigned int n = std::min(mesh->mNumVertices, animMesh->mNumVertices);
        for (unsigned int vi = 0; vi < n; ++vi)
        {
            if (animMesh->HasPositions())
            {
                const aiVector3D d = animMesh->mVertices[vi] - mesh->mVertices[vi];
                target.positionDeltas[vi] = glm::vec3(d.x, d.y, d.z);
            }
            if (animMesh->HasNormals() && mesh->HasNormals())
            {
                const aiVector3D d = animMesh->mNormals[vi] - mesh->mNormals[vi];
                target.normalDeltas[vi] = glm::vec3(d.x, d.y, d.z);
            }
        }
        resultMesh.addMorphTarget(target);
    }

    localAABB.expand(resultMesh.localAABB);

    return resultMesh;
}

void Model::readNodeHierarchy(aiNode* node, AssimpNodeData& destNode)
{
    if (!node) return;
    destNode.name = node->mName.C_Str();
    destNode.transformation = convertAiMatrix(node->mTransformation);
    destNode.children.resize(node->mNumChildren);
    for (unsigned int i = 0; i < node->mNumChildren; ++i)
    {
        readNodeHierarchy(node->mChildren[i], destNode.children[i]);
    }
}

bool Model::hasAnimation(const std::string& name) const
{
    return animations.find(name) != animations.end();
}

std::shared_ptr<Animation> Model::getAnimation(const std::string& name) const
{
    auto it = animations.find(name);
    if (it != animations.end()) return it->second;
    return nullptr;
}

static const std::vector<std::string> s_visemeNames = {
    "viseme_rest", "viseme_A", "viseme_E", "viseme_I", "viseme_O", "viseme_U", "viseme_MBP", "viseme_FV"
};

void Model::setViseme(int visemeId, float weight)
{
    if (visemeId >= 0 && visemeId < static_cast<int>(s_visemeNames.size()))
    {
        setViseme(s_visemeNames[visemeId], weight);
    }
}

void Model::setViseme(const std::string& name, float weight)
{
    for (auto& mesh : meshes)
    {
        mesh.setMorphWeight(name, weight);
    }
}

void Model::resetVisemes()
{
    for (const auto& vName : s_visemeNames)
    {
        setViseme(vName, 0.0f);
    }
}

std::vector<Texture> Model::loadMaterialTextures(aiMaterial* mat, aiTextureType type, const std::string& typeName, const aiScene* scene)
{
    std::vector<Texture> textures;
    unsigned int count = mat->GetTextureCount(type);

    for (unsigned int i = 0; i < count; ++i)
    {
        aiString str;
        mat->GetTexture(type, i, &str);

        bool skip = false;
        for (unsigned int j = 0; j < textures_loaded.size(); ++j)
        {
            if (std::strcmp(textures_loaded[j].path.data(), str.C_Str()) == 0)
            {
                textures.push_back(textures_loaded[j]);
                skip = true;
                break;
            }
        }

        if (!skip)
        {
            Texture texture;
            if (str.C_Str()[0] == '*' && scene)
            {
                const aiTexture* embedded = scene->GetEmbeddedTexture(str.C_Str());
                texture.id = TextureFromAssimp(embedded);
            }
            else
            {
                texture.id = TextureFromFile(str.C_Str(), directory);
            }

            if (texture.id != 0)
            {
                texture.type = typeName;
                texture.path = str.C_Str();
                textures.push_back(texture);
                textures_loaded.push_back(texture);
            }
        }
    }

    return textures;
}

unsigned int Model::TextureFromAssimp(const aiTexture* embeddedTex)
{
    if (!embeddedTex) return 0;

    unsigned int textureID = 0;
    glGenTextures(1, &textureID);

    int width = 0, height = 0, nrComponents = 0;
    stbi_set_flip_vertically_on_load(false);

    unsigned char* data = nullptr;
    bool isCompressed = (embeddedTex->mHeight == 0);

    if (isCompressed)
    {
        data = stbi_load_from_memory(reinterpret_cast<const unsigned char*>(embeddedTex->pcData),
                                     embeddedTex->mWidth, &width, &height, &nrComponents, 0);
    }
    else
    {
        width = embeddedTex->mWidth;
        height = embeddedTex->mHeight;
        nrComponents = 4;
        data = reinterpret_cast<unsigned char*>(embeddedTex->pcData);
    }

    if (data)
    {
        GLenum format = GL_RGBA;
        if (nrComponents == 1)
            format = GL_RED;
        else if (nrComponents == 3)
            format = GL_RGB;
        else if (nrComponents == 4)
            format = GL_RGBA;

        glBindTexture(GL_TEXTURE_2D, textureID);
        glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, data);
        glGenerateMipmap(GL_TEXTURE_2D);

        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

        if (isCompressed)
        {
            stbi_image_free(data);
        }
    }
    else
    {
        std::cerr << "[Model Texture ERROR] No se pudo decodificar textura embebida glTF en memoria." << std::endl;
    }

    return textureID;
}

unsigned int Model::TextureFromFile(const char* path, const std::string& directory)
{
    std::string filename = std::string(path);
    filename = directory + '/' + filename;

    unsigned int textureID = 0;
    glGenTextures(1, &textureID);

    int width = 0, height = 0, nrComponents = 0;
    stbi_set_flip_vertically_on_load(false);
    unsigned char* data = stbi_load(filename.c_str(), &width, &height, &nrComponents, 0);

    if (data)
    {
        GLenum format = GL_RGB;
        if (nrComponents == 1)
            format = GL_RED;
        else if (nrComponents == 3)
            format = GL_RGB;
        else if (nrComponents == 4)
            format = GL_RGBA;

        glBindTexture(GL_TEXTURE_2D, textureID);
        glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, data);
        glGenerateMipmap(GL_TEXTURE_2D);

        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

        stbi_image_free(data);
    }
    else
    {
        std::cerr << "[Model Texture WARNING] No se pudo cargar textura en: " << filename << std::endl;
        stbi_image_free(data);
    }

    return textureID;
}
