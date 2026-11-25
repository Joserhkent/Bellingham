#include "NavMesh.h"
#include "../core/Shader.h"

#include <glad/gl.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <limits>
#include <queue>
#include <sstream>

using json = nlohmann::json;

namespace
{
    glm::vec3 blenderToGL(float x, float y, float z) { return glm::vec3(x, z, -y); }

    std::string exitDisplayName(const std::string& id)
    {
        if (id == "EXIT_P1_PRINCIPAL") return "Salida principal (fachada oeste, piso 1)";
        if (id == "EXIT_P1_POSTERIOR") return "Salida posterior (fachada este, piso 1)";
        if (id == "EXIT_P1_HALL_DERECHO") return "Salida del hall derecho (piso 1)";
        if (id == "EXIT_P1_HALL_IZQUIERDO") return "Salida del hall izquierdo (piso 1)";
        if (id == "EXIT_P2_PUENTE") return "Puente aereo (piso 2)";
        return id;
    }

    uint8_t edgeKindFromString(const std::string& k)
    {
        if (k == "door") return 1;
        if (k == "stairs_principal") return 2;
        if (k == "stairs_posterior") return 3;
        return 0;
    }
}

int NavMesh::floorFromHeight(float y)
{
    if (y < 2.0f) return 1;
    if (y < 6.0f) return 2;
    return 3;
}

int64_t NavMesh::cellKey(int floor, int ix, int iz) const
{
    return (static_cast<int64_t>(floor) << 40) ^ (static_cast<int64_t>(ix + 100000) << 20) ^ static_cast<int64_t>(iz + 100000);
}

int NavMesh::cellLookup(int floor, float x, float z) const
{
    // La llave de celda usa coordenadas Blender: ix = floor(x / c), iy = floor(y_B / c) con y_B = -z_GL
    int ix = static_cast<int>(std::floor(x / m_cell));
    int iy = static_cast<int>(std::floor(-z / m_cell));
    auto it = m_cells.find(cellKey(floor, ix, iy));
    return it == m_cells.end() ? -1 : it->second;
}

