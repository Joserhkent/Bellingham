#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>
#include <glm/glm.hpp>
#include "../core/AABB.h"

class Shader;

// Malla de navegación por celdas (0.25 m) horneada en Blender (tools/blender/Facultad_UNT/navigation.py).
// Los nodos se convierten de Blender Z-up a OpenGL Y-up: (x, y, z)_B -> (x, z, -y)_GL.
enum class NavNodeKind : uint8_t { Floor, Stair, Landing };

enum NavBlockReason : uint8_t
{
    BLOCK_NONE = 0,
    BLOCK_OBSTACLE = 1 << 0,   // obstáculo dinámico colocado por el usuario / docente
    BLOCK_FIRE = 1 << 1,       // núcleo del incendio (no transitable)
    BLOCK_DEBRIS = 1 << 2,     // escombros de sismo
    BLOCK_DOOR = 1 << 3        // puerta bloqueada / con llave
};

struct NavRoom
{
    std::string id;
    std::string name;
    int floor{1};
    int nodeId{-1};
    glm::vec3 position{0.0f};
    glm::vec3 boundsMin{0.0f};
    glm::vec3 boundsMax{0.0f};
    std::string type;
};

struct NavExit
{
    std::string id;
    std::string name;
    int nodeId{-1};
    glm::vec3 position{0.0f};
    bool isGroundExit{true};   // false para el puente del piso 2 (no lleva al exterior según validation.json)
};

struct NavPath
{
    std::vector<int> nodes;
    std::vector<glm::vec3> waypoints;   // camino suavizado (string pulling por línea de visión de celdas)
    std::vector<int> waypointNodes;     // nodo de la malla de cada waypoint (para saber si es escalera)
    float length{0.0f};                 // metros recorridos sobre la malla
    float cost{0.0f};                   // costo A* (incluye penalizaciones por escalera, humo, congestión)
    std::string exitId;
    int expanded{0};                    // nodos cerrados por la búsqueda
    bool found() const { return !nodes.empty(); }
};

class NavMesh
{
public:
    struct Edge
    {
        int to;
        float length;
        uint8_t kind;    // 0 walk, 1 door, 2 stairs_principal, 3 stairs_posterior
        int16_t doorIndex;
    };

    bool load(const std::string& navGraphPath, const std::string& roomsPath);
    bool isLoaded() const { return !m_pos.empty(); }

    size_t nodeCount() const { return m_pos.size(); }
    size_t edgeCount() const { return m_edgeCount; }
    const glm::vec3& nodePosition(int id) const { return m_pos[id]; }
    int nodeFloor(int id) const { return m_floor[id]; }
    NavNodeKind nodeKind(int id) const { return m_kind[id]; }
    float cellSize() const { return m_cell; }

    const std::vector<NavRoom>& rooms() const { return m_rooms; }
    const std::vector<NavExit>& exits() const { return m_exits; }
    const NavRoom* findRoom(const std::string& id) const;
    const NavExit* findExit(const std::string& id) const;
    const NavRoom* roomAt(const glm::vec3& p) const;
    std::string describeLocation(const glm::vec3& p) const;
    static float floorElevation(int floor) { return 4.0f * static_cast<float>(floor - 1); }
    static int floorFromHeight(float y);

    int nearestNode(const glm::vec3& p, float maxDist = 3.0f, bool allowBlocked = false) const;
    // Celda de piso bajo el punto (-1 si es muro / vacío). Base de la colisión de agentes contra muros.
    // Solo cerca de la cota del piso: en el descanso intermedio de una escalera (2 m sobre el piso) el punto no
    // está sobre las celdas del piso de arriba aunque coincida en planta (antes los agentes del descanso se
    // tomaban por agentes del piso 3, quedaban "esperando" y tapaban la escalera).
    int cellAt(const glm::vec3& p) const
    {
        const int f = floorFromHeight(p.y);
        if (std::abs(p.y - floorElevation(f)) > 1.2f) return -1;
        return cellLookup(f, p.x, p.z);
    }
    bool walkable(const glm::vec3& p, bool ignoreBlocks = false) const
    {
        const int c = cellAt(p);
        return c >= 0 && (ignoreBlocks || m_block[c] == 0);
    }
    // Conteo de ocupación por celda (densidad de personas, se usa como costo dinámico)
    void setDensityCost(const std::vector<float>& perNode) { m_density = perNode; m_revision++; }
    float densityCost(int id) const { return m_density.empty() ? 0.0f : m_density[id]; }

