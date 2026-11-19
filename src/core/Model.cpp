#include "Model.h"

#include <iostream>
#include <fstream>
#include <stb/stb_image.h>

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

    for (const auto& mesh : meshes)
    {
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

    std::cout << "[Model INFO] Modelo cargado exitosamente: " << path
              << " | Mallas: " << meshes.size()
              << " | Vertices: " << totalVertices
              << " | Indices: " << totalIndices
              << " | Dimensiones AABB: (" << localAABB.getSize().x << ", "
              << localAABB.getSize().y << ", " << localAABB.getSize().z << ")" << std::endl;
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
            vertex.Color = glm::vec3(mesh->mColors[0][i].r, mesh->mColors[0][i].g, mesh->mColors[0][i].b);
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
    if (mesh->mMaterialIndex < scene->mNumMaterials)
    {
        aiMaterial* material = scene->mMaterials[mesh->mMaterialIndex];

        // Mapas difusos
        std::vector<Texture> diffuseMaps = loadMaterialTextures(material, aiTextureType_DIFFUSE, "texture_diffuse");
        textures.insert(textures.end(), diffuseMaps.begin(), diffuseMaps.end());

        // Mapas especulares
        std::vector<Texture> specularMaps = loadMaterialTextures(material, aiTextureType_SPECULAR, "texture_specular");
        textures.insert(textures.end(), specularMaps.begin(), specularMaps.end());
    }

    totalVertices += vertices.size();
    totalIndices += indices.size();

    Mesh resultMesh(vertices, indices, textures);
    localAABB.expand(resultMesh.localAABB);

    return resultMesh;
}

std::vector<Texture> Model::loadMaterialTextures(aiMaterial* mat, aiTextureType type, const std::string& typeName)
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
            texture.id = TextureFromFile(str.C_Str(), directory);
            texture.type = typeName;
            texture.path = str.C_Str();
            textures.push_back(texture);
            textures_loaded.push_back(texture);
        }
    }

    return textures;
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
