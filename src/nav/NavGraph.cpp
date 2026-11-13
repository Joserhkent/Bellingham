#include "NavGraph.h"
#include <glad/gl.h>
#include <queue>
#include <unordered_map>
#include <algorithm>
#include <iostream>

NavGraph::NavGraph()
{
    initDefaultBuildingGraph();
}

NavGraph::~NavGraph()
{
    cleanGLBuffers();
}

void NavGraph::cleanGLBuffers()
{
    if (VBO != 0)
    {
        glDeleteBuffers(1, &VBO);
        VBO = 0;
    }
    if (VAO != 0)
    {
        glDeleteVertexArrays(1, &VAO);
        VAO = 0;
    }
    isGlInitialized = false;
}

void NavGraph::setupGLBuffers()
{
    if (isGlInitialized) return;

    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);

    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(glm::vec3), (void*)0);

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);

    isGlInitialized = true;
}

void NavGraph::initDefaultBuildingGraph()
{
    nodes.clear();
    edges.clear();

    // Nodos en el plano del gemelo digital (elevados ligeramente a y = 0.3 m para visibilidad)
    nodes.push_back({0, "Entrada / Sala 1 (Oeste)", glm::vec3(-6.0f, 0.3f, -1.0f), false});
    // Ruta A (Pasillo Principal Norte)
    nodes.push_back({1, "Acceso Norte Sala 1", glm::vec3(-3.0f, 0.3f, -4.5f), false});
    nodes.push_back({2, "Pasillo Principal A (Centro)", glm::vec3(0.0f, 0.3f, -4.5f), false});
    nodes.push_back({3, "Acceso Norte Sala 3", glm::vec3(3.5f, 0.3f, -4.5f), false});
    // Ruta B (Corredor Sur - Zona de Derrumbe)
    nodes.push_back({4, "Acceso Sur Sala 1", glm::vec3(-3.0f, 0.3f, 3.8f), false});
    nodes.push_back({5, "Corredor Sur B (Zona Obstáculo)", glm::vec3(-1.0f, 0.3f, 3.8f), false});
    nodes.push_back({6, "Acceso Sur Sala 3", glm::vec3(3.5f, 0.3f, 3.8f), false});
    // Destino
    nodes.push_back({7, "Salida de Emergencia / Sala 3", glm::vec3(6.5f, 0.3f, 0.0f), false});

    auto addEdge = [this](int from, int to)
    {
        float d = glm::distance(nodes[from].position, nodes[to].position);
        edges.push_back({from, to, d, false});
        edges.push_back({to, from, d, false});
    };

    // Aristas de la Ruta A
    addEdge(0, 1);
    addEdge(1, 2);
    addEdge(2, 3);
    addEdge(3, 7);

    // Aristas de la Ruta B
    addEdge(0, 4);
    addEdge(4, 5);
    addEdge(5, 6);
    addEdge(6, 7);
}

void NavGraph::updateDynamicObstacle(const AABB& obstacleAABB, float safetyMargin)
{
    AABB expandedAABB = obstacleAABB;
    expandedAABB.expand(obstacleAABB.min - glm::vec3(safetyMargin));
    expandedAABB.expand(obstacleAABB.max + glm::vec3(safetyMargin));

    // 1. Bloquear nodos contenidos dentro del AABB del obstáculo
    for (auto& node : nodes)
    {
        node.isBlocked = expandedAABB.contains(node.position);
    }

    // 2. Bloquear aristas si alguno de sus extremos está bloqueado o si el segmento cruza el AABB
    for (auto& edge : edges)
    {
        if (nodes[edge.from].isBlocked || nodes[edge.to].isBlocked)
        {
            edge.isBlocked = true;
            continue;
        }

        // Muestreo del segmento de arista para verificar si atraviesa el obstáculo
        const int SAMPLES = 8;
        bool crosses = false;
        glm::vec3 p0 = nodes[edge.from].position;
        glm::vec3 p1 = nodes[edge.to].position;

        for (int i = 1; i < SAMPLES; ++i)
        {
            float t = static_cast<float>(i) / static_cast<float>(SAMPLES);
            glm::vec3 samplePt = glm::mix(p0, p1, t);
            if (expandedAABB.contains(samplePt))
            {
                crosses = true;
                break;
            }
        }
        edge.isBlocked = crosses;
    }
}

