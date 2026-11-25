#include "Mesh.h"
#include <cmath>

Mesh::Mesh(const std::vector<Vertex>& vertices,
           const std::vector<unsigned int>& indices,
           const std::vector<Texture>& textures)
    : vertices(vertices),
      baseVertices(vertices),
      indices(indices),
      textures(textures),
      VAO(0), VBO(0), EBO(0)
{
    computeAABB();
    setupMesh();
    bvh.build(this->vertices, this->indices);
}

Mesh::~Mesh()
{
    if (EBO != 0) glDeleteBuffers(1, &EBO);
    if (VBO != 0) glDeleteBuffers(1, &VBO);
    if (VAO != 0) glDeleteVertexArrays(1, &VAO);
    releaseMorphs();
}

Mesh::Mesh(Mesh&& other) noexcept
    : vertices(std::move(other.vertices)),
      baseVertices(std::move(other.baseVertices)),
      indices(std::move(other.indices)),
      textures(std::move(other.textures)),
      morphTargets(std::move(other.morphTargets)),
      hasMorphTargets(other.hasMorphTargets),
      morphDirty(other.morphDirty),
      materialName(std::move(other.materialName)),
      alphaMask(other.alphaMask),
      alphaCutoff(other.alphaCutoff),
      doubleSided(other.doubleSided),
      localAABB(other.localAABB),
      bvh(std::move(other.bvh)),
      useBVH(other.useBVH),
      VAO(other.VAO),
      VBO(other.VBO),
      EBO(other.EBO),
      morphTBO(other.morphTBO),
      morphTex(other.morphTex)
{
    other.morphTBO = other.morphTex = 0;
    other.VAO = 0;
    other.VBO = 0;
    other.EBO = 0;
}

Mesh& Mesh::operator=(Mesh&& other) noexcept
{
    if (this != &other)
    {
        if (EBO != 0) glDeleteBuffers(1, &EBO);
        if (VBO != 0) glDeleteBuffers(1, &VBO);
        if (VAO != 0) glDeleteVertexArrays(1, &VAO);
        releaseMorphs();

        vertices = std::move(other.vertices);
        baseVertices = std::move(other.baseVertices);
        indices = std::move(other.indices);
        textures = std::move(other.textures);
        morphTargets = std::move(other.morphTargets);
        hasMorphTargets = other.hasMorphTargets;
        morphDirty = other.morphDirty;
        materialName = std::move(other.materialName);
        morphTBO = other.morphTBO;
        morphTex = other.morphTex;
        other.morphTBO = other.morphTex = 0;
        alphaMask = other.alphaMask;
        alphaCutoff = other.alphaCutoff;
        doubleSided = other.doubleSided;
        localAABB = other.localAABB;
        bvh = std::move(other.bvh);
        useBVH = other.useBVH;
        VAO = other.VAO;
        VBO = other.VBO;
        EBO = other.EBO;

        other.VAO = 0;
        other.VBO = 0;
        other.EBO = 0;
    }
    return *this;
}

void Mesh::addMorphTarget(const MorphTarget& target)
{
    morphTargets.push_back(target);
    hasMorphTargets = true;
}

void Mesh::setMorphWeight(size_t index, float weight)
{
    if (index < morphTargets.size())
    {
        const float w = std::clamp(weight, 0.0f, 1.0f);
        // Solo si cambia: los visemas se fijan cada fotograma (también en reposo) y recalcular + subir la malla
        // entera a la GPU sin necesidad costaba varios ms por personaje
        if (std::abs(morphTargets[index].weight - w) > 1e-4f) { morphTargets[index].weight = w; morphDirty = true; }
    }
}

void Mesh::setMorphWeight(const std::string& name, float weight)
{
    for (auto& mt : morphTargets)
    {
        if (mt.name == name)
        {
            const float w = std::clamp(weight, 0.0f, 1.0f);
            if (std::abs(mt.weight - w) > 1e-4f) { mt.weight = w; morphDirty = true; }
            return;
        }
    }
}

