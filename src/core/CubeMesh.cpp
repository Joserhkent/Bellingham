#include "CubeMesh.h"

// 8 vértices únicos locales de referencia (esquinas de [-0.5, 0.5]^3)
static const std::vector<glm::vec3> uniqueVertices = {
    glm::vec3(-0.5f, -0.5f, -0.5f), // 0: Izq-Abajo-Atrás
    glm::vec3( 0.5f, -0.5f, -0.5f), // 1: Der-Abajo-Atrás
    glm::vec3( 0.5f,  0.5f, -0.5f), // 2: Der-Arriba-Atrás
    glm::vec3(-0.5f,  0.5f, -0.5f), // 3: Izq-Arriba-Atrás
    glm::vec3(-0.5f, -0.5f,  0.5f), // 4: Izq-Abajo-Frente
    glm::vec3( 0.5f, -0.5f,  0.5f), // 5: Der-Abajo-Frente
    glm::vec3( 0.5f,  0.5f,  0.5f), // 6: Der-Arriba-Frente
    glm::vec3(-0.5f,  0.5f,  0.5f)  // 7: Izq-Arriba-Frente
};

// 36 vértices de las 6 caras del cubo (12 triángulos)
static const float rawCubeVertices[] = {
    // Posiciones          // Colores (RGB)
    // Cara Frontal (Z = +0.5) - Rojo
    -0.5f, -0.5f,  0.5f,   0.90f, 0.30f, 0.23f,
     0.5f, -0.5f,  0.5f,   0.90f, 0.30f, 0.23f,
     0.5f,  0.5f,  0.5f,   0.90f, 0.30f, 0.23f,
     0.5f,  0.5f,  0.5f,   0.90f, 0.30f, 0.23f,
    -0.5f,  0.5f,  0.5f,   0.90f, 0.30f, 0.23f,
    -0.5f, -0.5f,  0.5f,   0.90f, 0.30f, 0.23f,

    // Cara Posterior (Z = -0.5) - Naranja
    -0.5f, -0.5f, -0.5f,   0.90f, 0.49f, 0.13f,
     0.5f,  0.5f, -0.5f,   0.90f, 0.49f, 0.13f,
     0.5f, -0.5f, -0.5f,   0.90f, 0.49f, 0.13f,
     0.5f,  0.5f, -0.5f,   0.90f, 0.49f, 0.13f,
    -0.5f, -0.5f, -0.5f,   0.90f, 0.49f, 0.13f,
    -0.5f,  0.5f, -0.5f,   0.90f, 0.49f, 0.13f,

    // Cara Izquierda (X = -0.5) - Amarillo
    -0.5f,  0.5f,  0.5f,   0.94f, 0.76f, 0.05f,
    -0.5f,  0.5f, -0.5f,   0.94f, 0.76f, 0.05f,
    -0.5f, -0.5f, -0.5f,   0.94f, 0.76f, 0.05f,
    -0.5f, -0.5f, -0.5f,   0.94f, 0.76f, 0.05f,
    -0.5f, -0.5f,  0.5f,   0.94f, 0.76f, 0.05f,
    -0.5f,  0.5f,  0.5f,   0.94f, 0.76f, 0.05f,

    // Cara Derecha (X = +0.5) - Azul
     0.5f,  0.5f,  0.5f,   0.20f, 0.59f, 0.85f,
     0.5f, -0.5f, -0.5f,   0.20f, 0.59f, 0.85f,
     0.5f,  0.5f, -0.5f,   0.20f, 0.59f, 0.85f,
     0.5f, -0.5f, -0.5f,   0.20f, 0.59f, 0.85f,
     0.5f,  0.5f,  0.5f,   0.20f, 0.59f, 0.85f,
     0.5f, -0.5f,  0.5f,   0.20f, 0.59f, 0.85f,

    // Cara Superior (Y = +0.5) - Verde
    -0.5f,  0.5f, -0.5f,   0.18f, 0.80f, 0.44f,
     0.5f,  0.5f,  0.5f,   0.18f, 0.80f, 0.44f,
     0.5f,  0.5f, -0.5f,   0.18f, 0.80f, 0.44f,
     0.5f,  0.5f,  0.5f,   0.18f, 0.80f, 0.44f,
    -0.5f,  0.5f, -0.5f,   0.18f, 0.80f, 0.44f,
    -0.5f,  0.5f,  0.5f,   0.18f, 0.80f, 0.44f,

    // Cara Inferior (Y = -0.5) - Morado
    -0.5f, -0.5f, -0.5f,   0.60f, 0.34f, 0.71f,
     0.5f, -0.5f, -0.5f,   0.60f, 0.34f, 0.71f,
     0.5f, -0.5f,  0.5f,   0.60f, 0.34f, 0.71f,
     0.5f, -0.5f,  0.5f,   0.60f, 0.34f, 0.71f,
    -0.5f, -0.5f,  0.5f,   0.60f, 0.34f, 0.71f,
    -0.5f, -0.5f, -0.5f,   0.60f, 0.34f, 0.71f
};

const std::vector<glm::vec3>& CubeMesh::getUniqueVertices()
{
    return uniqueVertices;
}

CubeMesh::CubeMesh()
    : VAO(0), VBO(0)
{
    setupMesh();
}

CubeMesh::~CubeMesh()
{
    if (VBO != 0)
        glDeleteBuffers(1, &VBO);
    if (VAO != 0)
        glDeleteVertexArrays(1, &VAO);
}

void CubeMesh::setupMesh()
{
    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);

    glBindVertexArray(VAO);

    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(rawCubeVertices), rawCubeVertices, GL_STATIC_DRAW);

    // Atributo 0: Posición vec3
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    // Atributo 1: Color vec3
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);

    glBindVertexArray(0);
}

void CubeMesh::draw() const
{
    glBindVertexArray(VAO);
    glDrawArrays(GL_TRIANGLES, 0, 36);
    glBindVertexArray(0);
}

bool CubeMesh::intersectRayTriangles(const Ray& worldRay, const glm::mat4& modelMatrix, float& tHit, glm::vec3& hitPoint) const
{
    float closestT = 1e9f;
    bool hitFound = false;

    // 12 triángulos, 3 vértices cada uno, 6 floats por vértice
    for (int i = 0; i < 36; i += 3)
    {
        glm::vec3 lv0(rawCubeVertices[i * 6 + 0],     rawCubeVertices[i * 6 + 1],     rawCubeVertices[i * 6 + 2]);
        glm::vec3 lv1(rawCubeVertices[(i + 1) * 6 + 0], rawCubeVertices[(i + 1) * 6 + 1], rawCubeVertices[(i + 1) * 6 + 2]);
        glm::vec3 lv2(rawCubeVertices[(i + 2) * 6 + 0], rawCubeVertices[(i + 2) * 6 + 1], rawCubeVertices[(i + 2) * 6 + 2]);

        glm::vec3 v0 = glm::vec3(modelMatrix * glm::vec4(lv0, 1.0f));
        glm::vec3 v1 = glm::vec3(modelMatrix * glm::vec4(lv1, 1.0f));
        glm::vec3 v2 = glm::vec3(modelMatrix * glm::vec4(lv2, 1.0f));

        float t, u, v;
        if (Ray::intersectTriangle(worldRay.origin, worldRay.direction, v0, v1, v2, t, u, v))
        {
            if (t > 1e-4f && t < closestT)
            {
                closestT = t;
                hitFound = true;
            }
        }
    }

    if (hitFound)
    {
        tHit = closestT;
        hitPoint = worldRay.getPoint(closestT);
        return true;
    }

    return false;
}