std::vector<int> NavGraph::findPathAStar(int startNodeId, int goalNodeId) const
{
    if (startNodeId < 0 || startNodeId >= static_cast<int>(nodes.size()) ||
        goalNodeId < 0 || goalNodeId >= static_cast<int>(nodes.size()))
    {
        return {};
    }

    if (nodes[startNodeId].isBlocked || nodes[goalNodeId].isBlocked)
    {
        return {};
    }

    struct QueueItem
    {
        int nodeId;
        float priority; // f(n) = g(n) + h(n)
        bool operator>(const QueueItem& other) const { return priority > other.priority; }
    };

    std::priority_queue<QueueItem, std::vector<QueueItem>, std::greater<QueueItem>> openSet;
    std::unordered_map<int, int> cameFrom;
    std::unordered_map<int, float> gScore;

    for (const auto& node : nodes)
    {
        gScore[node.id] = 1e9f;
    }

    gScore[startNodeId] = 0.0f;
    float startH = glm::distance(nodes[startNodeId].position, nodes[goalNodeId].position);
    openSet.push({startNodeId, startH});

    while (!openSet.empty())
    {
        int current = openSet.top().nodeId;
        openSet.pop();

        if (current == goalNodeId)
        {
            // Reconstruir camino
            std::vector<int> path;
            int curr = goalNodeId;
            while (curr != startNodeId)
            {
                path.push_back(curr);
                curr = cameFrom[curr];
            }
            path.push_back(startNodeId);
            std::reverse(path.begin(), path.end());
            return path;
        }

        for (const auto& edge : edges)
        {
            if (edge.from != current || edge.isBlocked) continue;
            if (nodes[edge.to].isBlocked) continue;

            float tentativeG = gScore[current] + edge.cost;
            if (tentativeG < gScore[edge.to])
            {
                cameFrom[edge.to] = current;
                gScore[edge.to] = tentativeG;
                float fScore = tentativeG + glm::distance(nodes[edge.to].position, nodes[goalNodeId].position);
                openSet.push({edge.to, fScore});
            }
        }
    }

    return {}; // No hay ruta disponible
}

std::vector<glm::vec3> NavGraph::getPathWaypoints(const std::vector<int>& pathNodeIds) const
{
    std::vector<glm::vec3> waypoints;
    for (int id : pathNodeIds)
    {
        if (id >= 0 && id < static_cast<int>(nodes.size()))
        {
            waypoints.push_back(nodes[id].position);
        }
    }
    return waypoints;
}

void NavGraph::draw(const glm::mat4& view,
                    const glm::mat4& projection,
                    const Shader& lineShader,
                    const std::vector<int>& activePath) const
{
    if (nodes.empty() || edges.empty()) return;

    // Inicializar buffers si es la primera llamada en contexto OpenGL
    const_cast<NavGraph*>(this)->setupGLBuffers();

    lineShader.use();
    lineShader.setMat4("view", view);
    lineShader.setMat4("projection", projection);
    lineShader.setMat4("model", glm::mat4(1.0f));

    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);

    // Conjunto para identificación rápida de aristas que pertenecen a la ruta activa de A*
    auto isPathEdge = [&activePath](int u, int v) -> bool
    {
        for (size_t i = 0; i + 1 < activePath.size(); ++i)
        {
            if ((activePath[i] == u && activePath[i + 1] == v) ||
                (activePath[i] == v && activePath[i + 1] == u))
            {
                return true;
            }
        }
        return false;
    };

    // 1. Dibujar aristas inactivas y bloqueadas
    for (const auto& edge : edges)
    {
        if (edge.from >= edge.to) continue; // Dibujar cada arista no dirigida una sola vez

        bool onPath = isPathEdge(edge.from, edge.to);
        if (onPath) continue; // Las aristas de la ruta activa se dibujan al final con color destacado

        glm::vec3 lineVertices[2] = { nodes[edge.from].position, nodes[edge.to].position };
        glBufferData(GL_ARRAY_BUFFER, sizeof(lineVertices), lineVertices, GL_DYNAMIC_DRAW);

        if (edge.isBlocked)
        {
            lineShader.setVec3("lineColor", glm::vec3(0.95f, 0.15f, 0.15f)); // Rojo de bloqueo
        }
        else
        {
            lineShader.setVec3("lineColor", glm::vec3(0.20f, 0.50f, 0.85f)); // Azul de pasillo disponible
        }
        glDrawArrays(GL_LINES, 0, 2);
    }

    // 2. Dibujar aristas de la ruta activa A* con color verde esmeralda brillante
    for (size_t i = 0; i + 1 < activePath.size(); ++i)
    {
        int u = activePath[i];
        int v = activePath[i + 1];
        glm::vec3 lineVertices[2] = { nodes[u].position, nodes[v].position };
        glBufferData(GL_ARRAY_BUFFER, sizeof(lineVertices), lineVertices, GL_DYNAMIC_DRAW);

        lineShader.setVec3("lineColor", glm::vec3(0.15f, 0.95f, 0.35f)); // Verde de ruta óptima
        glDrawArrays(GL_LINES, 0, 2);
    }

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);
}
