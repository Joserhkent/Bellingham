#include "Entity.h"

Entity::Entity(int id, const std::string& name, Model* model)
    : id(id),
      name(name),
      transform(),
      model(model),
      cubeMesh(nullptr),
      localAABB(model ? model->getAABB() : AABB()),
      tintColor(1.0f, 1.0f, 1.0f),
      isSelected(false)
{
}

Entity::Entity(int id, const std::string& name, CubeMesh* cubeMesh, const AABB& aabb)
    : id(id),
      name(name),
      transform(),
      model(nullptr),
      cubeMesh(cubeMesh),
      localAABB(aabb),
      tintColor(1.0f, 1.0f, 1.0f),
      isSelected(false)
{
}

AABB Entity::getWorldAABB() const
{
    return localAABB.transform(transform.getModelMatrix());
}

bool Entity::intersectRay(const Ray& ray, float& tHit) const
{
    AABB worldBox = getWorldAABB();
    return worldBox.intersectRay(ray.origin, ray.direction, tHit);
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