bool NavMesh::load(const std::string& navGraphPath, const std::string& roomsPath)
{
    std::ifstream f(navGraphPath);
    if (!f.is_open())
    {
        std::cerr << "[NavMesh] No se pudo abrir " << navGraphPath << "\n";
        return false;
    }

    json g;
    try { f >> g; }
    catch (const std::exception& e)
    {
        std::cerr << "[NavMesh] JSON invalido en " << navGraphPath << ": " << e.what() << "\n";
        return false;
    }

    m_cell = g.value("cell_size_m", 0.25f);
    const auto& nodes = g.at("nodes");
    const size_t n = nodes.size();
    m_pos.resize(n);
    m_floor.resize(n);
    m_kind.resize(n);
    m_block.assign(n, 0);
    m_extra.assign(n, 0.0f);
    m_cells.clear();
    m_cells.reserve(n * 2);

    for (size_t i = 0; i < n; ++i)
    {
        const auto& nd = nodes[i];
        const auto& p = nd.at("p");
        m_pos[i] = blenderToGL(p[0].get<float>(), p[1].get<float>(), p[2].get<float>());
        m_floor[i] = static_cast<int8_t>(nd.value("floor", 1));
        const std::string kind = nd.value("kind", "floor");
        m_kind[i] = kind == "stair" ? NavNodeKind::Stair : (kind == "landing" ? NavNodeKind::Landing : NavNodeKind::Floor);
        if (m_kind[i] == NavNodeKind::Floor)
        {
            int ix = static_cast<int>(std::floor(p[0].get<float>() / m_cell));
            int iy = static_cast<int>(std::floor(p[1].get<float>() / m_cell));
            m_cells[cellKey(m_floor[i], ix, iy)] = static_cast<int>(i);
        }
    }

    // Lista de adyacencia compacta (CSR). Las aristas del archivo son no dirigidas.
    struct RawEdge { int a, b; float d; uint8_t kind; int16_t door; };
    std::vector<RawEdge> raw;
    const auto& edges = g.at("edges");
    raw.reserve(edges.size());
    std::unordered_map<std::string, int16_t> doorIndex;
    for (const auto& e : edges)
    {
        RawEdge r{ e[0].get<int>(), e[1].get<int>(), e[2].get<float>(), 0, -1 };
        if (e.size() > 3) r.kind = edgeKindFromString(e[3].get<std::string>());
        if (e.size() > 4 && e[4].is_string())
        {
            const std::string id = e[4].get<std::string>();
            auto it = doorIndex.find(id);
            if (it == doorIndex.end())
            {
                it = doorIndex.emplace(id, static_cast<int16_t>(m_doorIds.size())).first;
                m_doorIds.push_back(id);
            }
            r.door = it->second;
        }
        if (r.a < 0 || r.b < 0 || r.a >= static_cast<int>(n) || r.b >= static_cast<int>(n)) continue;
        raw.push_back(r);
    }
    m_doorLocked.assign(m_doorIds.size(), 0);
    m_edgeCount = raw.size();

    std::vector<uint32_t> degree(n, 0);
    for (const auto& r : raw) { degree[r.a]++; degree[r.b]++; }
    m_adjStart.assign(n + 1, 0);
    for (size_t i = 0; i < n; ++i) m_adjStart[i + 1] = m_adjStart[i] + degree[i];
    m_adj.resize(m_adjStart[n]);
    std::vector<uint32_t> fill(m_adjStart.begin(), m_adjStart.end() - 1);
    for (const auto& r : raw)
    {
        m_adj[fill[r.a]++] = { r.b, r.d, r.kind, r.door };
        m_adj[fill[r.b]++] = { r.a, r.d, r.kind, r.door };
    }

    // Ambientes: nodo representativo en la malla + metadatos de rooms.json
    m_rooms.clear();
    std::unordered_map<std::string, json> roomMeta;
    std::ifstream rf(roomsPath);
    if (rf.is_open())
    {
        try
        {
            json rooms;
            rf >> rooms;
            for (const auto& r : rooms) roomMeta[r.value("id", "")] = r;
        }
        catch (const std::exception& e)
        {
            std::cerr << "[NavMesh] rooms.json invalido: " << e.what() << "\n";
        }
    }
    for (const auto& [id, nodeJ] : g.at("rooms").items())
    {
        NavRoom room;
        room.id = id;
        room.nodeId = nodeJ.get<int>();
        if (room.nodeId < 0 || room.nodeId >= static_cast<int>(n)) continue;
        room.position = m_pos[room.nodeId];
        room.floor = m_floor[room.nodeId];
        room.name = id;
        auto it = roomMeta.find(id);
        if (it != roomMeta.end())
        {
            const auto& m = it->second;
            room.name = m.value("name", id);
            room.type = m.value("type", "");
            if (m.contains("bounds_m") && m["bounds_m"].size() == 6)
            {
                const auto& b = m["bounds_m"];
                room.boundsMin = glm::vec3(b[0].get<float>(), b[4].get<float>(), -b[3].get<float>());
                room.boundsMax = glm::vec3(b[1].get<float>(), b[5].get<float>(), -b[2].get<float>());
            }
        }
        m_rooms.push_back(room);
    }
    std::sort(m_rooms.begin(), m_rooms.end(), [](const NavRoom& a, const NavRoom& b) { return a.id < b.id; });

    m_exits.clear();
    for (const auto& [id, nodeJ] : g.at("exits").items())
    {
        NavExit ex;
        ex.id = id;
        ex.nodeId = nodeJ.get<int>();
        if (ex.nodeId < 0 || ex.nodeId >= static_cast<int>(n)) continue;
        ex.position = m_pos[ex.nodeId];
        ex.name = exitDisplayName(id);
        ex.isGroundExit = (m_floor[ex.nodeId] == 1);
        m_exits.push_back(ex);
    }

    m_revision++;
    std::cout << "[NavMesh] " << n << " celdas, " << m_edgeCount << " aristas, " << m_rooms.size()
              << " ambientes, " << m_exits.size() << " salidas, " << m_doorIds.size() << " puertas en ruta.\n";
    return true;
}

const NavRoom* NavMesh::findRoom(const std::string& id) const
{
    for (const auto& r : m_rooms) if (r.id == id) return &r;
    return nullptr;
}

const NavExit* NavMesh::findExit(const std::string& id) const
{
    for (const auto& e : m_exits) if (e.id == id) return &e;
    return nullptr;
}