    // Bloqueos y costos dinámicos (se recalculan las rutas a partir de estos estados)
    void clearBlocks(uint8_t reasonMask = 0xFF);
    int blockSphere(const glm::vec3& center, float radius, uint8_t reason, float verticalTolerance = 1.5f);
    int blockBox(const AABB& box, uint8_t reason);
    bool isBlocked(int id) const { return m_block[id] != 0; }
    bool isReachable(int id) const { return m_reach.empty() || m_reach[id] != 0; }   // conectado con alguna salida
    uint8_t blockReason(int id) const { return m_block[id]; }
    void clearExtraCost();
    void addExtraCostSphere(const glm::vec3& center, float radius, float maxCost, float verticalTolerance = 1.5f);
    float extraCost(int id) const { return m_extra[id]; }
    void setDoorLocked(const std::string& portalId, bool locked);
    bool isDoorLocked(const std::string& portalId) const;
    const std::vector<std::string>& doorIds() const { return m_doorIds; }
    // Escaleras: 0 = principal (oeste), 1 = posterior (este)
    void setStairBlocked(int stair, bool blocked);
    bool isStairBlocked(int stair) const { return stair >= 0 && stair < 2 && m_stairBlocked[stair]; }
    static const char* stairName(int stair) { return stair == 0 ? "escalera principal (oeste)" : "escalera posterior (este)"; }
    uint64_t revision() const { return m_revision; }
    uint64_t blockRevision() const { return m_blockRevision; }   // solo cambia con bloqueos (no con densidad)

    float heuristicWeight{1.0f};        // 1 = A*, 0 = Dijkstra (solo para la comparación experimental)
    float stairCostFactor{1.6f};

    NavPath findPath(int start, int goal) const;
    NavPath findPathToRoom(const glm::vec3& from, const std::string& roomId) const;
    NavPath findPathToNearestExit(const glm::vec3& from, bool groundOnly = true,
                                  const std::string& excludeExit = "") const;
    NavPath findPathToExit(const glm::vec3& from, const std::string& exitId) const;
    NavPath findPathTo(const glm::vec3& from, const glm::vec3& to) const;

    bool lineOfSight(const glm::vec3& a, const glm::vec3& b) const;

    // Distancia geodésica (m) de cada celda a la salida a nivel de suelo más cercana, con los bloqueos actuales
    // (incendio, escombros, puertas, escaleras). Dijkstra multi-origen desde las salidas: una sola pasada sirve
    // para saber quién no puede evacuar y quién está más lejos. +inf = sin ruta.
    std::vector<float> exitDistanceField(bool groundOnly = true) const;

    // Visualización: nube de celdas (gris libre, rojo bloqueado, naranja con humo) + ruta activa
    void draw(const glm::mat4& view, const glm::mat4& proj, const Shader& lineShader,
              const std::vector<const NavPath*>& paths, bool drawCells) const;
    void releaseGL();

private:
    NavPath runAStar(int start, const std::vector<int>& goals, const std::vector<std::string>& goalLabels) const;
    void smooth(NavPath& path) const;
    int64_t cellKey(int floor, int ix, int iz) const;
    int cellLookup(int floor, float x, float z) const;

    std::vector<glm::vec3> m_pos;
    std::vector<int8_t> m_floor;
    std::vector<NavNodeKind> m_kind;
    std::vector<uint32_t> m_adjStart;
    std::vector<Edge> m_adj;
    size_t m_edgeCount{0};
    std::vector<uint8_t> m_block;
    std::vector<uint8_t> m_reach;   // 1: el nodo está conectado con alguna salida (los aislados no sirven de origen)
    std::vector<float> m_extra;
    std::vector<float> m_narrow;    // costo fijo de los pasillos de una celda de ancho (desactivado: 0)
    std::vector<uint8_t> m_off;     // 1: nodo fuera del grafo (pasillo de una celda junto a un descanso)
    std::vector<float> m_density;
    std::vector<std::string> m_doorIds;
    std::vector<uint8_t> m_doorLocked;
    bool m_stairBlocked[2]{false, false};
    std::unordered_map<int64_t, int> m_cells;
    std::vector<NavRoom> m_rooms;
    std::vector<NavExit> m_exits;
    float m_cell{0.25f};
    uint64_t m_revision{0};
    uint64_t m_blockRevision{0};

    mutable unsigned int m_cellVAO{0}, m_cellVBO{0}, m_lineVAO{0}, m_lineVBO{0};
    mutable uint64_t m_uploadedRevision{~0ull};
    mutable size_t m_drawFree{0}, m_drawBlocked{0}, m_drawCost{0};
};
