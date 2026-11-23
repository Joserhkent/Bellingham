#include "Entity.h"

Entity::Entity(int id, const std::string& name, Model* model)
    : id(id),
      name(name),
      transform(),
      initialTransform(),
      model(model),
      cubeMesh(nullptr),
      localAABB(model ? model->getAABB() : AABB()),
      tintColor(1.0f, 1.0f, 1.0f),
      isSelected(false)
{
    initialTransform = transform;
}

Entity::Entity(int id, const std::string& name, CubeMesh* cubeMesh, const AABB& aabb)
    : id(id),
      name(name),
      transform(),
      initialTransform(),
      model(nullptr),
      cubeMesh(cubeMesh),
      localAABB(aabb),
      tintColor(1.0f, 1.0f, 1.0f),
      isSelected(false)
{
    initialTransform = transform;
}

void Entity::setInitialTransform(const Transform& t)
{
    transform = t;
    initialTransform = t;
    setDirty();
}

void Entity::resetTransform()
{
    transform = initialTransform;
    setDirty();
}

void Entity::addChild(Entity* child)
{
    if (!child) return;
    child->setParent(this);
    children.push_back(child);
}

void Entity::removeChild(Entity* child)
{
    if (!child) return;
    for (auto it = children.begin(); it != children.end(); ++it)
    {
        if (*it == child)
        {
            (*it)->parent = nullptr;
            (*it)->setDirty();
            children.erase(it);
            break;
        }
    }
}

void Entity::setParent(Entity* newParent)
{
    parent = newParent;
    setDirty();
}

void Entity::setDirty()
{
    m_isDirty = true;
    for (auto* child : children)
    {
        if (child) child->setDirty();
    }
}

glm::mat4 Entity::getWorldMatrix() const
{
    // Si la entidad o su padre han cambiado, se recalcula la matriz de mundo
    glm::mat4 localMat = transform.getModelMatrix();
    if (parent)
    {
        m_worldMatrix = parent->getWorldMatrix() * localMat;
    }
    else
    {
        m_worldMatrix = localMat;
    }
    m_isDirty = false;
    return m_worldMatrix;
}

void Entity::updateSelfAndChild()
{
    setDirty();
    getWorldMatrix();
    for (auto* child : children)
    {
        if (child) child->updateSelfAndChild();
    }
}

AABB Entity::getWorldAABB() const
{
    return localAABB.transform(getWorldMatrix());
}

bool Entity::intersectRay(const Ray& ray, float& tHit, glm::vec3& hitPoint, bool useTrianglePrecision, Vertex* outClosestVertex) const
{
    // Fase A: Filtro espacial (Broad Phase) contra AABB en espacio de mundo
    AABB worldBox = getWorldAABB();
    float tAABB = 0.0f;
    if (!worldBox.intersectRay(ray.origin, ray.direction, tAABB))
    {
        return false;
    }

    // Si no se requiere precisión de triángulo, retornar el impacto de AABB
    if (!useTrianglePrecision)
    {
        tHit = tAABB;
        hitPoint = ray.getPoint(tAABB);
        return true;
    }

    // Fase B: Intersección geométrica exacta (Narrow Phase) con algoritmo Möller-Trumbore
    glm::mat4 modelMatrix = getWorldMatrix();
    bool hit = false;
    Vertex closestVert;
    if (model)
    {
        hit = model->intersectRayTriangles(ray, modelMatrix, tHit, hitPoint, &closestVert);
    }
    else if (cubeMesh)
    {
        hit = cubeMesh->intersectRayTriangles(ray, modelMatrix, tHit, hitPoint);
        closestVert.Position = glm::vec3(glm::inverse(modelMatrix) * glm::vec4(hitPoint, 1.0f));
        closestVert.Normal = glm::normalize(closestVert.Position);
    }

    if (hit)
    {
        lastHitVertex = closestVert;
        hasHitVertex = true;
        lastHit = HitInfo{};
        if (model && model->lastHitMesh >= 0)
        {
            const BVH& b = model->meshes[model->lastHitMesh].bvh;
            if (b.lastHitTriangle >= 0)
            {
                lastHit.valid = true;
                lastHit.mesh = model->lastHitMesh;
                lastHit.triangle = b.lastHitTriangle;
                lastHit.barycentric = glm::vec3(1.0f - b.lastHitUV.x - b.lastHitUV.y, b.lastHitUV.x, b.lastHitUV.y);
                for (int k = 0; k < 3; ++k) lastHit.worldVertices[k] = glm::vec3(modelMatrix * glm::vec4(b.lastHitTri[k], 1.0f));
                lastHit.worldNormal = glm::normalize(glm::cross(lastHit.worldVertices[1] - lastHit.worldVertices[0],
                                                                lastHit.worldVertices[2] - lastHit.worldVertices[0]));
            }
        }
        if (outClosestVertex)
        {
            *outClosestVertex = closestVert;
        }
        return true;
    }

    return false;
}

void Entity::draw(const Shader& shader) const
{
    glm::mat4 modelMatrix = getWorldMatrix();
    shader.setMat4("model", modelMatrix);
    shader.setBool("isSelected", isSelected);
    shader.setVec3("tintColor", tintColor);

    shader.setVec3("material.ambient", material.ambient);
    shader.setVec3("material.diffuse", material.diffuse);
    shader.setVec3("material.specular", material.specular);
    shader.setFloat("material.shininess", material.shininess);

    if (material.hasDiffuseMap)
    {
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, material.diffuseMap);
        shader.setInt("texture_diffuse1", 0);
        shader.setBool("hasTexture", true);
    }
    if (material.hasSpecularMap)
    {
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, material.specularMap);
        shader.setInt("texture_specular1", 1);
        shader.setBool("hasSpecularMap", true);
    }
    else
    {
        shader.setBool("hasSpecularMap", false);
    }

    if (material.hasNormalMap)
    {
        glActiveTexture(GL_TEXTURE3);
        glBindTexture(GL_TEXTURE_2D, material.normalMap);
        shader.setInt("normalMap", 3);
        shader.setBool("hasNormalMap", true);
    }
    else
    {
        shader.setBool("hasNormalMap", false);
    }

    if (material.hasRoughnessMap)
    {
        glActiveTexture(GL_TEXTURE4);
        glBindTexture(GL_TEXTURE_2D, material.roughnessMap);
        shader.setInt("roughnessMap", 4);
        shader.setBool("hasRoughnessMap", true);
    }
    else
    {
        shader.setBool("hasRoughnessMap", false);
    }

    if (model)
    {
        model->draw(shader);
    }
    else if (cubeMesh)
    {
        cubeMesh->draw();
    }
}

size_t Entity::getMeshCount() const
{
    if (model) return model->getMeshCount();
    if (cubeMesh) return 1;
    return 0;
}

size_t Entity::getVertexCount() const
{
    if (model) return model->getTotalVertices();
    if (cubeMesh) return 36;
    return 0;
}

size_t Entity::getIndexCount() const
{
    if (model) return model->getTotalIndices();
    if (cubeMesh) return 36;
    return 0;
}