const NavRoom* NavMesh::roomAt(const glm::vec3& p) const
{
    for (const auto& r : m_rooms)
    {
        if (r.boundsMax.x <= r.boundsMin.x) continue;
        if (p.x >= r.boundsMin.x && p.x <= r.boundsMax.x &&
            p.z >= r.boundsMin.z && p.z <= r.boundsMax.z &&
            p.y >= r.boundsMin.y - 0.5f && p.y <= r.boundsMax.y)
        {
            return &r;
        }
    }
    return nullptr;
}

std::string NavMesh::describeLocation(const glm::vec3& p) const
{
    std::ostringstream ss;
    if (const NavRoom* r = roomAt(p))
    {
        ss << r->name << " (piso " << r->floor << ")";
        return ss.str();
    }
    int node = nearestNode(p, 2.0f, true);
    if (node >= 0 && m_kind[node] != NavNodeKind::Floor)
    {
        ss << "escalera, entre pisos";
        return ss.str();
    }
    if (p.y < -0.5f || p.z > 3.0f || p.z < -25.5f || p.x < -3.5f || p.x > 89.5f)
    {
        return "exterior del pabellon";
    }
    ss << "pasillo del piso " << floorFromHeight(p.y);
    return ss.str();
}

int NavMesh::nearestNode(const glm::vec3& p, float maxDist, bool allowBlocked) const
{
    if (m_pos.empty()) return -1;
    int best = -1;
    float bestD2 = maxDist * maxDist;

    const int floor = floorFromHeight(p.y);
    if (std::abs(p.y - floorElevation(floor)) < 1.3f)
    {
        const int rings = static_cast<int>(std::ceil(maxDist / m_cell));
        const int cx = static_cast<int>(std::floor(p.x / m_cell));
        const int cy = static_cast<int>(std::floor(-p.z / m_cell));
        for (int r = 0; r <= rings; ++r)
        {
            for (int dx = -r; dx <= r; ++dx)
            {
                for (int dy = -r; dy <= r; ++dy)
                {
                    if (std::max(std::abs(dx), std::abs(dy)) != r) continue;
                    auto it = m_cells.find(cellKey(floor, cx + dx, cy + dy));
                    if (it == m_cells.end()) continue;
                    int id = it->second;
                    if (!allowBlocked && m_block[id]) continue;
                    glm::vec3 d = m_pos[id] - p;
                    d.y = 0.0f;
                    float d2 = glm::dot(d, d);
                    if (d2 < bestD2) { bestD2 = d2; best = id; }
                }
            }
            // Una vez encontrado algo en este anillo, el anillo siguiente solo puede mejorar en diagonal
            if (best >= 0 && static_cast<float>(r) * m_cell > std::sqrt(bestD2) + m_cell) break;
        }
    }

    for (size_t i = 0; i < m_pos.size(); ++i)
    {
        if (m_kind[i] == NavNodeKind::Floor) continue;
        if (!allowBlocked && m_block[i]) continue;
        glm::vec3 d = m_pos[i] - p;
        float d2 = d.x * d.x + d.z * d.z + 4.0f * d.y * d.y;
        if (d2 < bestD2) { bestD2 = d2; best = static_cast<int>(i); }
    }
    return best;
}

void NavMesh::clearBlocks(uint8_t reasonMask)
{
    for (auto& b : m_block) b &= static_cast<uint8_t>(~reasonMask);
    m_revision++;
    m_blockRevision++;
}

int NavMesh::blockSphere(const glm::vec3& center, float radius, uint8_t reason, float verticalTolerance)
{
    int count = 0;
    const float r2 = radius * radius;
    for (size_t i = 0; i < m_pos.size(); ++i)
    {
        glm::vec3 d = m_pos[i] - center;
        if (std::abs(d.y) > verticalTolerance) continue;
        if (d.x * d.x + d.z * d.z <= r2)
        {
            m_block[i] |= reason;
            count++;
        }
    }
    m_revision++;
    m_blockRevision++;
    return count;
}

int NavMesh::blockBox(const AABB& box, uint8_t reason)
{
    int count = 0;
    for (size_t i = 0; i < m_pos.size(); ++i)
    {
        const glm::vec3& p = m_pos[i];
        if (p.x >= box.min.x && p.x <= box.max.x && p.z >= box.min.z && p.z <= box.max.z &&
            p.y + 0.5f >= box.min.y && p.y <= box.max.y)
        {
            m_block[i] |= reason;
            count++;
        }
    }
    m_revision++;
    m_blockRevision++;
    return count;
}

