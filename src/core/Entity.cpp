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
}

void Entity::resetTransform()
{
    transform = initialTransform;
}

AABB Entity::getWorldAABB() const
{
    return localAABB.transform(transform.getModelMatrix());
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
    glm::mat4 modelMatrix = transform.getModelMatrix();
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
    glm::mat4 modelMatrix = transform.getModelMatrix();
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