void Mesh::releaseMorphs() const
{
    if (morphTex != 0) glDeleteTextures(1, &morphTex);
    if (morphTBO != 0) glDeleteBuffers(1, &morphTBO);
    morphTex = morphTBO = 0;
}

void Mesh::uploadMorphs() const
{
    if (morphTargets.empty()) return;
    releaseMorphs();
    const size_t count = vertices.size();
    std::vector<glm::vec4> data(morphTargets.size() * count * 2, glm::vec4(0.0f));
    for (size_t t = 0; t < morphTargets.size(); ++t)
        for (size_t i = 0; i < count; ++i)
        {
            const auto& mt = morphTargets[t];
            if (i < mt.positionDeltas.size()) data[(t * count + i) * 2] = glm::vec4(mt.positionDeltas[i], 0.0f);
            if (i < mt.normalDeltas.size()) data[(t * count + i) * 2 + 1] = glm::vec4(mt.normalDeltas[i], 0.0f);
        }
    glGenBuffers(1, &morphTBO);
    glBindBuffer(GL_TEXTURE_BUFFER, morphTBO);
    glBufferData(GL_TEXTURE_BUFFER, static_cast<GLsizeiptr>(data.size() * sizeof(glm::vec4)), data.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_TEXTURE_BUFFER, 0);
    glGenTextures(1, &morphTex);
    glActiveTexture(GL_TEXTURE0 + 9);
    glBindTexture(GL_TEXTURE_BUFFER, morphTex);
    glTexBuffer(GL_TEXTURE_BUFFER, GL_RGBA32F, morphTBO);
    glActiveTexture(GL_TEXTURE0);
}

// Antes los visemas se mezclaban en la CPU y se resubía la malla entera (con posible espera de la GPU) cada
// fotograma mientras alguien hablaba. Ahora el vertex shader suma los deltas y por fotograma solo viajan los pesos.
bool Mesh::bindMorphs(const Shader& shader) const
{
    constexpr int kMaxActive = 8, kUnit = 9;
    int n = 0;
    static const std::string kIndex[kMaxActive] = { "u_MorphTarget[0]", "u_MorphTarget[1]", "u_MorphTarget[2]", "u_MorphTarget[3]",
                                                    "u_MorphTarget[4]", "u_MorphTarget[5]", "u_MorphTarget[6]", "u_MorphTarget[7]" };
    static const std::string kWeight[kMaxActive] = { "u_MorphWeight[0]", "u_MorphWeight[1]", "u_MorphWeight[2]", "u_MorphWeight[3]",
                                                     "u_MorphWeight[4]", "u_MorphWeight[5]", "u_MorphWeight[6]", "u_MorphWeight[7]" };
    for (size_t t = 0; t < morphTargets.size() && n < kMaxActive; ++t)
    {
        if (morphTargets[t].weight <= 1e-4f) continue;
        shader.setInt(kIndex[n], static_cast<int>(t));
        shader.setFloat(kWeight[n], morphTargets[t].weight);
        ++n;
    }
    morphDirty = false;
    if (n == 0) return false;
    if (morphTex == 0) uploadMorphs();
    glActiveTexture(GL_TEXTURE0 + kUnit);
    glBindTexture(GL_TEXTURE_BUFFER, morphTex);
    shader.setInt("u_MorphVertexCount", static_cast<int>(vertices.size()));
    shader.setInt("u_MorphCount", n);
    return true;
}

void Mesh::computeAABB()
{
    localAABB = AABB();
    for (const auto& v : vertices)
    {
        localAABB.expand(v.Position);
    }
}