void NavMesh::clearExtraCost()
{
    std::fill(m_extra.begin(), m_extra.end(), 0.0f);
    m_revision++;
}

void NavMesh::addExtraCostSphere(const glm::vec3& center, float radius, float maxCost, float verticalTolerance)
{
    for (size_t i = 0; i < m_pos.size(); ++i)
    {
        glm::vec3 d = m_pos[i] - center;
        if (std::abs(d.y) > verticalTolerance) continue;
        float dist = std::sqrt(d.x * d.x + d.z * d.z);
        if (dist < radius)
        {
            float w = 1.0f - dist / radius;
            m_extra[i] = std::max(m_extra[i], maxCost * w);
        }
    }
    m_revision++;
}

void NavMesh::setDoorLocked(const std::string& portalId, bool locked)
{
    for (size_t i = 0; i < m_doorIds.size(); ++i)
    {
        if (m_doorIds[i] == portalId)
        {
            m_doorLocked[i] = locked ? 1 : 0;
            m_revision++;
    m_blockRevision++;
        }
    }
}

void NavMesh::setStairBlocked(int stair, bool blocked)
{
    if (stair < 0 || stair > 1) return;
    m_stairBlocked[stair] = blocked;
    m_revision++;
    m_blockRevision++;
}

bool NavMesh::isDoorLocked(const std::string& portalId) const
{
    for (size_t i = 0; i < m_doorIds.size(); ++i)
        if (m_doorIds[i] == portalId) return m_doorLocked[i] != 0;
    return false;
}

std::vector<float> NavMesh::exitDistanceField(bool groundOnly) const
{
    const int n = static_cast<int>(m_pos.size());
    std::vector<float> dist(n, std::numeric_limits<float>::infinity());
    using Item = std::pair<float, int>;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> open;
    for (const auto& e : m_exits)
    {
        if (groundOnly && !e.isGroundExit) continue;
        if (e.nodeId < 0 || e.nodeId >= n || m_block[e.nodeId]) continue;
        dist[e.nodeId] = 0.0f;
        open.push({ 0.0f, e.nodeId });
    }
    while (!open.empty())
    {
        const auto [d, cur] = open.top();
        open.pop();
        if (d > dist[cur]) continue;
        for (uint32_t k = m_adjStart[cur]; k < m_adjStart[cur + 1]; ++k)
        {
            const Edge& e = m_adj[k];
            if (m_block[e.to]) continue;
            if (e.doorIndex >= 0 && m_doorLocked[e.doorIndex]) continue;
            if (e.kind >= 2 && m_stairBlocked[e.kind - 2]) continue;
            const float nd = d + e.length;
            if (nd < dist[e.to]) { dist[e.to] = nd; open.push({ nd, e.to }); }
        }
    }
    return dist;
}

NavPath NavMesh::runAStar(int start, const std::vector<int>& goals, const std::vector<std::string>& goalLabels) const
{
    NavPath out;
    const int n = static_cast<int>(m_pos.size());
    if (start < 0 || start >= n || goals.empty()) return out;

    std::vector<glm::vec3> goalPos;
    for (int gId : goals) goalPos.push_back(m_pos[gId]);
    auto heuristic = [&](int id) {
        float h = std::numeric_limits<float>::max();
        for (const auto& gp : goalPos) h = std::min(h, glm::distance(m_pos[id], gp));
        return h * heuristicWeight;
    };

    std::vector<float> gScore(n, std::numeric_limits<float>::infinity());
    std::vector<int> parent(n, -1);
    std::vector<uint8_t> closed(n, 0);
    std::vector<uint8_t> isGoal(n, 0);
    for (int gId : goals) isGoal[gId] = 1;

    using Item = std::pair<float, int>;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> open;
    gScore[start] = 0.0f;
    open.push({ heuristic(start), start });

    int reached = -1;
    while (!open.empty())
    {
        int cur = open.top().second;
        open.pop();
        if (closed[cur]) continue;
        closed[cur] = 1;
        out.expanded++;
        if (isGoal[cur]) { reached = cur; break; }

        for (uint32_t k = m_adjStart[cur]; k < m_adjStart[cur + 1]; ++k)
        {
            const Edge& e = m_adj[k];
            if (closed[e.to] || m_block[e.to]) continue;
            if (e.doorIndex >= 0 && m_doorLocked[e.doorIndex]) continue;
            if (e.kind >= 2 && m_stairBlocked[e.kind - 2]) continue;
            float c = e.length * ((e.kind >= 2) ? stairCostFactor : 1.0f) *
                      (1.0f + m_extra[e.to] + (m_density.empty() ? 0.0f : m_density[e.to]));
            float tentative = gScore[cur] + c;
            if (tentative < gScore[e.to])
            {
                gScore[e.to] = tentative;
                parent[e.to] = cur;
                open.push({ tentative + heuristic(e.to), e.to });
            }
        }
    }

    if (reached < 0) return out;
    for (int v = reached; v != -1; v = parent[v]) out.nodes.push_back(v);
    std::reverse(out.nodes.begin(), out.nodes.end());
    out.cost = gScore[reached];
    for (size_t i = 1; i < out.nodes.size(); ++i)
        out.length += glm::distance(m_pos[out.nodes[i - 1]], m_pos[out.nodes[i]]);
    for (size_t i = 0; i < goals.size(); ++i)
        if (goals[i] == reached && i < goalLabels.size()) out.exitId = goalLabels[i];
    smooth(out);
    return out;
}

