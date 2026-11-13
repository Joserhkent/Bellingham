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

bool Entity::intersectRay(const Ray& ray, float& tHit, glm::vec3& hitPoint, bool useTrianglePrecision) const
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
    if (model)
    {
        return model->intersectRayTriangles(ray, modelMatrix, tHit, hitPoint);
    }
    else if (cubeMesh)
    {
        return cubeMesh->intersectRayTriangles(ray, modelMatrix, tHit, hitPoint);
    }

    tHit = tAABB;
    hitPoint = ray.getPoint(tAABB);
    return true;
}

void Entity::draw(const Shader& shader) const
{
    glm::mat4 modelMatrix = transform.getModelMatrix();
    shader.setMat4("model", modelMatrix);
    shader.setBool("isSelected", isSelected);
    shader.setVec3("tintColor", tintColor);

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
