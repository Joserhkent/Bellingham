#include "CapsuleMesh.h"
#include <cmath>
#include <vector>

struct CapsuleVertex
{
    glm::vec3 Position;
    glm::vec3 Normal;
    glm::vec2 TexCoords;
    glm::vec3 Color;
};

CapsuleMesh::CapsuleMesh(float radius, float height, int segments, int rings)
{
    generateCapsule(radius, height, segments, rings);
}

CapsuleMesh::~CapsuleMesh()
{
    if (VAO != 0) glDeleteVertexArrays(1, &VAO);
    if (VBO != 0) glDeleteBuffers(1, &VBO);
    if (EBO != 0) glDeleteBuffers(1, &EBO);
}

void CapsuleMesh::generateCapsule(float radius, float height, int segments, int rings)
{
    if (radius <= 0.0f) radius = 0.22f;
    if (height < 2.0f * radius) height = 2.0f * radius;

    float cylinderHeight = height - 2.0f * radius;
    float halfCyl = cylinderHeight * 0.5f;

    std::vector<CapsuleVertex> vertices;
    std::vector<unsigned int> indices;

    const float PI = 3.14159265358979323846f;

    // Generar hemisferio superior + cilindro + hemisferio inferior
    // latitud theta de -PI/2 (fondo) a +PI/2 (corona)
    int totalLat = rings * 2 + 1; // anillos de latitud

    for (int lat = 0; lat <= totalLat; ++lat)
    {
        float vFraction = static_cast<float>(lat) / static_cast<float>(totalLat);
        float theta = -PI * 0.5f + PI * vFraction; // -pi/2 a +pi/2
        float cosTheta = std::cos(theta);
        float sinTheta = std::sin(theta);

        // Desplazamiento en Y según la mitad superior o inferior
        float yCenter = (theta >= 0.0f) ? halfCyl : -halfCyl;
        float y = yCenter + radius * sinTheta;

        for (int lon = 0; lon <= segments; ++lon)
        {
            float uFraction = static_cast<float>(lon) / static_cast<float>(segments);
            float phi = 2.0f * PI * uFraction;
            float cosPhi = std::cos(phi);
            float sinPhi = std::sin(phi);

            float x = radius * cosTheta * cosPhi;
            float z = radius * cosTheta * sinPhi;

            glm::vec3 normal = glm::normalize(glm::vec3(cosTheta * cosPhi, sinTheta, cosTheta * sinPhi));
            // Elevar para que la base de la cápsula esté en y = 0
            glm::vec3 pos(x, y + halfCyl + radius, z);

            vertices.push_back({
                pos,
                normal,
                glm::vec2(uFraction, vFraction),
                glm::vec3(1.0f)
            });
        }
    }

    // Índices de triángulos (tiras entre anillos)
    for (int lat = 0; lat < totalLat; ++lat)
    {
        for (int lon = 0; lon < segments; ++lon)
        {
            int first  = lat * (segments + 1) + lon;
            int second = first + (segments + 1);

            indices.push_back(first);
            indices.push_back(second);
            indices.push_back(first + 1);

            indices.push_back(second);
            indices.push_back(second + 1);
            indices.push_back(first + 1);
        }
    }

    indexCount = static_cast<GLsizei>(indices.size());

    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);
    glGenBuffers(1, &EBO);

    glBindVertexArray(VAO);

    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(CapsuleVertex), vertices.data(), GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);

    // Atributo 0: Posición vec3
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(CapsuleVertex), (void*)offsetof(CapsuleVertex, Position));

    // Atributo 1: Normal vec3
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(CapsuleVertex), (void*)offsetof(CapsuleVertex, Normal));

    // Atributo 2: UVs vec2
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(CapsuleVertex), (void*)offsetof(CapsuleVertex, TexCoords));

    // Atributo 3: Color vec3
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, sizeof(CapsuleVertex), (void*)offsetof(CapsuleVertex, Color));

    glBindVertexArray(0);
}

void CapsuleMesh::draw() const
{
    if (VAO == 0 || indexCount == 0) return;
    glBindVertexArray(VAO);
    glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);
}