bool NavMesh::lineOfSight(const glm::vec3& a, const glm::vec3& b) const
{
    const int floor = floorFromHeight(a.y);
    if (floorFromHeight(b.y) != floor) return false;
    glm::vec3 d = b - a;
    d.y = 0.0f;
    float len = glm::length(d);
    int steps = std::max(1, static_cast<int>(std::ceil(len / (m_cell * 0.5f))));
    for (int i = 1; i < steps; ++i)
    {
        float t = static_cast<float>(i) / static_cast<float>(steps);
        glm::vec3 p = a + d * t;
        int id = cellLookup(floor, p.x, p.z);
        if (id < 0 || m_block[id] || m_extra[id] > 0.5f) return false;
    }
    return true;
}

void NavMesh::smooth(NavPath& path) const
{
    path.waypoints.clear();
    path.waypointNodes.clear();
    if (path.nodes.empty()) return;
    const auto& ns = path.nodes;
    path.waypoints.push_back(m_pos[ns.front()]);
    path.waypointNodes.push_back(ns.front());
    size_t anchor = 0;
    while (anchor + 1 < ns.size())
    {
        // Las celdas de escalera y descanso se conservan una a una (la altura cambia en cada paso)
        if (m_kind[ns[anchor]] != NavNodeKind::Floor || m_kind[ns[anchor + 1]] != NavNodeKind::Floor)
        {
            anchor++;
            path.waypoints.push_back(m_pos[ns[anchor]]);
            path.waypointNodes.push_back(ns[anchor]);
            continue;
        }
        size_t best = anchor + 1;
        for (size_t j = anchor + 2; j < ns.size(); ++j)
        {
            if (m_kind[ns[j]] != NavNodeKind::Floor) break;
            if (lineOfSight(m_pos[ns[anchor]], m_pos[ns[j]])) best = j;
            else if (j > best + 12) break;
        }
        anchor = best;
        path.waypoints.push_back(m_pos[ns[anchor]]);
        path.waypointNodes.push_back(ns[anchor]);
    }
}

NavPath NavMesh::findPath(int start, int goal) const
{
    if (goal < 0 || goal >= static_cast<int>(m_pos.size()) || m_block[goal]) return {};
    return runAStar(start, { goal }, { "" });
}

NavPath NavMesh::findPathTo(const glm::vec3& from, const glm::vec3& to) const
{
    return findPath(nearestNode(from), nearestNode(to));
}

NavPath NavMesh::findPathToRoom(const glm::vec3& from, const std::string& roomId) const
{
    const NavRoom* r = findRoom(roomId);
    if (!r) return {};
    int goal = r->nodeId;
    if (m_block[goal]) goal = nearestNode(r->position, 3.0f, false);
    NavPath p = findPath(nearestNode(from), goal);
    p.exitId = roomId;
    return p;
}

NavPath NavMesh::findPathToNearestExit(const glm::vec3& from, bool groundOnly, const std::string& excludeExit) const
{
    std::vector<int> goals;
    std::vector<std::string> labels;
    for (const auto& e : m_exits)
    {
        if (groundOnly && !e.isGroundExit) continue;
        if (e.id == excludeExit || m_block[e.nodeId]) continue;
        goals.push_back(e.nodeId);
        labels.push_back(e.id);
    }
    return runAStar(nearestNode(from), goals, labels);
}

