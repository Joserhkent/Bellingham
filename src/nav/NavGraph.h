#pragma once

#include <vector>
#include <string>
#include <glm/glm.hpp>
#include "../core/AABB.h"
#include "../core/Shader.h"

struct NavNode
{
    int id;
    std::string name;
    glm::vec3 position;
    bool isBlocked{false};
};

struct NavEdge
{
    int from;
    int to;
    float cost;
    bool isBlocked{false};
};

class NavGraph
{
public:
    std::vector<NavNode> nodes;
    std::vector<NavEdge> edges;

    NavGraph();
    ~NavGraph();

    void initDefaultBuildingGraph();

    // Actualiza dinámicamente el bloqueo de nodos y aristas según el AABB del obstáculo
    void updateDynamicObstacle(const AABB& obstacleAABB, float safetyMargin = 0.5f);

    // Algoritmo de búsqueda A* (A-Star) para calcular la ruta óptima
    std::vector<int> findPathAStar(int startNodeId, int goalNodeId) const;

    // Obtener las coordenadas tridimensionales de una lista de IDs de nodos
    std::vector<glm::vec3> getPathWaypoints(const std::vector<int>& pathNodeIds) const;

    // Renderizado 3D de las aristas del grafo mediante lineShader
    void draw(const glm::mat4& view,
              const glm::mat4& projection,
              const Shader& lineShader,
              const std::vector<int>& activePath) const;

private:
    unsigned int VAO{0};
    unsigned int VBO{0};
    bool isGlInitialized{false};

    void setupGLBuffers();
    void cleanGLBuffers();
};