void Mesh::setupMesh()
{
    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);
    glGenBuffers(1, &EBO);

    glBindVertexArray(VAO);

    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), &vertices[0], GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), &indices[0], GL_STATIC_DRAW);

    // Atributo 0: Posición vec3
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, Position));

    // Atributo 1: Normal vec3
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, Normal));

    // Atributo 2: Coordenadas UV vec2
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, TexCoords));

    // Atributo 3: Color de vértice vec3
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, Color));

    // Atributo 4: Tangente vec3 (para Normal Mapping)
    glEnableVertexAttribArray(4);
    glVertexAttribPointer(4, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, Tangent));

    // Atributo 5: Bitangente vec3
    glEnableVertexAttribArray(5);
    glVertexAttribPointer(5, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, Bitangent));

    // Atributo 6: IDs de Huesos ivec4 (para GPU Skeletal Skinning)
    glEnableVertexAttribArray(6);
    glVertexAttribIPointer(6, 4, GL_INT, sizeof(Vertex), (void*)offsetof(Vertex, BoneIDs));

    // Atributo 7: Pesos de Huesos vec4 (para GPU Skeletal Skinning)
    glEnableVertexAttribArray(7);
    glVertexAttribPointer(7, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, Weights));

    glBindVertexArray(0);
}

void Mesh::draw(const Shader& shader) const
{
    const bool morphing = hasMorphTargets && bindMorphs(shader);

    unsigned int diffuseNr = 1;
    unsigned int specularNr = 1;

    bool hasDiffTexture = false;
    bool hasOwnNormal = false, hasOwnRoughness = false;
    constexpr int kRoughnessUnit = 8;
    constexpr int kNormalUnit = 7;  // unidad propia: Entity usa la 3 para su normalMap de material

    for (unsigned int i = 0; i < textures.size(); ++i)
    {
        glActiveTexture(GL_TEXTURE0 + i);

        std::string number;
        std::string name = textures[i].type;
        if (name == "texture_diffuse")
        {
            number = std::to_string(diffuseNr++);
            hasDiffTexture = true;
        }
        else if (name == "texture_specular")
        {
            number = std::to_string(specularNr++);
        }
        else if (name == "texture_normal")
        {
            if (!hasOwnNormal)
            {
                glActiveTexture(GL_TEXTURE0 + kNormalUnit);
                glBindTexture(GL_TEXTURE_2D, textures[i].id);
                shader.setInt("normalMap", kNormalUnit);
                hasOwnNormal = true;
            }
            continue;
        }
        else if (name == "texture_roughness")
        {
            glActiveTexture(GL_TEXTURE0 + kRoughnessUnit);
            glBindTexture(GL_TEXTURE_2D, textures[i].id);
            shader.setInt("roughnessMap", kRoughnessUnit);
            hasOwnRoughness = true;
            continue;
        }

        shader.setInt((name + number).c_str(), static_cast<int>(i));
        glBindTexture(GL_TEXTURE_2D, textures[i].id);
    }

    shader.setBool("hasTexture", hasDiffTexture);
    if (hasOwnNormal) shader.setBool("hasNormalMap", true);
    if (hasOwnRoughness) shader.setBool("hasRoughnessMap", true);
    // Alpha clip (glTF alphaMode MASK): el fragment shader y el de sombras descartan alfa < corte
    shader.setBool("u_AlphaMask", alphaMask && hasDiffTexture);
    shader.setFloat("u_AlphaCutoff", alphaCutoff);
    const bool cullWasOn = glIsEnabled(GL_CULL_FACE);
    if (doubleSided && cullWasOn) glDisable(GL_CULL_FACE);

    // Dibujar elementos indexados mediante EBO
    glBindVertexArray(VAO);
    glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(indices.size()), GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);

    if (morphing) shader.setInt("u_MorphCount", 0);
    if (doubleSided && cullWasOn) glEnable(GL_CULL_FACE);
    if (alphaMask) shader.setBool("u_AlphaMask", false);
    if (hasOwnNormal) shader.setBool("hasNormalMap", false);
    if (hasOwnRoughness) shader.setBool("hasRoughnessMap", false);

    // Restaurar textura activa
    glActiveTexture(GL_TEXTURE0);
}