NavPath NavMesh::findPathToExit(const glm::vec3& from, const std::string& exitId) const
{
    const NavExit* e = findExit(exitId);
    if (!e || m_block[e->nodeId]) return {};
    return runAStar(nearestNode(from), { e->nodeId }, { exitId });
}

void NavMesh::releaseGL()
{
    if (m_cellVBO) glDeleteBuffers(1, &m_cellVBO);
    if (m_cellVAO) glDeleteVertexArrays(1, &m_cellVAO);
    if (m_lineVBO) glDeleteBuffers(1, &m_lineVBO);
    if (m_lineVAO) glDeleteVertexArrays(1, &m_lineVAO);
    m_cellVAO = m_cellVBO = m_lineVAO = m_lineVBO = 0;
    m_uploadedRevision = ~0ull;
}

void NavMesh::draw(const glm::mat4& view, const glm::mat4& proj, const Shader& lineShader,
                   const std::vector<const NavPath*>& paths, bool drawCells) const
{
    if (m_pos.empty()) return;
    auto makeVao = [](unsigned int& vao, unsigned int& vbo) {
        if (vao) return;
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(glm::vec3), nullptr);
        glBindVertexArray(0);
    };
    makeVao(m_cellVAO, m_cellVBO);
    makeVao(m_lineVAO, m_lineVBO);

    lineShader.use();
    lineShader.setMat4("view", view);
    lineShader.setMat4("projection", proj);
    lineShader.setMat4("model", glm::mat4(1.0f));

    if (drawCells)
    {
        glBindVertexArray(m_cellVAO);
        if (m_uploadedRevision != m_revision)
        {
            std::vector<glm::vec3> freeCells, blocked, costly;
            freeCells.reserve(m_pos.size());
            for (size_t i = 0; i < m_pos.size(); ++i)
            {
                glm::vec3 p = m_pos[i] + glm::vec3(0.0f, 0.04f, 0.0f);
                if (m_block[i]) blocked.push_back(p);
                else if (m_extra[i] > 0.05f) costly.push_back(p);
                else freeCells.push_back(p);
            }
            m_drawFree = freeCells.size();
            m_drawBlocked = blocked.size();
            m_drawCost = costly.size();
            freeCells.insert(freeCells.end(), blocked.begin(), blocked.end());
            freeCells.insert(freeCells.end(), costly.begin(), costly.end());
            glBindBuffer(GL_ARRAY_BUFFER, m_cellVBO);
            glBufferData(GL_ARRAY_BUFFER, freeCells.size() * sizeof(glm::vec3), freeCells.data(), GL_DYNAMIC_DRAW);
            m_uploadedRevision = m_revision;
        }
        glPointSize(2.0f);
        lineShader.setVec3("lineColor", glm::vec3(0.35f, 0.55f, 0.60f));
        glDrawArrays(GL_POINTS, 0, static_cast<GLsizei>(m_drawFree));
        glPointSize(4.0f);
        lineShader.setVec3("lineColor", glm::vec3(0.95f, 0.15f, 0.15f));
        glDrawArrays(GL_POINTS, static_cast<GLint>(m_drawFree), static_cast<GLsizei>(m_drawBlocked));
        lineShader.setVec3("lineColor", glm::vec3(1.0f, 0.55f, 0.10f));
        glDrawArrays(GL_POINTS, static_cast<GLint>(m_drawFree + m_drawBlocked), static_cast<GLsizei>(m_drawCost));
        glPointSize(1.0f);
    }

    glBindVertexArray(m_lineVAO);
    glBindBuffer(GL_ARRAY_BUFFER, m_lineVBO);
    lineShader.setVec3("lineColor", glm::vec3(0.15f, 0.95f, 0.35f));
    for (const NavPath* path : paths)
    {
        if (!path || path->waypoints.size() < 2) continue;
        std::vector<glm::vec3> pts;
        pts.reserve(path->waypoints.size());
        for (const auto& w : path->waypoints) pts.push_back(w + glm::vec3(0.0f, 0.12f, 0.0f));
        glBufferData(GL_ARRAY_BUFFER, pts.size() * sizeof(glm::vec3), pts.data(), GL_STREAM_DRAW);
        glDrawArrays(GL_LINE_STRIP, 0, static_cast<GLsizei>(pts.size()));
    }
    glBindVertexArray(0);
}
