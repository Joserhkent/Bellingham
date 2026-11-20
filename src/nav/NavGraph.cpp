#include "NavGraph.h"
#include "../core/Entity.h"
#include "../core/Ray.h"
#include <glad/gl.h>
#include <queue>
#include <unordered_map>
#include <algorithm>
#include <iostream>

NavGraph::NavGraph(bool usePabellonReal)
{
    if (usePabellonReal)
    {
        initPabellonPiso3Graph();
    }
    else
    {
        initDefaultBuildingGraph();
    }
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

void NavGraph::initPabellonPiso3Graph()
{
    nodes.clear();
    edges.clear();

    const float y_p3 = 6.00f; // Cota del piso 3 sobre la rasante de Planta Baja (2 pisos x 3.00 m)

    // 1. Salidas verticales y pasillo longitudinal central (z = 0.0 m) en Piso 3
    nodes.push_back({0, "Escalera Oeste (Piso 3)", glm::vec3(-29.75f, y_p3, 0.0f), false});
    nodes.push_back({1, "Puerta Escalera Oeste", glm::vec3(-29.0f, y_p3, 0.0f), false});
    nodes.push_back({2, "Pasillo Frente Servidores", glm::vec3(-18.0f, y_p3, 0.0f), false});
    nodes.push_back({3, "Pasillo Frente Lab 1", glm::vec3(-14.8f, y_p3, 0.0f), false});
    nodes.push_back({4, "Pasillo Tramo Oeste Central", glm::vec3(-10.0f, y_p3, 0.0f), false});
    nodes.push_back({5, "Pasillo Frente Sala Docentes", glm::vec3(-5.2f, y_p3, 0.0f), false});
    nodes.push_back({6, "Pasillo Frente Lab 2", glm::vec3(-1.1f, y_p3, 0.0f), false});
    nodes.push_back({7, "Pasillo Centro Pabellon", glm::vec3(4.0f, y_p3, 0.0f), false});
    nodes.push_back({8, "Pasillo Tramo Este Central", glm::vec3(10.0f, y_p3, 0.0f), false});
    nodes.push_back({9, "Pasillo Frente Aula Grados", glm::vec3(14.6f, y_p3, 0.0f), false});
    nodes.push_back({10, "Pasillo Frente Lab 3", glm::vec3(15.75f, y_p3, 0.0f), false});
    nodes.push_back({11, "Pasillo Tramo Este Final", glm::vec3(23.0f, y_p3, 0.0f), false});
    nodes.push_back({12, "Puerta Escalera Este", glm::vec3(29.0f, y_p3, 0.0f), false});
    nodes.push_back({13, "Escalera Este (Piso 3)", glm::vec3(29.75f, y_p3, 0.0f), false});

    // 2. Ambientes y vanos de puertas en Piso 3 (Norte: z < 0 | Sur: z > 0)
    // Lab 1 (Sistemas, Norte)
    nodes.push_back({14, "Puerta Lab 1", glm::vec3(-14.8f, y_p3, -1.2f), false});
    nodes.push_back({15, "Interior Lab 1 (Sistemas)", glm::vec3(-21.0f, y_p3, -6.0f), false});

    // Lab 2 (Redes, Norte)
    nodes.push_back({16, "Puerta Lab 2", glm::vec3(-1.1f, y_p3, -1.2f), false});
    nodes.push_back({17, "Interior Lab 2 (Redes)", glm::vec3(0.0f, y_p3, -6.0f), false});

    // Lab 3 (IA y Graficos, Norte)
    nodes.push_back({18, "Puerta Lab 3", glm::vec3(15.75f, y_p3, -1.2f), false});
    nodes.push_back({19, "Interior Lab 3 (IA y Graficos)", glm::vec3(21.0f, y_p3, -6.0f), false});

    // Servidores / Data Center (Sur)
    nodes.push_back({20, "Puerta Servidores", glm::vec3(-18.0f, y_p3, 1.2f), false});
    nodes.push_back({21, "Interior Servidores / Data Center", glm::vec3(-22.5f, y_p3, 6.0f), false});

    // Sala de Docentes (Sur)
    nodes.push_back({22, "Puerta Sala Docentes", glm::vec3(-5.2f, y_p3, 1.2f), false});
    nodes.push_back({23, "Interior Sala Docentes", glm::vec3(-3.0f, y_p3, 6.0f), false});

    // Aula de Grados y Conferencias (Sur)
    nodes.push_back({24, "Puerta Aula Grados", glm::vec3(14.6f, y_p3, 1.2f), false});
    nodes.push_back({25, "Interior Aula Grados y Conferencias", glm::vec3(20.0f, y_p3, 6.0f), false});

    // 3. Descenso por Escalera Oeste hacia Planta Baja (Nivel 0.00 m)
    nodes.push_back({26, "Inicio Tramo 1 Oeste (P3)", glm::vec3(-30.5f, 6.00f, -0.80f), false});
    nodes.push_back({27, "Descanso 1 Oeste (Piso 2.5)", glm::vec3(-33.5f, 4.50f, -0.80f), false});
    nodes.push_back({28, "Giro Descanso 1 Oeste", glm::vec3(-33.5f, 4.50f, 0.80f), false});
    nodes.push_back({29, "Descanso Nivel 2 Oeste (Piso 2.0)", glm::vec3(-30.5f, 3.00f, 0.80f), false});
    nodes.push_back({30, "Giro Nivel 2 Oeste", glm::vec3(-30.5f, 3.00f, -0.80f), false});
    nodes.push_back({31, "Descanso 2 Oeste (Piso 1.5)", glm::vec3(-33.5f, 1.50f, -0.80f), false});
    nodes.push_back({32, "Giro Descanso 2 Oeste", glm::vec3(-33.5f, 1.50f, 0.80f), false});
    nodes.push_back({33, "Llegada Planta Baja Oeste", glm::vec3(-30.5f, 0.00f, 0.80f), false});
    nodes.push_back({34, "Puerta Salida Sur Oeste (PB)", glm::vec3(-30.13f, 0.00f, 11.325f), false});
    nodes.push_back({35, "Zona Segura Exterior Oeste", glm::vec3(-30.13f, 0.02f, 16.0f), false});

    // 4. Descenso por Escalera Este hacia Planta Baja (Nivel 0.00 m)
    nodes.push_back({36, "Inicio Tramo 1 Este (P3)", glm::vec3(30.5f, 6.00f, -0.80f), false});
    nodes.push_back({37, "Descanso 1 Este (Piso 2.5)", glm::vec3(33.5f, 4.50f, -0.80f), false});
    nodes.push_back({38, "Giro Descanso 1 Este", glm::vec3(33.5f, 4.50f, 0.80f), false});
    nodes.push_back({39, "Descanso Nivel 2 Este (Piso 2.0)", glm::vec3(30.5f, 3.00f, 0.80f), false});
    nodes.push_back({40, "Giro Nivel 2 Este", glm::vec3(30.5f, 3.00f, -0.80f), false});
    nodes.push_back({41, "Descanso 2 Este (Piso 1.5)", glm::vec3(33.5f, 1.50f, -0.80f), false});
    nodes.push_back({42, "Giro Descanso 2 Este", glm::vec3(33.5f, 1.50f, 0.80f), false});
    nodes.push_back({43, "Llegada Planta Baja Este", glm::vec3(30.5f, 0.00f, 0.80f), false});
    nodes.push_back({44, "Puerta Salida Sur Este (PB)", glm::vec3(30.13f, 0.00f, 11.325f), false});
    nodes.push_back({45, "Zona Segura Exterior Este", glm::vec3(30.13f, 0.02f, 16.0f), false});

    // 5. Zona Segura Principal en Explanada Exterior (Punto de Encuentro Central)
    nodes.push_back({46, "Zona Segura Central (Punto de Encuentro)", glm::vec3(0.0f, 0.02f, 16.0f), false});

    auto addEdge = [this](int from, int to, bool isStair = false)
    {
        float d = glm::distance(nodes[from].position, nodes[to].position);
        float cost = isStair ? (d * stairCostFactor) : d;
        edges.push_back({from, to, cost, false});
        edges.push_back({to, from, cost, false});
    };

    // Troncal central longitudinal del pasillo (Piso 3)
    addEdge(0, 1);
    addEdge(1, 2);
    addEdge(2, 3);
    addEdge(3, 4);
    addEdge(4, 5);
    addEdge(5, 6);
    addEdge(6, 7);
    addEdge(7, 8);
    addEdge(8, 9);
    addEdge(9, 10);
    addEdge(10, 11);
    addEdge(11, 12);
    addEdge(12, 13);

    // Conexiones de vanos y aulas a la troncal del pasillo
    // Lab 1
    addEdge(3, 14);
    addEdge(14, 15);

    // Lab 2
    addEdge(6, 16);
    addEdge(16, 17);

    // Lab 3
    addEdge(10, 18);
    addEdge(18, 19);

    // Servidores
    addEdge(2, 20);
    addEdge(20, 21);

    // Sala Docentes
    addEdge(5, 22);
    addEdge(22, 23);

    // Aula Grados
    addEdge(9, 24);
    addEdge(24, 25);

    // Tramos de Escalera Oeste (descenso vertical Piso 3 -> Planta Baja)
    addEdge(0, 26, false);
    addEdge(26, 27, true);
    addEdge(27, 28, false);
    addEdge(28, 29, true);
    addEdge(29, 30, false);
    addEdge(30, 31, true);
    addEdge(31, 32, false);
    addEdge(32, 33, true);
    addEdge(33, 34, false);
    addEdge(34, 35, false);
    addEdge(35, 46, false);

    // Tramos de Escalera Este (descenso vertical Piso 3 -> Planta Baja)
    addEdge(13, 36, false);
    addEdge(36, 37, true);
    addEdge(37, 38, false);
    addEdge(38, 39, true);
    addEdge(39, 40, false);
    addEdge(40, 41, true);
    addEdge(41, 42, false);
    addEdge(42, 43, true);
    addEdge(43, 44, false);
    addEdge(44, 45, false);
    addEdge(45, 46, false);
}

void NavGraph::updateDynamicObstacle(const AABB& obstacleAABB, float avatarRadius, float corridorClearWidth)
{
    // AABB del obstáculo inflado geométricamente por el radio del avatar (r ~ 0.35 m)
    AABB inflatedAABB(obstacleAABB.min - glm::vec3(avatarRadius), obstacleAABB.max + glm::vec3(avatarRadius));

    // 1. Bloquear nodos contenidos dentro del AABB inflado
    for (auto& node : nodes)
    {
        node.isBlocked = inflatedAABB.contains(node.position);
    }

    // 2. Bloquear aristas si alguno de sus extremos está bloqueado, si el segmento cruza el AABB inflado,
    // o si el espacio remanente en el ancho útil del pasillo es menor que el gálibo del avatar (2*r = 0.70 m)
    for (auto& edge : edges)
    {
        if (nodes[edge.from].isBlocked || nodes[edge.to].isBlocked)
        {
            edge.isBlocked = true;
            continue;
        }

        const int SAMPLES = 12;
        bool blocked = false;
        glm::vec3 p0 = nodes[edge.from].position;
        glm::vec3 p1 = nodes[edge.to].position;

        for (int i = 0; i <= SAMPLES; ++i)
        {
            float t = static_cast<float>(i) / static_cast<float>(SAMPLES);
            glm::vec3 samplePt = glm::mix(p0, p1, t);
            if (inflatedAABB.contains(samplePt))
            {
                blocked = true;
                break;
            }
        }

        // Verificación de constricción de gálibo transversal (ancho útil del pasillo)
        if (!blocked)
        {
            float zMin = std::min(p0.z, p1.z);
            float zMax = std::max(p0.z, p1.z);
            float xMin = std::min(p0.x, p1.x);
            float xMax = std::max(p0.x, p1.x);

            bool overlapsZ = (zMax >= inflatedAABB.min.z && zMin <= inflatedAABB.max.z);
            bool overlapsX = (xMax >= inflatedAABB.min.x && xMin <= inflatedAABB.max.x);

            if (overlapsZ && overlapsX)
            {
                // Si el ancho transversal ocupado por el obstáculo deja un espacio útil < 2 * r (0.70 m)
                float obsTransverse = obstacleAABB.max.x - obstacleAABB.min.x;
                float freeWidth = corridorClearWidth - obsTransverse;
                if (freeWidth < (2.0f * avatarRadius))
                {
                    blocked = true;
                }
            }
        }

        edge.isBlocked = blocked;
    }
}

void NavGraph::validateEdgesAgainstBuilding(const Entity& buildingEntity) const
{
    std::cout << "\n[NavGraph] ========================================================\n";
    std::cout << "[NavGraph] Validacion de Aristas contra Geometria Real del Edificio (+1.0 m)\n";
    std::cout << "[NavGraph] ========================================================\n";

    int validCount = 0;
    int totalEdges = 0;

    for (const auto& edge : edges)
    {
        if (edge.from >= edge.to) continue; // Arista no dirigida única
        totalEdges++;

        glm::vec3 p0 = nodes[edge.from].position;
        glm::vec3 p1 = nodes[edge.to].position;
        p0.y += 1.0f; // Altura estándar de torso (1.0 m sobre la rasante de piso o escalón)
        p1.y += 1.0f;

        glm::vec3 dir = p1 - p0;
        float edgeDist = glm::length(dir);
        if (edgeDist < 1e-4f) continue;
        dir /= edgeDist;

        // Disparar rayo a lo largo de la arista con epsilon de seguridad para no intersectar vértices iniciales
        Ray ray(p0 + dir * 0.05f, dir);
        float tHit = 0.0f;
        glm::vec3 hitPoint(0.0f);
        bool hit = buildingEntity.intersectRay(ray, tHit, hitPoint, true);

        // Si hay impacto a una distancia menor que la longitud total del segmento de arista, cruza un muro
        if (hit && tHit < (edgeDist - 0.10f))
        {
            std::cout << "  [ALERTA ARISTA INVALIDA] Arista " << edge.from << " (" << nodes[edge.from].name << ") -> "
                      << edge.to << " (" << nodes[edge.to].name << ") ATRAVIESA MURO en t = " << tHit
                      << " m (Impacto en: " << hitPoint.x << ", " << hitPoint.y << ", " << hitPoint.z << ")\n";
        }
        else
        {
            std::cout << "  [ARISTA VALIDA] " << nodes[edge.from].name << " <--> " << nodes[edge.to].name
                      << " (L = " << edgeDist << " m) - DESPEJADA (no colisiona con muros)\n";
            validCount++;
        }
    }
    std::cout << "[NavGraph] Resultado de Validacion: " << validCount << " de " << totalEdges << " aristas validas.\n";
    std::cout << "[NavGraph] ========================================================\n\n";
}

int NavGraph::findClosestNode(const glm::vec3& currentPos) const
{
    int bestNode = -1;
    float bestDist = 1e9f;

    // Primer pase: buscar en el mismo nivel de piso (tolerancia vertical de 1.6 m)
    for (const auto& node : nodes)
    {
        if (node.isBlocked) continue;
        float dy = std::abs(currentPos.y - node.position.y);
        if (dy > 1.6f) continue;

        float d = glm::distance(currentPos, node.position);
        if (d < bestDist)
        {
            bestDist = d;
            bestNode = node.id;
        }
    }

    // Segundo pase (fallback si estuviese en rellanos de escaleras o desnivel)
    if (bestNode < 0)
    {
        for (const auto& node : nodes)
        {
            if (node.isBlocked) continue;
            float d = glm::distance(currentPos, node.position);
            if (d < bestDist)
            {
                bestDist = d;
                bestNode = node.id;
            }
        }
    }

    return bestNode;
}

int NavGraph::findClosestReachableNode(const glm::vec3& currentPos, const AABB& obstacleAABB, float avatarRadius) const
{
    AABB inflatedAABB(obstacleAABB.min - glm::vec3(avatarRadius), obstacleAABB.max + glm::vec3(avatarRadius));
    int bestNode = -1;
    float bestDist = 1e9f;

    for (const auto& node : nodes)
    {
        if (node.isBlocked) continue;

        // Verificar visibilidad recta desde la posición actual hacia el nodo
        glm::vec3 p0 = currentPos;
        glm::vec3 p1 = node.position;
        p0.y += 1.0f;
        p1.y += 1.0f;

        const int SAMPLES = 8;
        bool collides = false;
        for (int i = 0; i <= SAMPLES; ++i)
        {
            float t = static_cast<float>(i) / static_cast<float>(SAMPLES);
            glm::vec3 pt = glm::mix(p0, p1, t);
            if (inflatedAABB.contains(pt))
            {
                collides = true;
                break;
            }
        }

        if (!collides)
        {
            float d = glm::distance(currentPos, node.position);
            if (d < bestDist)
            {
                bestDist = d;
                bestNode = node.id;
            }
        }
    }
    return bestNode;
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

        glm::vec3 lineVertices[2] = {
            nodes[edge.from].position + glm::vec3(0.0f, 0.15f, 0.0f),
            nodes[edge.to].position + glm::vec3(0.0f, 0.15f, 0.0f)
        };
        glBufferData(GL_ARRAY_BUFFER, sizeof(lineVertices), lineVertices, GL_DYNAMIC_DRAW);

        if (edge.isBlocked)
        {
            lineShader.setVec3("lineColor", glm::vec3(0.95f, 0.20f, 0.20f)); // Rojo = arista bloqueada
        }
        else
        {
            lineShader.setVec3("lineColor", glm::vec3(0.55f, 0.55f, 0.55f)); // Gris = libre / disponible
        }
        glDrawArrays(GL_LINES, 0, 2);
    }

    // 2. Dibujar aristas de la ruta activa A* con color verde esmeralda brillante
    for (size_t i = 0; i + 1 < activePath.size(); ++i)
    {
        int u = activePath[i];
        int v = activePath[i + 1];
        glm::vec3 lineVertices[2] = {
            nodes[u].position + glm::vec3(0.0f, 0.18f, 0.0f),
            nodes[v].position + glm::vec3(0.0f, 0.18f, 0.0f)
        };
        glBufferData(GL_ARRAY_BUFFER, sizeof(lineVertices), lineVertices, GL_DYNAMIC_DRAW);

        lineShader.setVec3("lineColor", glm::vec3(0.15f, 0.95f, 0.35f)); // Verde de ruta óptima
        glDrawArrays(GL_LINES, 0, 2);
    }

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);
}
