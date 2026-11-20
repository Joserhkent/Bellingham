#pragma once

#include <vector>
#include <string>
#include <glm/glm.hpp>
#include "../core/AABB.h"
#include "../core/Shader.h"

class Entity;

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
    float stairCostFactor{1.6f}; // Factor de penalización fisiológica/biomecánica por descenso de escaleras

    NavGraph(bool usePabellonReal = false);
    ~NavGraph();

    void initDefaultBuildingGraph();
    void initPabellonPiso3Graph();

    // Actualiza dinámicamente el bloqueo de nodos y aristas calculando la intersección del
    // AABB del obstáculo inflado por el radio del avatar (r ~ 0.35 m) contra el ancho útil del pasillo
    void updateDynamicObstacle(const AABB& obstacleAABB, float avatarRadius = 0.35f, float corridorClearWidth = 2.0f);

    // Valida todas las aristas disparando un rayo a 1.0 m de altura contra la geometría del edificio
    void validateEdgesAgainstBuilding(const Entity& buildingEntity) const;

    // Busca el nodo más cercano en el mismo nivel de piso (o el más cercano global)
    int findClosestNode(const glm::vec3& currentPos) const;

    // Busca el nodo accesible más cercano desde una posición arbitraria sin colisionar con el obstáculo
    int findClosestReachableNode(const glm::vec3& currentPos, const AABB& obstacleAABB, float avatarRadius = 0.35f) const;

    // Algoritmo de búsqueda A* (A-Star) para calcular la ruta óptima
    std::vector<int> findPathAStar(int startNodeId, int goalNodeId) const;

    // Obtener las coordenadas tridimensionales de una lista de IDs de nodos
    std::vector<glm::vec3> getPathWaypoints(const std::vector<int>& pathNodeIds) const;

    // Renderizado 3D de las aristas del grafo mediante lineShader (verde=activa, rojo=bloqueada, gris=libre)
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
