#include "AABBRenderer.h"

AABBRenderer::AABBRenderer()
    : VAO(0), VBO(0), EBO(0)
{
    setupBuffers();
}

AABBRenderer::~AABBRenderer()
{
    if (EBO != 0) glDeleteBuffers(1, &EBO);
    if (VBO != 0) glDeleteBuffers(1, &VBO);
    if (VAO != 0) glDeleteVertexArrays(1, &VAO);
}

void AABBRenderer::setupBuffers()
{
    // 8 esquinas del cubo unitario centrado en (0,0,0)
    float vertices[] = {
        -0.5f, -0.5f, -0.5f, // 0
         0.5f, -0.5f, -0.5f, // 1
         0.5f,  0.5f, -0.5f, // 2
        -0.5f,  0.5f, -0.5f, // 3
        -0.5f, -0.5f,  0.5f, // 4
         0.5f, -0.5f,  0.5f, // 5
         0.5f,  0.5f,  0.5f, // 6
        -0.5f,  0.5f,  0.5f  // 7
    };

    // 12 aristas del cubo (líneas)
    unsigned int indices[] = {
        0, 1,  1, 2,  2, 3,  3, 0, // Cara trasera
        4, 5,  5, 6,  6, 7,  7, 4, // Cara delantera
        0, 4,  1, 5,  2, 6,  3, 7  // Conexiones laterales
    };

    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);
    glGenBuffers(1, &EBO);

    glBindVertexArray(VAO);

    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);

    glBindVertexArray(0);
}

void AABBRenderer::draw(const AABB& aabb, const Shader& lineShader, const glm::vec3& color) const
{
    if (!aabb.isValid()) return;

    glm::vec3 center = aabb.getCenter();
    glm::vec3 size = aabb.getSize();

    // Pequeño margen (+0.02) para que las líneas de la caja envolvente no z-fighteen con las caras
    size += glm::vec3(0.04f);

    glm::mat4 model = glm::mat4(1.0f);
    model = glm::translate(model, center);
    model = glm::scale(model, size);

    lineShader.use();
    lineShader.setMat4("model", model);
    lineShader.setVec3("lineColor", color);

    glBindVertexArray(VAO);
    glDrawElements(GL_LINES, 24, GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);
}