bool Mesh::intersectRayTriangles(const Ray& worldRay, const glm::mat4& modelMatrix, float& tHit, glm::vec3& hitPoint, Vertex* outClosestVertex) const
{
    if (bvh.isBuilt)
    {
        // Transformar rayo de espacio de mundo a espacio local de la malla
        glm::mat4 invModel = glm::inverse(modelMatrix);
        glm::vec3 localOrigin = glm::vec3(invModel * glm::vec4(worldRay.origin, 1.0f));
        glm::vec3 localDir = glm::normalize(glm::vec3(invModel * glm::vec4(worldRay.direction, 0.0f)));
        Ray localRay(localOrigin, localDir);

        float tLocal = 0.0f;
        glm::vec3 localHit(0.0f);
        bool hit = false;

        if (useBVH)
        {
            hit = bvh.intersectRay(localRay, tLocal, localHit, outClosestVertex);
        }
        else
        {
            hit = bvh.intersectRayLinear(localRay, tLocal, localHit, outClosestVertex);
        }

        if (hit)
        {
            hitPoint = glm::vec3(modelMatrix * glm::vec4(localHit, 1.0f));
            tHit = glm::dot(hitPoint - worldRay.origin, worldRay.direction);
            return true;
        }
        return false;
    }

    float closestT = 1e9f;
    bool hitFound = false;
    Vertex bestVertex;

    if (!indices.empty())
    {
        for (size_t i = 0; i + 2 < indices.size(); i += 3)
        {
            const auto& vert0 = vertices[indices[i]];
            const auto& vert1 = vertices[indices[i + 1]];
            const auto& vert2 = vertices[indices[i + 2]];

            glm::vec3 v0 = glm::vec3(modelMatrix * glm::vec4(vert0.Position, 1.0f));
            glm::vec3 v1 = glm::vec3(modelMatrix * glm::vec4(vert1.Position, 1.0f));
            glm::vec3 v2 = glm::vec3(modelMatrix * glm::vec4(vert2.Position, 1.0f));

            float t, u, v;
            if (Ray::intersectTriangle(worldRay.origin, worldRay.direction, v0, v1, v2, t, u, v))
            {
                if (t > 1e-4f && t < closestT)
                {
                    closestT = t;
                    hitFound = true;
                    glm::vec3 pt = worldRay.getPoint(t);
                    float d0 = glm::distance(v0, pt);
                    float d1 = glm::distance(v1, pt);
                    float d2 = glm::distance(v2, pt);
                    if (d0 <= d1 && d0 <= d2) bestVertex = vert0;
                    else if (d1 <= d0 && d1 <= d2) bestVertex = vert1;
                    else bestVertex = vert2;
                }
            }
        }
    }
    else
    {
        for (size_t i = 0; i + 2 < vertices.size(); i += 3)
        {
            const auto& vert0 = vertices[i];
            const auto& vert1 = vertices[i + 1];
            const auto& vert2 = vertices[i + 2];

            glm::vec3 v0 = glm::vec3(modelMatrix * glm::vec4(vert0.Position, 1.0f));
            glm::vec3 v1 = glm::vec3(modelMatrix * glm::vec4(vert1.Position, 1.0f));
            glm::vec3 v2 = glm::vec3(modelMatrix * glm::vec4(vert2.Position, 1.0f));

            float t, u, v;
            if (Ray::intersectTriangle(worldRay.origin, worldRay.direction, v0, v1, v2, t, u, v))
            {
                if (t > 1e-4f && t < closestT)
                {
                    closestT = t;
                    hitFound = true;
                    glm::vec3 pt = worldRay.getPoint(t);
                    float d0 = glm::distance(v0, pt);
                    float d1 = glm::distance(v1, pt);
                    float d2 = glm::distance(v2, pt);
                    if (d0 <= d1 && d0 <= d2) bestVertex = vert0;
                    else if (d1 <= d0 && d1 <= d2) bestVertex = vert1;
                    else bestVertex = vert2;
                }
            }
        }
    }

    if (hitFound)
    {
        tHit = closestT;
        hitPoint = worldRay.getPoint(closestT);
        if (outClosestVertex)
        {
            *outClosestVertex = bestVertex;
        }
        return true;
    }

    return false;
}
