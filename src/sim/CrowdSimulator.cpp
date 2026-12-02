#include "CrowdSimulator.h"
#include "../core/DoorSystem.h"
#include "CrowdRenderer.h"
#include "../core/CapsuleMesh.h"
#include "../core/CubeMesh.h"
#include "../core/Shader.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <sstream>
#include <unordered_map>

namespace
{
    constexpr float kSeparationMargin = 0.05f; // m: holgura mínima entre cuerpos de agentes (no se tocan)
    constexpr int kSeparationIters = 3;
    constexpr float kStairLaneOffset = 0.30f;  // m a la derecha del eje del tramo de escalera        // pasadas de proyección de posiciones por paso
    constexpr float kRailDeadlockTime = 6.0f;  // s detenido en la fila de la escalera antes de avanzar rozando (anti-bloqueo)
    constexpr float kMaxAccel = 6.0f;          // m/s²: cota física (la marcha cómoda está en 1-2 m/s²)
    constexpr float kArriveRadius = 0.35f;
    constexpr float kStairSpeedFactor = 0.62f; // velocidad horizontal en escaleras (Fruin 1971: ~0.6 v0)
    constexpr float kExitReach = 0.9f;
    constexpr float kNavErosion = 0.20f;       // radio de agente usado al hornear navigation_graph.json
    constexpr float kWallA = 300.0f;           // N: repulsión de muro (la restricción dura a la malla evita penetrar)
    constexpr float kWallB = 0.06f;            // m

    bool isMovingState(AgentState s)
    {
        return s == AgentState::Explore || s == AgentState::Evacuate || s == AgentState::Assist ||
               s == AgentState::GoTo || s == AgentState::Follow;
    }

    int64_t binKey(int floor, float x, float z)
    {
        return (static_cast<int64_t>(floor) << 42) ^ (static_cast<int64_t>(std::floor(x) + 4096) << 21) ^
               static_cast<int64_t>(std::floor(z) + 4096);
    }

    std::unique_ptr<CubeMesh> g_cube;
}

const char* agentStateName(AgentState s)
{
    switch (s)
    {
    case AgentState::Idle: return "reposo";
    case AgentState::Explore: return "explorar";
    case AgentState::Warn: return "advertir";
    case AgentState::Evacuate: return "evacuar";
    case AgentState::Assist: return "auxiliar";
    case AgentState::Wait: return "esperar";
    case AgentState::GoTo: return "desplazarse";
    case AgentState::Follow: return "seguir";
    case AgentState::Stopped: return "detenido";
    case AgentState::Evacuated: return "evacuado";
    case AgentState::Incapacitated: return "incapacitado";
    }
    return "?";
}

glm::mat4 CrowdAgent::getModelMatrix(float alpha) const
{
    const glm::vec3 p = renderPosition(alpha);
    glm::mat4 m = glm::translate(glm::mat4(1.0f), p);
    const glm::vec2 v(velocity.x, velocity.z);
    if (glm::length(v) > 0.05f) m = glm::rotate(m, std::atan2(velocity.x, velocity.z), glm::vec3(0, 1, 0));
    return glm::scale(m, glm::vec3(radius / 0.22f, height / 1.65f, radius / 0.22f));
}

CrowdSimulator::CrowdSimulator() = default;
CrowdSimulator::~CrowdSimulator() = default;

void CrowdSimulator::init(NavMesh* nav, const std::vector<TeamMemberSpec>& team)
{
    m_nav = nav;
    m_team = team;
    m_params = ScenarioParams::defaults(ScenarioType::Normal);
}

float CrowdSimulator::sampleNormal(float mean, float std, float lo, float hi)
{
    std::normal_distribution<float> d(mean, std);
    return std::clamp(d(m_rng), lo, hi);
}

glm::vec3 CrowdSimulator::randomCellInRoom(const NavRoom& room, int attempts)
{
    std::uniform_real_distribution<float> ux(room.boundsMin.x + 0.4f, std::max(room.boundsMin.x + 0.41f, room.boundsMax.x - 0.4f));
    std::uniform_real_distribution<float> uz(room.boundsMin.z + 0.4f, std::max(room.boundsMin.z + 0.41f, room.boundsMax.z - 0.4f));
    for (int i = 0; i < attempts; ++i)
    {
        glm::vec3 p(ux(m_rng), room.position.y, uz(m_rng));
        const int c = m_nav->cellAt(p);
        if (c >= 0 && !m_nav->isBlocked(c) && m_nav->nodeKind(c) == NavNodeKind::Floor && m_nav->isReachable(c) &&
            m_nav->findPath(c, room.nodeId).found())
        {
            p.y = m_nav->nodePosition(c).y;
            bool clear = true;
            for (const auto& a : m_agents)
                if (glm::distance(a.position, p) < 0.65f) { clear = false; break; }
            if (clear) return p;
        }
    }
    // Sin celda libre conectada: el nodo conectado más cercano al ambiente (nunca una zona aislada del grafo)
    const int n = m_nav->nearestNode(room.position, 4.0f);
    return n >= 0 ? m_nav->nodePosition(n) : room.position;
}

void CrowdSimulator::loadScenario(const ScenarioParams& params)
{
    m_civilRestTime = -1.0f;
    m_lastCivilExit = 0.0f;
    m_params = params;
    m_rng.seed(params.seed);
    m_agents.clear();
    m_hazards = HazardState{};
    m_lastFireBlockRadius = -1.0f;
    m_scenarioStair = -1;
    m_time = 0.0f;
    m_alarmTime = -1.0f;
    m_accumulator = 0.0f;
    m_densityTimer = 0.0f;
    m_hazardNavTimer = 0.0f;
    m_sampleTimer = 0.0f;
    m_alarm = false;
    m_finished = false;
    m_density.clear();
    m_contactPrev.clear();
    if (!m_nav) return;
    m_nav->clearBlocks();
    m_placed.clear();
    m_nav->clearExtraCost();
    m_nav->setDensityCost({});
    m_nav->setStairBlocked(0, false);
    m_nav->setStairBlocked(1, false);
    for (const auto& d : m_nav->doorIds()) m_nav->setDoorLocked(d, false);
    m_metrics.reset(params.toJson());
    spawnAgents();

    // Peligros estáticos del escenario (se activan con la alarma, pero la geometría se decide ya con la semilla)
    if (params.type == ScenarioType::Earthquake)
    {
        int stair = params.blockedStair;
        if (stair == 2) stair = std::uniform_int_distribution<int>(0, 1)(m_rng);
        m_scenarioStair = stair;
        // Escombros en pasillos (fuera de ambientes), separados entre sí y lejos de las salidas
        std::vector<glm::vec3> landings;
        for (size_t i = 0; i < m_nav->nodeCount(); ++i)
            if (m_nav->nodeKind(static_cast<int>(i)) == NavNodeKind::Landing)
                landings.push_back(m_nav->nodePosition(static_cast<int>(i)));

        std::vector<int> corridor;
        for (size_t i = 0; i < m_nav->nodeCount(); i += 7)
        {
            const int id = static_cast<int>(i);
            if (m_nav->nodeKind(id) != NavNodeKind::Floor) continue;
            const auto& pos = m_nav->nodePosition(id);
            if (m_nav->roomAt(pos)) continue;
            // Reservar los desembarques para que la escalera disponible tenga espacio de giro y espera.
            if (std::any_of(landings.begin(), landings.end(), [&](const glm::vec3& landing) {
                    return std::abs(pos.y - landing.y) < 0.45f && glm::distance(pos, landing) < params.debrisRadius + 2.4f;
                })) continue;
            bool nearExit = false;
            for (const auto& e : m_nav->exits()) if (glm::distance(e.position, m_nav->nodePosition(id)) < 6.0f) nearExit = true;
            if (!nearExit) corridor.push_back(id);
        }
        for (int attempt = 0; attempt < 12; ++attempt)
        {
            m_hazards.debris.clear();
            m_nav->clearBlocks(BLOCK_DEBRIS);
            m_nav->setStairBlocked(0, stair == 0);
            m_nav->setStairBlocked(1, stair == 1);
            std::shuffle(corridor.begin(), corridor.end(), m_rng);
            for (int id : corridor)
            {
                if (static_cast<int>(m_hazards.debris.size()) >= params.debrisCount) break;
                const glm::vec3 p = m_nav->nodePosition(id);
                bool farEnough = true;
                for (const auto& d : m_hazards.debris) if (glm::distance(d.position, p) < 8.0f) farEnough = false;
                // ni encima de una persona (quedaba atrapada dentro del bloqueo)
                for (const auto& ag : m_agents)
                    if (std::abs(ag.position.y - p.y) < 1.5f && glm::distance(ag.position, p) < params.debrisRadius + 1.0f) farEnough = false;
                if (!farEnough) continue;
                m_hazards.debris.push_back({ p, params.debrisRadius });
                m_nav->blockSphere(p, params.debrisRadius, BLOCK_DEBRIS);
            }
            // Todos los ambientes (los tres pisos) deben seguir teniendo salida; si no, se re-sortea la configuración.
            // Antes solo se comprobaba LAB C del piso 3 y los escombros podían dejar encerrada un aula de los pisos 1-2.
            bool todos = true;
            for (const auto& room : m_nav->rooms())
                if (!m_nav->findPathToNearestExit(room.position, true).found()) { todos = false; break; }
            if (todos) break;
        }
        m_hazards.powerOut = params.powerOutage;
        m_metrics.addEvent(0.0f, -1, "escenario", "sismo",
                           std::string("escalera bloqueada: ") + (stair < 0 ? "ninguna" : NavMesh::stairName(stair)) +
                               ", escombros: " + std::to_string(m_hazards.debris.size()));
    }
    if (params.type == ScenarioType::Congestion)
    {
        if (!params.closedExit.empty())
            if (const NavExit* e = m_nav->findExit(params.closedExit))
                m_nav->blockSphere(e->position, 2.0f, BLOCK_OBSTACLE);
        // Obstáculos móviles (p.ej. carritos o mobiliario arrastrado) en vaivén por pasillos con visibilidad directa
        std::vector<int> corridor;
        for (size_t i = 0; i < m_nav->nodeCount(); i += 5)
        {
            const int id = static_cast<int>(i);
            if (m_nav->nodeKind(id) == NavNodeKind::Floor && !m_nav->roomAt(m_nav->nodePosition(id))) corridor.push_back(id);
        }
        std::shuffle(corridor.begin(), corridor.end(), m_rng);
        for (int a : corridor)
        {
            if (static_cast<int>(m_hazards.obstacles.size()) >= params.dynamicObstacleCount) break;
            for (int b : corridor)
            {
                const glm::vec3 pa = m_nav->nodePosition(a), pb = m_nav->nodePosition(b);
                const float d = glm::distance(pa, pb);
                if (std::abs(pa.y - pb.y) < 0.1f && d > 6.0f && d < 14.0f && m_nav->lineOfSight(pa, pb))
                {
                    DynamicObstacle o;
                    o.a = pa; o.b = pb; o.position = pa; o.radius = params.obstacleRadius;
                    o.phase = std::uniform_real_distribution<float>(0.0f, 6.28f)(m_rng);
                    m_hazards.obstacles.push_back(o);
                    break;
                }
            }
        }
    }
    m_lastBlockRevision = m_nav->blockRevision();
    for (int k = 0; k < 10; ++k) separateAgents();   // nadie aparece encimado sobre otro agente
    for (auto& a : m_agents) a.prevPosition = a.position;
    if (params.startAlarmImmediately && params.type != ScenarioType::Normal) triggerAlarm();
}

void CrowdSimulator::spawnAgents()
{
    int nextId = 0;
    for (const auto& t : m_team)
    {
        CrowdAgent a;
        a.id = nextId++;
        a.name = t.name;
        a.memberKey = t.key;
        a.isTeamMember = true;
        a.homeRoom = t.homeRoom;
        a.color = t.color;
        a.desiredSpeed = t.speed;
        a.mass = 72.0f;
        a.radius = 0.32f;   // margen del cuerpo y brazos de los avatares principales
        a.preMovementTime = sampleNormal(1.5f, 0.4f, 0.8f, 2.5f);   // brigadistas entrenados reaccionan antes
        const NavRoom* r = m_nav->findRoom(t.homeRoom);
        a.position = r ? randomCellInRoom(*r) : m_nav->nodePosition(0);
        a.prevPosition = a.position;
        m_agents.push_back(a);
    }

    std::vector<const NavRoom*> rooms;
    for (const auto& r : m_nav->rooms())
        if (r.id != "P3_SECRETARIA" && r.id != "P3_SALA_REUNIONES_PROFESORES") rooms.push_back(&r);
    if (rooms.empty()) return;
    std::uniform_int_distribution<size_t> pickRoom(0, rooms.size() - 1);
    std::uniform_real_distribution<float> u01(0.0f, 1.0f);
    for (int i = 0; i < m_params.agentCount; ++i)
    {
        CrowdAgent a;
        a.id = nextId++;
        const NavRoom* r = rooms[pickRoom(m_rng)];
        a.homeRoom = r->id;
        a.name = "Agente " + std::to_string(a.id);
        a.mobility = u01(m_rng) < m_params.reducedMobilityFraction ? MobilityProfile::REDUCED : MobilityProfile::NORMAL;
        if (a.mobility == MobilityProfile::REDUCED)
        {
            a.desiredSpeed = sampleNormal(0.68f, 0.08f, 0.5f, 0.85f);
            a.radius = 0.33f;
            a.preMovementTime = sampleNormal(m_params.preMovementMean * 1.6f, m_params.preMovementStd, 1.0f, 60.0f);
            a.color = glm::vec3(0.62f, 0.38f, 0.85f);
        }
        else
        {
            a.desiredSpeed = sampleNormal(m_params.speedMean, m_params.speedStd, 0.9f, 1.75f);
            a.radius = sampleNormal(0.24f, 0.02f, 0.2f, 0.28f);
            a.preMovementTime = sampleNormal(m_params.preMovementMean, m_params.preMovementStd, 0.5f, 60.0f);
            a.color = glm::vec3(0.35f, 0.55f, 0.75f);
        }
        a.mass = sampleNormal(72.0f, 10.0f, 45.0f, 110.0f);
        a.height = sampleNormal(1.68f, 0.08f, 1.5f, 1.9f);
        a.position = randomCellInRoom(*r);
        a.prevPosition = a.position;
        a.replanTimer = u01(m_rng) * 6.0f;   // tiempo hasta el primer paseo
        m_agents.push_back(a);
    }
}

void CrowdSimulator::enterState(CrowdAgent& a, AgentState s, const std::string& detail)
{
    if (a.state == s && detail.empty()) return;
    a.state = s;
    a.stateTimer = 0.0f;
    a.stuckTimer = 0.0f;
    if (s != AgentState::Explore && s != AgentState::Idle)
        m_metrics.addEvent(m_time, a.id, a.name, agentStateName(s), detail);
}

void CrowdSimulator::triggerAlarm()
{
    if (m_alarm) return;
    m_alarm = true;
    m_alarmTime = m_time;
    m_metrics.addEvent(m_time, -1, "sistema", "alarma", scenarioLabel(m_params.type));
    if (m_params.type == ScenarioType::Fire)
    {
        const NavRoom* r = m_nav->findRoom(m_params.fireRoom);
        m_hazards.fireActive = true;
        m_hazards.fireOrigin = r ? r->position : m_nav->nodePosition(0);
        m_hazards.fireRadius = m_params.fireInitialRadius;
        m_hazards.smokeRadius = m_params.fireInitialRadius * 2.0f;
        m_hazardNavTimer = 1e9f;   // fuerza la primera actualización de la malla
    }
    if (m_params.type == ScenarioType::Earthquake)
    {
        m_hazards.shaking = true;
        m_hazards.shakeTimeLeft = m_params.shakeDuration;
    }
    for (auto& a : m_agents)
    {
        if (!a.isActive() || a.isManual) continue;
        if (a.state == AgentState::GoTo || a.state == AgentState::Follow || a.state == AgentState::Stopped)
            continue;   // las órdenes explícitas en curso se respetan; el operador decide
        if (m_params.type == ScenarioType::Earthquake) a.preMovementTime += m_params.shakeDuration;
        a.path = NavPath{};
        enterState(a, AgentState::Warn);
    }
}

void CrowdSimulator::forceReplanAll()
{
    for (auto& a : m_agents)
        if (a.isActive() && a.path.found()) a.needsReplan = true;
}

void CrowdSimulator::igniteAt(const glm::vec3& p, const std::string& label)
{
    if (!m_alarm)
    {
        m_params.type = ScenarioType::Fire;
        triggerAlarm();
    }
    m_hazards.fireActive = true;
    m_hazards.fireOrigin = p;
    m_hazards.fireRadius = m_params.fireInitialRadius;
    m_hazards.smokeRadius = m_params.fireInitialRadius * 2.0f;
    m_hazards.smokeOtherFloors = 0.0f;
    m_lastFireBlockRadius = -1.0f;
    m_hazardNavTimer = 1e9f;
    updateHazards(0.0f);   // bloquea el núcleo ya: las consultas inmediatas ven el incendio
    forceReplanAll();
    m_metrics.addEvent(m_time, -1, "sistema", "incendio", label);
}

void CrowdSimulator::earthquakeAt(const glm::vec3& p, const std::string& label)
{
    if (!m_alarm)
    {
        m_params.type = ScenarioType::Earthquake;
        triggerAlarm();
    }
    m_hazards.shaking = true;
    m_hazards.shakeTimeLeft = m_params.shakeDuration;
    m_hazards.powerOut = m_params.powerOutage;
    m_hazards.debris.push_back({ p, m_params.debrisRadius });
    m_nav->blockSphere(p, m_params.debrisRadius, BLOCK_DEBRIS);
    forceReplanAll();
    m_metrics.addEvent(m_time, -1, "sistema", "sismo", label);
}

void CrowdSimulator::placeObstacle(const glm::vec3& p, float radius)
{
    m_placed.push_back({ p, radius });
    applyPlacedObstacleBlocks();
    forceReplanAll();
    m_metrics.addEvent(m_time, -1, "sistema", "obstaculo", m_nav->describeLocation(p));
}

bool CrowdSimulator::moveLastObstacle(const glm::vec3& p)
{
    if (m_placed.empty()) return false;
    m_placed.back().position = p;
    m_nav->clearBlocks(BLOCK_OBSTACLE);
    applyPlacedObstacleBlocks();
    forceReplanAll();
    m_metrics.addEvent(m_time, -1, "sistema", "obstaculo_movido", m_nav->describeLocation(p));
    return true;
}

void CrowdSimulator::applyPlacedObstacleBlocks()
{
    for (const auto& o : m_placed)
    {
        const glm::vec3 clearance(o.radius + 0.28f, 0.12f, o.radius + 0.28f);
        m_nav->blockBox(AABB(o.position - clearance, o.position + clearance), BLOCK_OBSTACLE);
    }
}

void CrowdSimulator::clearPlacedObstacles()
{
    m_placed.clear();
    m_nav->clearBlocks(BLOCK_OBSTACLE);
    forceReplanAll();
}

void CrowdSimulator::updateHazards(float dt)
{
    // Incendio: crecimiento del núcleo (bloquea celdas) y del humo (costo extra + pérdida de visibilidad)
    if (m_hazards.fireActive)
    {
        m_hazards.fireRadius = std::min(m_params.fireMaxRadius, m_hazards.fireRadius + m_params.fireSpreadRate * dt);
        m_hazards.smokeRadius = std::min(m_params.smokeMaxRadius, m_hazards.smokeRadius + m_params.smokeSpreadRate * dt);
        m_hazards.smokeOtherFloors = std::min(1.0f, m_hazards.smokeOtherFloors + m_params.smokeVerticalSpread * dt);
        m_hazardNavTimer += dt;
        if (m_hazardNavTimer >= 1.0f)
        {
            m_hazardNavTimer = 0.0f;
            if (m_lastFireBlockRadius < 0.0f || std::abs(m_hazards.fireRadius - m_lastFireBlockRadius) >= m_nav->cellSize())
            {
                m_nav->clearBlocks(BLOCK_FIRE);
                m_nav->blockSphere(m_hazards.fireOrigin, m_hazards.fireRadius, BLOCK_FIRE, 1.5f);
                m_lastFireBlockRadius = m_hazards.fireRadius;
            }
            m_nav->clearExtraCost();
            m_nav->addExtraCostSphere(m_hazards.fireOrigin, m_hazards.smokeRadius, 4.0f, 1.5f);
            for (int f = 1; f <= 3; ++f)
            {
                const int ff = NavMesh::floorFromHeight(m_hazards.fireOrigin.y);
                if (f == ff) continue;
                const glm::vec3 o(m_hazards.fireOrigin.x, NavMesh::floorElevation(f), m_hazards.fireOrigin.z);
                const float w = m_hazards.smokeAt(o + glm::vec3(0.01f, 0, 0));
                if (w > 0.02f) m_nav->addExtraCostSphere(o, m_hazards.smokeRadius, 4.0f * w, 1.5f);
            }
        }
    }
    if (m_hazards.shaking)
    {
        m_hazards.shakeTimeLeft -= dt;
        if (m_hazards.shakeTimeLeft <= 0.0f)
        {
            m_hazards.shaking = false;
            m_metrics.addEvent(m_time, -1, "sistema", "fin_sacudida", "");
        }
    }
    for (auto& o : m_hazards.obstacles)
    {
        const float len = glm::distance(o.a, o.b);
        if (len < 0.1f) continue;
        o.phase += m_params.obstacleSpeed * dt / len * 3.14159265f;
        const float s = 0.5f - 0.5f * std::cos(o.phase);
        const glm::vec3 np = glm::mix(o.a, o.b, s);
        o.velocity = (np - o.position) / std::max(dt, 1e-4f);
        o.position = np;
    }
}

void CrowdSimulator::updateDensity()
{
    std::unordered_map<int64_t, int> bins;
    for (const auto& a : m_agents)
    {
        if (!a.isActive()) continue;
        bins[binKey(NavMesh::floorFromHeight(a.position.y), a.position.x, a.position.z)]++;
    }
    for (auto& a : m_agents)
    {
        if (!a.isActive()) continue;
        auto it = bins.find(binKey(NavMesh::floorFromHeight(a.position.y), a.position.x, a.position.z));
        a.localDensity = it == bins.end() ? 0 : it->second;
    }
    if (!m_alarm || m_params.densityCostWeight <= 0.0f) return;
    // Costo dinámico de congestión para A*: personas/m² por encima del flujo libre (~0.5 p/m²)
    std::vector<float> cost(m_nav->nodeCount(), 0.0f);
    bool any = false;
    for (size_t i = 0; i < cost.size(); ++i)
    {
        const glm::vec3& p = m_nav->nodePosition(static_cast<int>(i));
        auto it = bins.find(binKey(m_nav->nodeFloor(static_cast<int>(i)), p.x, p.z));
        if (it != bins.end() && it->second > 1)
        {
            cost[i] = m_params.densityCostWeight * static_cast<float>(it->second - 1);
            any = true;
        }
    }
    m_nav->setDensityCost(any ? cost : std::vector<float>{});
}

bool CrowdSimulator::planEvacuation(CrowdAgent& a)
{
    NavPath p = m_nav->findPathToNearestExit(a.position, true);
    if (!p.found())
    {
        // Desde una celda ya bloqueada (p.ej. alcanzada por escombros) se busca la libre más cercana
        const int n = m_nav->nearestNode(a.position, 3.0f, false);
        if (n >= 0) p = m_nav->findPathToNearestExit(m_nav->nodePosition(n), true);
    }
    if (!p.found()) return false;
    const bool changed = !a.exitId.empty() && a.exitId != p.exitId;
    a.exitId = p.exitId;
    if (a.path.found()) a.replans++;
    if (changed) m_metrics.addEvent(m_time, a.id, a.name, "cambio_salida", p.exitId);
    a.path = std::move(p);
    a.waypoint = 0;
    // La ruta arranca en el nodo más cercano, que puede quedar detrás del agente (en una escalera o un descanso lo
    // hacía caminar en contra de la fila y chocar de frente). Se empieza en el punto de los primeros que deja el
    // recorrido total más corto: distancia hasta él + lo que resta de la ruta desde él.
    {
        const auto& w = a.path.waypoints;
        float mejor = 1e9f;
        size_t kMejor = 0;
        float resto = 0.0f;
        std::vector<float> desde(w.size(), 0.0f);
        for (size_t k = w.size(); k-- > 0;)
        {
            desde[k] = resto;
            if (k > 0) resto += glm::distance(w[k - 1], w[k]);
        }
        for (size_t k = 0; k < w.size() && k < 6; ++k)
        {
            // solo puntos a la vista (en línea recta a través de un muro el recorrido parecía más corto y el
            // agente quedaba empujando la pared)
            if (k > 0 && std::abs(w[k].y - a.position.y) < 0.3f && !m_nav->lineOfSight(a.position, w[k])) continue;
            if (k > 0 && std::abs(w[k].y - a.position.y) >= 0.3f && glm::distance(a.position, w[k]) > 1.5f) continue;
            const float total = glm::distance(a.position, w[k]) + desde[k];
            if (total < mejor - 1e-3f) { mejor = total; kMejor = k; }
        }
        a.waypoint = kMejor;
    }
    if (a.plannedLength <= 0.0f) a.plannedLength = a.path.length;
    a.needsReplan = false;
    return true;
}

// En escaleras y descansos cada sentido de marcha va por su carril (a la derecha del tramo): quien sube y quien
// baja se cruzan sin encimarse. Los tramos miden ~1.25 m: 0.30 m + radio 0.24 m queda dentro del medio ancho.
glm::vec3 CrowdSimulator::laneWaypoint(const CrowdAgent& a, size_t k) const
{
    const auto& wps = a.path.waypoints;
    if (k >= wps.size() || k >= a.path.waypointNodes.size() ||
        m_nav->nodeKind(a.path.waypointNodes[k]) == NavNodeKind::Floor)
        return wps[k];
    // Dirección del tramo (no la del agente al punto: estando casi encima del punto esa dirección es aleatoria y el
    // objetivo saltaba de lado a lado; el agente giraba alrededor del descanso sin avanzar y se veía temblar)
    glm::vec3 seg = k > 0 ? wps[k] - wps[k - 1] : (k + 1 < wps.size() ? wps[k + 1] - wps[k] : wps[k] - a.position);
    seg.y = 0.0f;
    const float l = glm::length(seg);
    if (l < 1e-3f) return wps[k];
    seg /= l;
    return wps[k] + glm::vec3(-seg.z, 0.0f, seg.x) * kStairLaneOffset;
}

bool CrowdSimulator::followPath(CrowdAgent& a, glm::vec3& dir, float& speedFactor, bool& onStairs)
{
    const auto& wps = a.path.waypoints;
    onStairs = false;
    const auto isStairWaypoint = [&](size_t index) {
        return index < a.path.waypointNodes.size() &&
               m_nav->nodeKind(a.path.waypointNodes[index]) != NavNodeKind::Floor;
    };
    const auto isStairSegment = [&](size_t index) {
        return isStairWaypoint(index) || (index > 0 && isStairWaypoint(index - 1));
    };
    while (a.waypoint < wps.size())
    {
        const glm::vec3 d = laneWaypoint(a, a.waypoint) - a.position;
        if (isStairSegment(a.waypoint))
        {
            // Complete each stair or landing segment in 3D before changing direction.
            if (glm::length(d) >= 0.06f) break;
            ++a.waypoint;
            continue;
        }
        const bool vertical = std::abs(d.y) > 0.12f;
        const float h = glm::length(glm::vec2(d.x, d.z));
        if (h >= (vertical ? 0.12f : kArriveRadius) || std::abs(d.y) >= 0.35f) break;
        // No se abandona una esquina hasta ver el punto siguiente: si no, se apunta a través del muro y la
        // repulsión del muro puede equilibrar el avance para siempre
        if (!vertical && h > 0.10f && a.waypoint + 1 < wps.size() &&
            NavMesh::floorFromHeight(wps[a.waypoint + 1].y) == NavMesh::floorFromHeight(a.position.y) &&
            a.waypoint + 1 < a.path.waypointNodes.size() &&
            m_nav->nodeKind(a.path.waypointNodes[a.waypoint + 1]) == NavNodeKind::Floor &&
            !m_nav->lineOfSight(a.position, wps[a.waypoint + 1])) break;
        a.waypoint++;
    }
    if (a.waypoint >= wps.size()) return false;

    // Atajo: si hay línea de visión al siguiente waypoint, se apunta a él (recupera empujones laterales)
    if ((a.id + static_cast<int>(m_time / m_params.fixedDt)) % 8 == 0 && a.waypoint + 1 < wps.size() &&
        !isStairSegment(a.waypoint) && !isStairWaypoint(a.waypoint + 1))
    {
        const glm::vec3& nxt = wps[a.waypoint + 1];
        if (std::abs(nxt.y - a.position.y) < 0.1f && m_nav->lineOfSight(a.position, nxt)) a.waypoint++;
    }
    const glm::vec3 t = laneWaypoint(a, a.waypoint);
    glm::vec3 d = t - a.position;
    onStairs = isStairSegment(a.waypoint) || std::abs(d.y) > 0.12f || m_nav->cellAt(a.position) < 0;
    if (!onStairs) d.y = 0.0f;
    const float len = glm::length(d);
    dir = len > 1e-4f ? d / len : glm::vec3(0.0f);
    speedFactor = onStairs ? kStairSpeedFactor : 1.0f;
    return true;
}

void CrowdSimulator::stepAgent(CrowdAgent& a, size_t index, float dt)
{
    a.stateTimer += dt;
    a.desiredDirection = glm::vec3(0.0f);
    a.onRail = false;
    if (!a.isActive() || a.isManual) return;

    // Humo y fuego: dosis acumulada e incapacitación
    if (m_hazards.fireActive)
    {
        const float smoke = m_hazards.smokeAt(a.position);
        a.smokeExposure += smoke * dt;
        a.riskScore = std::min(100.0f, 100.0f * a.smokeExposure / m_params.incapacitationDose + 40.0f * smoke);
        const bool sameFloor = NavMesh::floorFromHeight(a.position.y) == NavMesh::floorFromHeight(m_hazards.fireOrigin.y);
        const float dFire = glm::length(glm::vec2(a.position.x - m_hazards.fireOrigin.x, a.position.z - m_hazards.fireOrigin.z));
        if ((sameFloor && dFire < m_hazards.fireRadius - 0.3f) || a.smokeExposure > m_params.incapacitationDose)
        {
            a.velocity = glm::vec3(0.0f);
            enterState(a, AgentState::Incapacitated, sameFloor && dFire < m_hazards.fireRadius ? "alcanzado por el fuego" : "dosis de humo");
            return;
        }
    }

    float speedFactor = 1.0f;
    bool onStairs = false;
    glm::vec3 dir(0.0f);

    switch (a.state)
    {
    case AgentState::Idle:
        if (!a.isTeamMember && !m_alarm)
        {
            a.replanTimer -= dt;
            if (a.replanTimer <= 0.0f)
            {
                if (const NavRoom* r = m_nav->findRoom(a.homeRoom))
                {
                    NavPath p = m_nav->findPathTo(a.position, randomCellInRoom(*r, 10));
                    if (p.found() && p.length < 25.0f) { a.path = std::move(p); a.waypoint = 0; enterState(a, AgentState::Explore); }
                }
                a.replanTimer = std::uniform_real_distribution<float>(4.0f, 10.0f)(m_rng);
            }
        }
        break;
    case AgentState::Explore:
        if (!followPath(a, dir, speedFactor, onStairs)) enterState(a, AgentState::Idle);
        speedFactor *= 0.6f;   // paseo
        break;
    case AgentState::Warn:
        // Advertir: los integrantes alertan a quienes están cerca, acortando su tiempo de reacción
        if (a.isTeamMember && a.stateTimer < dt * 1.5f)
        {
            for (auto& o : m_agents)
                if (&o != &a && o.state == AgentState::Warn && glm::distance(o.position, a.position) < 8.0f)
                    o.preMovementTime = std::min(o.preMovementTime, o.stateTimer + 1.5f);
        }
        // Brigadistas: los 5 integrantes evacúan al final. Se quedan en su ambiente avisando hasta que a todo ocupante
        // en marcha le falte menos del 30 % de su recorrido y luego cierran la marcha. Esperan en el
        // ambiente y no en los pasillos, para no estorbar. Límite: 150 s antes del tiempo máximo.
        if (a.isTeamMember && m_time - m_alarmTime < m_params.maxSimTime - 150.0f)
        {
            if (a.sweepPath < 0.0f)
            {
                const NavPath r = m_nav->findPathToNearestExit(a.position, true);
                a.sweepPath = r.found() ? r.length : 0.0f;
            }
            if (civilRemaining() > 0.3f * a.sweepPath) break;   // la fila de la escalera avanza a ~0.5 m/s; ellos a ~1.2
        }
        if (!m_hazards.shaking || a.stateTimer > m_params.shakeDuration)
        {
            if (a.stateTimer >= a.preMovementTime)
            {
                if (planEvacuation(a)) enterState(a, AgentState::Evacuate, a.exitId);
                else enterState(a, AgentState::Wait, "sin ruta a salida");
            }
        }
        break;
    case AgentState::Evacuate:
    case AgentState::Assist:
    {
        if (a.state == AgentState::Evacuate && a.isTeamMember && a.assistTarget < 0 && a.stateTimer < dt * 1.5f)
        {
            // Auxiliar: el integrante busca a un agente de movilidad reducida cercano sin ayuda
            float best = 20.0f;
            int bestIdx = -1;
            for (size_t j = 0; j < m_agents.size(); ++j)
            {
                const auto& o = m_agents[j];
                if (o.mobility != MobilityProfile::REDUCED || o.assistedBy >= 0 || !o.isActive()) continue;
                if (NavMesh::floorFromHeight(o.position.y) != NavMesh::floorFromHeight(a.position.y)) continue;
                const float d = glm::distance(o.position, a.position);
                if (d < best) { best = d; bestIdx = static_cast<int>(j); }
            }
            NavPath toTarget;
            if (bestIdx >= 0) toTarget = m_nav->findPathTo(a.position, m_agents[bestIdx].position);
            if (toTarget.found())   // a quien quedó encerrado no se le puede auxiliar: el integrante evacúa
            {
                a.assistTarget = bestIdx;
                m_agents[bestIdx].assistedBy = static_cast<int>(index);
                a.path = std::move(toTarget);
                a.waypoint = 0;
                enterState(a, AgentState::Assist, m_agents[bestIdx].name);
            }
        }
        if (a.state == AgentState::Assist)
        {
            CrowdAgent& t = m_agents[a.assistTarget];
            if (!t.isActive()) { a.assistTarget = -1; a.needsReplan = true; enterState(a, AgentState::Evacuate); break; }
            if (glm::distance(t.position, a.position) < 1.6f)
            {
                // Escolta: ambos evacúan; el asistido acelera con ayuda y el integrante ajusta su paso
                t.desiredSpeed = std::min(1.0f, t.desiredSpeed * 1.3f);
                if (t.state == AgentState::Warn || t.state == AgentState::Wait) t.preMovementTime = 0.0f;
                a.desiredSpeed = std::min(a.desiredSpeed, t.desiredSpeed + 0.05f);
                a.needsReplan = true;
                enterState(a, AgentState::Evacuate, "escoltando a " + t.name);
                break;
            }
            a.replanTimer -= dt;
            if (a.replanTimer <= 0.0f || !a.path.found())
            {
                a.path = m_nav->findPathTo(a.position, t.position);
                a.waypoint = 0;
                a.replanTimer = 1.0f;
                if (!a.path.found())
                {
                    t.assistedBy = -1;
                    a.assistTarget = -1;
                    a.needsReplan = true;
                    enterState(a, AgentState::Evacuate, "auxilio imposible: " + t.name);
                    break;
                }
            }
            followPath(a, dir, speedFactor, onStairs);
            break;
        }
        if (a.needsReplan || !a.path.found())
        {
            if (!planEvacuation(a)) { enterState(a, AgentState::Wait, "ruta bloqueada"); break; }
        }
        // Replanificación periódica en congestión: el costo de densidad puede abrir otra salida
        a.replanTimer -= dt;
        if (a.replanTimer <= 0.0f)
        {
            a.replanTimer = 4.0f;
            if (a.localDensity >= 3) planEvacuation(a);
        }
        // Brigadistas al final: mientras algún ocupante tenga más recorrido pendiente, el integrante cierra la marcha
        // con paso más lento (sin detenerse: en un pasillo angosto bloquearía la fila).
        if (a.isTeamMember && a.assistTarget < 0 && m_time - m_alarmTime < m_params.maxSimTime - 45.0f &&
            civilRemaining() > remainingPathLength(a) - 1.0f)
            speedFactor *= 0.7f;
        if (!followPath(a, dir, speedFactor, onStairs))
        {
            const NavExit* ex = m_nav->findExit(a.exitId);
            if (ex && glm::distance(ex->position, a.position) < kExitReach + 0.6f)
            {
                a.evacuationTime = m_time - m_alarmTime;
                if (!a.isTeamMember) m_lastCivilExit = m_time;
                a.velocity = glm::vec3(0.0f);
                enterState(a, AgentState::Evacuated, a.exitId);
            }
            else
            {
                a.needsReplan = true;
            }
        }
        break;
    }
    case AgentState::Wait:
        a.replanTimer -= dt;
        if (a.replanTimer <= 0.0f)
        {
            a.replanTimer = 2.0f;
            if (planEvacuation(a)) enterState(a, AgentState::Evacuate, "ruta disponible: " + a.exitId);
        }
        break;
    case AgentState::GoTo:
        if (a.needsReplan && !a.targetRoom.empty())
        {
            const glm::vec3 goal = a.path.waypoints.empty() ? a.position : a.path.waypoints.back();
            NavPath p = m_nav->findPathTo(a.position, goal);
            if (p.found()) { a.path = std::move(p); a.waypoint = 0; a.replans++; }
            a.needsReplan = false;
        }
        if (!followPath(a, dir, speedFactor, onStairs))
        {
            m_metrics.addEvent(m_time, a.id, a.name, "llego", a.targetRoom);
            enterState(a, AgentState::Idle);
        }
        break;
    case AgentState::Follow:
    {
        if (a.followTarget < 0 || a.followTarget >= static_cast<int>(m_agents.size()) || !m_agents[a.followTarget].isActive())
        {
            enterState(a, AgentState::Idle, "objetivo de seguimiento no disponible");
            break;
        }
        const CrowdAgent& leader = m_agents[a.followTarget];
        a.replanTimer -= dt;
        if (a.replanTimer <= 0.0f)
        {
            a.replanTimer = 1.0f;
            a.path = m_nav->findPathTo(a.position, leader.position);
            a.waypoint = 0;
        }
        if (glm::distance(leader.position, a.position) > 1.6f) followPath(a, dir, speedFactor, onStairs);
        break;
    }
    default:
        break;
    }

    // El humo reduce la velocidad de marcha (visibilidad), hasta el factor configurado
    if (m_hazards.fireActive) speedFactor *= 1.0f - (1.0f - m_params.smokeSpeedFactor) * m_hazards.smokeAt(a.position);
    a.desiredDirection = dir;

    const bool singleStair = m_nav->isStairBlocked(0) || m_nav->isStairBlocked(1);
    if (singleStair && onStairs && isMovingState(a.state) && glm::length(dir) > 0.0f &&
        a.waypoint < a.path.waypointNodes.size() && m_nav->walkable(a.position))
    {
        const int mouthNode = a.path.waypointNodes[a.waypoint];
        const glm::vec3 mouth = m_nav->nodePosition(mouthNode);
        const float myDistance = glm::distance(a.position, mouth);
        // Solo compiten los agentes que van a entrar por el mismo descanso. La referencia no
        // tiene desfase de carril: comparar objetivos desplazados podía crear esperas circulares.
        if (myDistance < 0.95f && m_nav->nodeKind(mouthNode) == NavNodeKind::Landing)
            for (const auto& other : m_agents)
            {
                if (&other == &a || !other.isActive() || !isMovingState(other.state) ||
                    std::abs(other.position.y - mouth.y) > 0.35f ||
                    other.waypoint >= other.path.waypointNodes.size()) continue;
                const float otherDistance = glm::distance(other.position, mouth);
                if (otherDistance >= a.radius + other.radius + kSeparationMargin + 0.10f) continue;
                const bool sameMouth = other.path.waypointNodes[other.waypoint] == mouthNode;
                const bool hasPriority = otherDistance < myDistance - 0.015f ||
                    (std::abs(otherDistance - myDistance) <= 0.015f && other.id < a.id);
                if (sameMouth && hasPriority)
                {
                    a.desiredDirection = glm::vec3(0.0f);
                    return;
                }
            }
    }
    else if (!singleStair && onStairs && isMovingState(a.state) && glm::length(dir) > 0.0f && m_nav->walkable(a.position))
    {
        // Entrada controlada a la escalera: desde el piso solo se entra si nadie ocupa la boca del tramo. Quien espera
        // queda en el piso (fuerzas sociales + separación ordenan la fila); antes varios entraban al raíl a la vez
        // desde distintos lados, convergían en el mismo punto del descanso y quedaban encimados sin poder separarse.
        const glm::vec3 boca = laneWaypoint(a, a.waypoint);
        const float miDist = glm::distance(glm::vec2(a.position.x, a.position.z), glm::vec2(boca.x, boca.z));
        for (const auto& o : m_agents)
        {
            if (&o == &a || !o.isActive() || !isMovingState(o.state)) continue;
            if (std::abs(o.position.y - boca.y) > 0.6f) continue;
            const float suDist = glm::distance(glm::vec2(o.position.x, o.position.z), glm::vec2(boca.x, boca.z));
            // ocupa la boca quien ya está en la escalera, o quien está más cerca de ella que yo (entra primero)
            const bool ocupa = o.onRail ? suDist < o.radius + a.radius + kSeparationMargin + 0.15f
                                        : (suDist < miDist - 0.02f || (std::abs(suDist - miDist) <= 0.02f && o.id < a.id)) &&
                                              suDist < o.radius + a.radius + kSeparationMargin + 0.15f;
            if (ocupa)
            {
                a.desiredDirection = glm::vec3(0.0f);
                return;
            }
        }
    }
    if (onStairs && isMovingState(a.state) && glm::length(dir) > 0.0f)
    {
        // Escaleras: se sigue la polilínea 3D de la malla (los peldaños están en los nodos stair/landing)
        float v = a.desiredSpeed * speedFactor;
        for (const auto& o : m_agents)
        {
            if (&o == &a || !o.isActive()) continue;
            const glm::vec3 rel = o.position - a.position;
            // (la distancia mínima de la fila la impone la regla de orden de más abajo; aquí solo se modera la marcha)
            if (glm::length(rel) < 0.75f && glm::dot(rel, dir) > 0.0f) v *= 0.8f;
        }
        const glm::vec3 target = laneWaypoint(a, a.waypoint);
        const float dist = glm::distance(target, a.position);
        // Aceleración acotada también sobre la escalera (sin saltos de velocidad)
        const glm::vec3 v0 = a.velocity;
        glm::vec3 dv = dir * v - a.velocity;
        const float dvm = glm::length(dv);
        if (dvm > kMaxAccel * dt) dv *= kMaxAccel * dt / dvm;
        a.velocity += dv;
        float step = std::min(dist, std::max(0.0f, glm::dot(a.velocity, dir)) * dt);
        // Fila sin contacto ordenada por lo que falta recorrer de la ruta: en la escalera (un carril por tramo) y en
        // el descanso, donde el tramo gira 180°, "quien va delante" es quien está más cerca de su salida medido sobre
        // la ruta, no quien queda frente a la dirección de marcha. Nadie da un paso que lo acerque a menos de
        // r_a + r_b + margen de alguien más adelantado. Al ser un orden total, el primero nunca queda bloqueado
        // (antes, con la regla por dirección, hubo solapes de 0.49 m y la fila se trababa en el descanso).
        const float pasoLibre = step;
        if (a.railWait < kRailDeadlockTime)
        {
            const float restA = remainingPathLength(a);
            const glm::vec3 next = a.position + dir * step;
            for (const auto& o : m_agents)
            {
                if (&o == &a || !o.isActive() || !o.onRail) continue;
                glm::vec3 rel = o.position - a.position;
                if (std::abs(rel.y) > 1.2f) continue;
                rel.y = 0.0f;
                const float minDist = a.radius + o.radius + kSeparationMargin;
                const float d0 = glm::length(rel);
                if (d0 > minDist + 0.6f) continue;
                const float restO = remainingPathLength(o);
                if (!(restO < restA - 0.01f || (std::abs(restO - restA) <= 0.01f && o.id < a.id))) continue;
                glm::vec3 rel1 = o.position - next;
                rel1.y = 0.0f;
                const float d1 = glm::length(rel1);
                if (d1 >= minDist || d1 >= d0) continue;
                // se acerca solo hasta la distancia mínima a lo largo de su dirección
                glm::vec3 dirH(dir.x, 0.0f, dir.z);
                const float hl = glm::length(dirH);
                float allowed = 0.0f;
                if (hl > 1e-4f)
                {
                    dirH /= hl;
                    const float along = glm::dot(rel, dirH);
                    const float lat2 = std::max(0.0f, d0 * d0 - along * along);
                    if (lat2 < minDist * minDist && along > 0.0f)
                        allowed = std::max(0.0f, (along - std::sqrt(minDist * minDist - lat2)) / hl);
                }
                step = std::min(step, allowed);
            }
        }
        else
        {
            // Bloqueo circular (agentes hacia salidas distintas en el mismo tramo): avanza a paso lento rozando
            step = std::min(pasoLibre, 0.3f * a.desiredSpeed * dt);
        }
        a.railWait = step < 0.05f * a.desiredSpeed * dt ? a.railWait + dt : 0.0f;
        // La velocidad acompaña al paso real recortado por la fila, con la aceleración acotada del modelo
        // (antes se reducía a la mitad en un paso: frenadas de ~30 m/s2)
        {
            const glm::vec3 vReal = dt > 0.0f ? dir * (step / dt) : glm::vec3(0.0f);
            glm::vec3 dvr = vReal - v0;   // un solo cambio por paso, respecto de la velocidad al inicio
            const float m = glm::length(dvr);
            if (m > kMaxAccel * dt) dvr *= kMaxAccel * dt / m;
            a.velocity = v0 + dvr;
        }
        if (m_doors && m_doors->blocksAgentStep(a.position, a.position + dir * step, a.radius))
        {
            step = 0.0f;
            a.velocity = glm::vec3(0.0f);
        }
        a.position += dir * step;
        a.distanceTravelled += step;
        a.desiredDirection = glm::vec3(0.0f);
        a.onRail = true;   // ya integrado: applyForces lo omite
        a.stuckTimer = 0.0f;
        return;
    }
    a.desiredDirection = isMovingState(a.state) ? dir * speedFactor : glm::vec3(0.0f);
}

glm::vec3 CrowdSimulator::wallForce(const CrowdAgent& a) const
{
    // Muro implícito = celda ausente o bloqueada. Como en Helbing-Farkas-Vicsek (2000) se usa el
    // punto de muro más cercano (no la suma de celdas, que frenaría a los agentes frente a las puertas).
    const float c = m_nav->cellSize();
    const float h = 0.5f * c;
    float best = 1e9f;
    glm::vec3 bestN(0.0f);
    const float cx = (std::floor(a.position.x / c) + 0.5f) * c;
    const float cz = (std::floor(a.position.z / c) + 0.5f) * c;
    for (int dx = -3; dx <= 3; ++dx)
    {
        for (int dz = -3; dz <= 3; ++dz)
        {
            if (dx == 0 && dz == 0) continue;
            const glm::vec3 q(cx + static_cast<float>(dx) * c, a.position.y, cz + static_cast<float>(dz) * c);
            if (m_nav->walkable(q)) continue;
            // Punto más cercano del cuadrado de la celda
            const float px = std::clamp(a.position.x, q.x - h, q.x + h);
            const float pz = std::clamp(a.position.z, q.z - h, q.z + h);
            const glm::vec3 diff(a.position.x - px, 0.0f, a.position.z - pz);
            const float d = glm::length(diff);
            if (d < best && d > 1e-5f) { best = d; bestN = diff / d; }
        }
    }
    // Las celdas de Blender ya están erosionadas por el radio del agente de diseño (0.20 m): la superficie
    // real del muro está 0.20 m más allá del borde de la última celda transitable.
    const float wallDist = best + kNavErosion;
    if (wallDist > 1.0f) return glm::vec3(0.0f);
    return bestN * (kWallA * std::exp((a.radius - wallDist) / kWallB));
}

void CrowdSimulator::applyForces(float dt)
{
    const size_t n = m_agents.size();
    if (m_contactPrev.size() != n * n) m_contactPrev.assign(n * n, 0);
    std::vector<glm::vec3> forces(n, glm::vec3(0.0f));

    for (size_t i = 0; i < n; ++i)
    {
        CrowdAgent& a = m_agents[i];
        if (!a.isActive() || a.isManual) continue;
        if (a.onRail) continue;
        const bool moving = glm::length(a.desiredDirection) > 1e-4f;
        glm::vec3 dirN = moving ? glm::normalize(a.desiredDirection) : glm::vec3(0.0f);
        const float sf = moving ? glm::length(a.desiredDirection) : 0.0f;
        glm::vec3 F = SFM::computeDesiredVelocityForce(a.mass, a.velocity, dirN, a.desiredSpeed * sf, sfm.tau);

        for (size_t j = 0; j < n; ++j)
        {
            if (j == i) continue;
            const CrowdAgent& b = m_agents[j];
            if (!b.isActive()) continue;
            const glm::vec3 d = a.position - b.position;
            if (std::abs(d.y) > 1.2f || d.x * d.x + d.z * d.z > 9.0f) continue;
            F += SFM::computeAgentRepulsionForce(a.position, a.velocity, a.radius, b.position, b.velocity, b.radius, dirN, sfm);
            // Contacto registrado (métrica de colisiones): cuerpos apretados contra el margen de seguridad. Con la
            // restricción de separación nunca llegan a solaparse; esto cuenta las interacciones de empuje.
            const bool contact = glm::length(glm::vec2(d.x, d.z)) < a.radius + b.radius + kSeparationMargin + 0.02f;
            uint8_t& prev = m_contactPrev[std::min(i, j) * n + std::max(i, j)];
            if (i < j)
            {
                if (contact && !prev) { a.agentContacts++; m_agents[j].agentContacts++; }
                prev = contact ? 1 : 0;
            }
        }
        for (const auto& o : m_hazards.obstacles)
        {
            const glm::vec3 d = a.position - o.position;
            if (std::abs(d.y) > 1.2f || glm::length(d) > 4.0f) continue;
            F += SFM::computeAgentRepulsionForce(a.position, a.velocity, a.radius, o.position, o.velocity, o.radius, dirN, sfm) * 1.5f;
        }
        if (a.unstickTimer > 0.0f) a.unstickTimer -= dt;   // la malla sigue impidiendo atravesar el muro
        else F += wallForce(a);
        forces[i] = F;
    }

    for (size_t i = 0; i < n; ++i)
    {
        CrowdAgent& a = m_agents[i];
        a.wallImpact = false;
        if (!a.isActive() || a.isManual || a.onRail) continue;
        const bool moving = glm::length(a.desiredDirection) > 1e-4f;

        glm::vec3 acc = forces[i] / a.mass;
        acc.y = 0.0f;
        glm::vec3 nv = a.velocity + acc * dt;
        nv.y = 0.0f;
        if (!moving) nv *= std::exp(-dt / 0.35f);   // en reposo: se frena (sin fuerza impulsora)
        const float vmax = std::min(2.5f, a.desiredSpeed * 1.3f);
        const float vm = glm::length(nv);
        if (vm > vmax) nv *= vmax / vm;
        // Cota física de aceleración sobre el cambio total de velocidad del paso
        glm::vec3 dv = nv - a.velocity;
        dv.y = 0.0f;
        const float dvm = glm::length(dv);
        if (dvm > kMaxAccel * dt) dv *= kMaxAccel * dt / dvm;
        a.velocity += dv;
        a.velocity.y = 0.0f;

        // Integración con restricción a la malla: si el paso entra en un muro se desliza por el eje libre
        const glm::vec3 step = a.velocity * dt;
        glm::vec3 np = a.position + step;
        const auto doorBlocks = [&](const glm::vec3& pos) {
            return m_doors && m_doors->blocksAgentStep(a.position, pos, a.radius);
        };
        const bool doorHit = doorBlocks(np);
        const bool inside = m_nav->walkable(a.position);
        if (doorHit || (inside && !m_nav->walkable(np)))
        {
            const glm::vec3 px(a.position.x + step.x, a.position.y, a.position.z);
            const glm::vec3 pz(a.position.x, a.position.y, a.position.z + step.z);
            // Contacto con muro: se anula la componente normal (impulso de contacto, se registra como colisión)
            const float minSlide = 0.1f * a.desiredSpeed * dt;   // un deslizamiento que no avanza no cuenta
            if (!doorBlocks(px) && m_nav->walkable(px) && std::abs(step.x) > minSlide) { np = px; a.velocity.z = 0.0f; }
            else if (!doorBlocks(pz) && m_nav->walkable(pz) && std::abs(step.z) > minSlide) { np = pz; a.velocity.x = 0.0f; }
            else
            {
                // Esquina (p. ej. jamba de una puerta): la fuerza del muro puede anular la de avance y dejar al
                // agente clavado en el borde de la celda. Se prueba la dirección deseada girada ±45° y ±90°.
                np = a.position;
                a.velocity = glm::vec3(0.0f);
                glm::vec3 want(a.desiredDirection.x, 0.0f, a.desiredDirection.z);
                if (glm::length(want) > 1e-4f)
                {
                    want = glm::normalize(want) * (0.5f * a.desiredSpeed * dt);
                    for (float ang : { 0.785398f, -0.785398f, 1.570796f, -1.570796f })
                    {
                        const float c = std::cos(ang), sn = std::sin(ang);
                        const glm::vec3 r(want.x * c - want.z * sn, 0.0f, want.x * sn + want.z * c);
                        if (!doorBlocks(a.position + r) && m_nav->walkable(a.position + r)) { np = a.position + r; break; }
                    }
                }
            }
            a.wallImpact = true;
            if (a.stuckTimer <= 0.0f) a.wallContacts++;
            a.stuckTimer += dt;
        }
        else if (moving && glm::length(step) < a.desiredSpeed * dt * 0.1f)
        {
            a.stuckTimer += dt;
        }
        else
        {
            a.stuckTimer = std::max(0.0f, a.stuckTimer - dt);
        }
        a.distanceTravelled += glm::distance(glm::vec2(np.x, np.z), glm::vec2(a.position.x, a.position.z));
        a.position = np;
        const int cell = m_nav->cellAt(a.position);
        if (cell >= 0) a.position.y = m_nav->nodePosition(cell).y;
        // Vaivén: velocidad no nula pero sin avance neto (stuckTimer no lo ve)
        bool noProgress = false;
        if ((a.progressTimer += dt) >= 4.0f)
        {
            noProgress = moving && glm::distance(a.position, a.progressPos) < 0.4f;
            a.progressTimer = 0.0f;
            a.progressPos = a.position;
        }
        if ((a.stuckTimer > 3.0f || noProgress) && isMovingState(a.state))
        {
            a.needsReplan = true;
            a.stuckTimer = 0.0f;
            a.unstickTimer = 1.5f;
            m_metrics.addEvent(m_time, a.id, a.name, "atascado", "replanificando");
        }
    }
}

// Restricción dura de no interpenetración (proyección de posiciones, como en PBD): tras integrar las fuerzas
// sociales, se proyectan los pares hacia la distancia r_i + r_j + margen cuando hay espacio disponible.
// Los agentes manuales y los que están sobre un peldaño no se proyectan lateralmente.
void CrowdSimulator::separateAgents()
{
    const size_t n = m_agents.size();
    for (int it = 0; it < kSeparationIters; ++it)
    {
        bool moved = false;
        for (size_t i = 0; i < n; ++i)
        {
            CrowdAgent& a = m_agents[i];
            if (!a.isActive()) continue;
            for (size_t j = i + 1; j < n; ++j)
            {
                CrowdAgent& b = m_agents[j];
                if (!b.isActive()) continue;
                glm::vec3 d = a.position - b.position;
                if (std::abs(d.y) > 1.2f) continue;
                d.y = 0.0f;
                const float minDist = a.radius + b.radius + kSeparationMargin;
                const float dist2 = d.x * d.x + d.z * d.z;
                if (dist2 >= minDist * minDist) continue;
                float dist = std::sqrt(dist2);
                if (dist < 1e-4f)
                {   // superpuestos exactamente: dirección determinista (reproducible) según los índices
                    const float ang = 2.399963f * static_cast<float>(i * 31 + j);
                    d = glm::vec3(std::cos(ang), 0.0f, std::sin(ang));
                    dist = 0.0f;
                }
                else d /= dist;
                const float pen = minDist - dist;
                // En raíl sobre peldaños no se le puede desplazar lateralmente; sobre un descanso transitable sí
                const bool fixA = a.isManual || (a.onRail && !m_nav->walkable(a.position));
                const bool fixB = b.isManual || (b.onRail && !m_nav->walkable(b.position));
                if (fixA && fixB) continue;
                const float wa = fixA ? 0.0f : (fixB ? 1.0f : 0.5f);
                const float wb = 1.0f - wa;
                // Se prueba la dirección natural (de centro a centro) y, si choca con un muro o marco de puerta,
                // giros de 45° hasta encontrar un desplazamiento transitable (p. ej. dos agentes en un umbral)
                const auto canPush = [&](const CrowdAgent& agent, const glm::vec3& pos) {
                    return m_nav->walkable(pos) && (!m_doors || !m_doors->blocksAgentStep(agent.position, pos, agent.radius));
                };
                bool resolved = false;
                glm::vec3 pa = a.position, pb = b.position;
                for (int r = 0; r < 8 && !resolved; ++r)
                {
                    const float ang = (r % 2 ? 1.0f : -1.0f) * 0.785398f * static_cast<float>((r + 1) / 2);
                    const float c = std::cos(ang), sn = std::sin(ang);
                    const glm::vec3 dr(d.x * c - d.z * sn, 0.0f, d.x * sn + d.z * c);
                    // la componente a lo largo de d debe deshacer el solape: se alarga el empuje al girar
                    const float push = pen / std::max(0.35f, glm::dot(dr, d));
                    const glm::vec3 ca = a.position + dr * (push * wa), cb = b.position - dr * (push * wb);
                    if ((wa == 0.0f || canPush(a, ca)) && (wb == 0.0f || canPush(b, cb))) { pa = ca; pb = cb; resolved = true; }
                    else if (!fixB && (wb == 0.0f || wa > 0.0f) && canPush(b, b.position - dr * push)) { pa = a.position; pb = b.position - dr * push; resolved = true; }
                    else if (!fixA && canPush(a, a.position + dr * push)) { pa = a.position + dr * push; pb = b.position; resolved = true; }
                }
                if (!resolved) continue;   // encajonados entre muros: lo resuelven las fuerzas
                // Corrección solo de posición: la velocidad la siguen gobernando las fuerzas (aceleración acotada)
                a.position.x = pa.x; a.position.z = pa.z;
                b.position.x = pb.x; b.position.z = pb.z;
                moved = true;
            }
        }
        if (!moved) break;
    }
}

void CrowdSimulator::stepOnce()
{
    if (!m_nav) return;
    const float dt = m_params.fixedDt;
    for (auto& a : m_agents) a.prevPosition = a.position;

    updateHazards(dt);
    m_densityTimer += dt;
    if (m_densityTimer >= 1.0f)
    {
        m_densityTimer = 0.0f;
        updateDensity();
    }

    // Replanificación selectiva: solo quien tiene celdas recién bloqueadas en su ruta restante
    if (m_nav->blockRevision() != m_lastBlockRevision)
    {
        m_lastBlockRevision = m_nav->blockRevision();
        for (auto& a : m_agents)
        {
            if (!a.isActive() || !a.path.found()) continue;
            for (int node : a.path.nodes)
                if (m_nav->isBlocked(node)) { a.needsReplan = true; break; }
        }
    }
    for (auto& a : m_agents)
    {
        if (a.needsReplan && (a.state == AgentState::Evacuate))
        {
            if (!planEvacuation(a)) enterState(a, AgentState::Wait, "ruta bloqueada");
        }
    }

    for (size_t i = 0; i < m_agents.size(); ++i) stepAgent(m_agents[i], i, dt);
    applyForces(dt);
    separateAgents();
    m_time += dt;

    m_sampleTimer += dt;
    if (m_sampleTimer >= 1.0f && m_alarm)
    {
        m_sampleTimer = 0.0f;
        const Stats s = stats();
        m_metrics.addSample({ m_time, s.evacuated, s.evacuating, s.waiting, s.incapacitated,
                              s.total - s.evacuated - s.incapacitated, s.meanSpeed, s.maxDensity, s.congestedCells,
                              s.agentContacts, s.wallContacts, s.replans });
    }
    if (m_alarm && !m_finished)
    {
        bool anyActive = false;
        for (const auto& a : m_agents)
            if (a.isActive() && a.state != AgentState::Wait && !a.isManual) anyActive = true;
        if (!anyActive || m_time - m_alarmTime > m_params.maxSimTime)
        {
            m_finished = true;
            m_metrics.addEvent(m_time, -1, "sistema", "fin_simulacion", "");
        }
    }
}

int CrowdSimulator::update(float frameDt)
{
    if (m_paused || !m_nav) { m_alpha = 1.0f; return 0; }
    m_accumulator += std::min(frameDt, 0.25f) * timeScale;
    int steps = 0;
    const int maxSteps = static_cast<int>(8 * std::max(1.0f, timeScale));
    while (m_accumulator >= m_params.fixedDt && steps < maxSteps)
    {
        stepOnce();
        m_accumulator -= m_params.fixedDt;
        steps++;
    }
    if (steps == maxSteps) m_accumulator = 0.0f;   // evita la espiral de la muerte si el CPU no alcanza
    m_alpha = std::clamp(m_accumulator / m_params.fixedDt, 0.0f, 1.0f);
    return steps;
}

bool CrowdSimulator::commandGoTo(int idx, const glm::vec3& target, const std::string& label, std::string* reason, NavPath* outPath)
{
    if (idx < 0 || idx >= static_cast<int>(m_agents.size())) { if (reason) *reason = "agente inexistente"; return false; }
    CrowdAgent& a = m_agents[idx];
    if (!a.isActive()) { if (reason) *reason = a.name + " ya no esta en el edificio"; return false; }
    NavPath p = m_nav->findPathTo(a.position, target);
    if (!p.found()) { if (reason) *reason = "no hay ruta transitable hacia " + label; return false; }
    if (outPath) *outPath = p;
    a.path = std::move(p);
    a.waypoint = 0;
    a.targetRoom = label;
    a.plannedLength = a.path.length;
    a.isManual = false;
    enterState(a, AgentState::GoTo, label);
    return true;
}

bool CrowdSimulator::commandEvacuate(int idx, const std::string& exitId, std::string* reason, NavPath* outPath)
{
    if (idx < 0 || idx >= static_cast<int>(m_agents.size())) { if (reason) *reason = "agente inexistente"; return false; }
    CrowdAgent& a = m_agents[idx];
    if (!a.isActive()) { if (reason) *reason = a.name + " ya fue evacuado"; return false; }
    NavPath p = exitId.empty() ? m_nav->findPathToNearestExit(a.position, true) : m_nav->findPathToExit(a.position, exitId);
    if (!p.found()) { if (reason) *reason = "no hay ruta transitable a " + (exitId.empty() ? std::string("ninguna salida") : exitId); return false; }
    if (outPath) *outPath = p;
    if (m_alarmTime < 0.0f) m_alarmTime = m_time;   // evacuación ordenada sin alarma general
    a.exitId = p.exitId;
    a.path = std::move(p);
    a.waypoint = 0;
    a.plannedLength = a.path.length;
    a.isManual = false;
    enterState(a, AgentState::Evacuate, a.exitId);
    return true;
}

bool CrowdSimulator::commandFollow(int idx, int leader, std::string* reason)
{
    if (idx == leader) { if (reason) *reason = "un integrante no puede seguirse a si mismo"; return false; }
    if (leader < 0 || leader >= static_cast<int>(m_agents.size()) || !m_agents[leader].isActive())
    {
        if (reason) *reason = "el integrante a seguir no esta disponible";
        return false;
    }
    CrowdAgent& a = m_agents[idx];
    if (!a.isActive()) { if (reason) *reason = a.name + " ya no esta en el edificio"; return false; }
    NavPath p = m_nav->findPathTo(a.position, m_agents[leader].position);
    if (!p.found()) { if (reason) *reason = "no hay ruta hasta " + m_agents[leader].name; return false; }
    a.followTarget = leader;
    a.path = std::move(p);
    a.waypoint = 0;
    a.replanTimer = 1.0f;
    a.isManual = false;
    enterState(a, AgentState::Follow, m_agents[leader].name);
    return true;
}

void CrowdSimulator::commandStop(int idx)
{
    if (idx < 0 || idx >= static_cast<int>(m_agents.size())) return;
    CrowdAgent& a = m_agents[idx];
    if (!a.isActive()) return;
    a.path = NavPath{};
    enterState(a, AgentState::Stopped);   // frena con aceleración acotada en los pasos siguientes
}

void CrowdSimulator::setManual(int idx, bool manual)
{
    if (idx < 0 || idx >= static_cast<int>(m_agents.size())) return;
    CrowdAgent& a = m_agents[idx];
    a.isManual = manual;
    if (manual) { a.path = NavPath{}; if (a.isActive()) enterState(a, AgentState::Stopped); }
    if (!manual && m_nav && m_nav->nearestNode(a.position, 3.0f, false) < 0)
    {
        // El usuario lo dejó entre carpetas o muebles (sin celdas de la malla a 3 m): vuelve al pasillo más cercano
        const int n = m_nav->nearestNode(a.position, 6.0f, false);
        if (n >= 0) a.position = a.prevPosition = m_nav->nodePosition(n);
    }
    // Al devolver el control al simulador: retoma la evacuación si hay alarma, o queda en reposo en su lugar
    if (!manual && a.state == AgentState::Stopped) enterState(a, m_alarm ? AgentState::Evacuate : AgentState::Idle);
}

void CrowdSimulator::setManualPosition(int idx, const glm::vec3& pos, float dt)
{
    if (idx < 0 || idx >= static_cast<int>(m_agents.size())) return;
    CrowdAgent& a = m_agents[idx];
    if (dt > 1e-5f) a.velocity = (pos - a.position) / dt;
    a.distanceTravelled += glm::distance(glm::vec2(pos.x, pos.z), glm::vec2(a.position.x, a.position.z));
    a.prevPosition = pos;
    a.position = pos;
    // Un integrante controlado que alcanza una salida durante la emergencia cuenta como evacuado
    if (m_alarm && a.isActive())
        for (const auto& e : m_nav->exits())
            if (e.isGroundExit && glm::distance(e.position, pos) < kExitReach)
            {
                a.exitId = e.id;
                a.evacuationTime = m_time - m_alarmTime;
                if (!a.isTeamMember) m_lastCivilExit = m_time;
                enterState(a, AgentState::Evacuated, e.id + " (control manual)");
            }
}

int CrowdSimulator::findAgentByKey(const std::string& key) const
{
    for (size_t i = 0; i < m_agents.size(); ++i)
        if (m_agents[i].memberKey == key) return static_cast<int>(i);
    return -1;
}

CrowdSimulator::Stats CrowdSimulator::stats() const
{
    Stats s;
    s.total = static_cast<int>(m_agents.size());
    float speedSum = 0.0f;
    int moving = 0;
    std::unordered_map<int64_t, int> bins;
    for (const auto& a : m_agents)
    {
        switch (a.state)
        {
        case AgentState::Evacuated: s.evacuated++; break;
        case AgentState::Incapacitated: s.incapacitated++; break;
        case AgentState::Wait: s.waiting++; break;
        case AgentState::Warn: s.warned++; break;
        case AgentState::Evacuate: case AgentState::Assist: s.evacuating++; break;
        default: s.idle++; break;
        }
        s.agentContacts += a.agentContacts;
        s.wallContacts += a.wallContacts;
        s.replans += a.replans;
        if (a.isActive())
        {
            const float v = glm::length(glm::vec2(a.velocity.x, a.velocity.z));
            if (isMovingState(a.state)) { speedSum += v; moving++; }
            bins[binKey(NavMesh::floorFromHeight(a.position.y), a.position.x, a.position.z)]++;
        }
    }
    s.agentContacts /= 2;
    s.meanSpeed = moving ? speedSum / static_cast<float>(moving) : 0.0f;
    for (const auto& kv : bins)
    {
        s.maxDensity = std::max(s.maxDensity, static_cast<float>(kv.second));
        if (kv.second > 2) s.congestedCells++;
    }
    return s;
}

std::string CrowdSimulator::describeAgent(int i) const
{
    if (i < 0 || i >= static_cast<int>(m_agents.size())) return "";
    const CrowdAgent& a = m_agents[i];
    std::ostringstream ss;
    ss << a.name << ": " << agentStateName(a.state) << ", " << m_nav->describeLocation(a.position);
    return ss.str();
}

std::vector<const NavPath*> CrowdSimulator::activePaths() const
{
    std::vector<const NavPath*> out;
    for (const auto& a : m_agents)
        if (a.isTeamMember && a.isActive() && a.path.found() && isMovingState(a.state)) out.push_back(&a.path);
    return out;
}

void CrowdSimulator::animateCrowd(float dt) const
{
    if (m_bodies) m_bodies->update(dt);
}

void CrowdSimulator::draw(const Shader& shader, bool includeTeam, bool shadow) const
{
    if (!m_capsule) m_capsule = std::make_unique<CapsuleMesh>();
    if (!m_bodiesTried)
    {
        m_bodiesTried = true;
        m_bodies = std::make_unique<CrowdRenderer>();
        if (!m_bodies->load()) m_bodies.reset();   // sin modelos: cápsulas
    }
    std::vector<int> visible;
    for (size_t i = 0; i < m_agents.size(); ++i)
    {
        const auto& a = m_agents[i];
        if (a.state == AgentState::Evacuated) continue;
        if (a.isTeamMember && !includeTeam) continue;
        visible.push_back(static_cast<int>(i));
    }
    if (m_bodies)
    {
        m_bodies->draw(shader, m_agents, visible, m_alpha, shadow);
        if (shadow) return;
    }
    shader.setBool("isSelected", false);
    shader.setBool("hasTexture", false);
    shader.setBool("hasSpecularMap", false);
    shader.setBool("hasNormalMap", false);
    shader.setBool("hasRoughnessMap", false);
    shader.setBool("u_HasAnimation", false);
    shader.setVec3("material.ambient", glm::vec3(0.35f));
    shader.setVec3("material.diffuse", glm::vec3(0.85f));
    shader.setVec3("material.specular", glm::vec3(0.2f));
    shader.setFloat("material.shininess", 16.0f);
    for (int i : visible)
    {
        const auto& a = m_agents[i];
        // Color de estado: con cuerpos humanoides, solo un disco a los pies en los estados de emergencia
        glm::vec3 c = a.color;
        bool marker = !m_bodies;
        switch (a.state)
        {
        case AgentState::Warn: c = glm::vec3(1.0f, 0.85f, 0.1f); marker = true; break;
        case AgentState::Evacuate: c = glm::vec3(0.2f, 0.9f, 0.35f); marker = true; break;
        case AgentState::Assist: c = glm::vec3(0.1f, 0.9f, 0.95f); marker = true; break;
        case AgentState::Wait: c = glm::vec3(1.0f, 0.5f, 0.05f); marker = true; break;
        case AgentState::Incapacitated: c = glm::vec3(0.9f, 0.08f, 0.08f); marker = true; break;
        default: break;
        }
        if (!marker) continue;
        shader.setVec3("tintColor", c);
        if (m_bodies)
        {
            const glm::vec3 p = a.renderPosition(m_alpha) + glm::vec3(0.0f, 0.02f, 0.0f);
            shader.setMat4("model", glm::scale(glm::translate(glm::mat4(1.0f), p), glm::vec3(1.5f, 0.012f, 1.5f)));
        }
        else
        {
            shader.setMat4("model", a.getModelMatrix(m_alpha));
        }
        m_capsule->draw();
    }
}

void CrowdSimulator::drawHazards(const Shader& shader) const
{
    if (!g_cube) g_cube = std::make_unique<CubeMesh>();
    shader.setBool("isSelected", false);
    shader.setBool("hasTexture", false);
    shader.setBool("u_HasAnimation", false);
    for (const auto& d : m_hazards.debris)
    {
        shader.setVec3("tintColor", glm::vec3(0.45f, 0.38f, 0.30f));
        glm::mat4 m = glm::translate(glm::mat4(1.0f), d.position + glm::vec3(0.0f, 0.35f, 0.0f));
        m = glm::rotate(m, d.position.x * 1.7f, glm::vec3(0, 1, 0));
        shader.setMat4("model", glm::scale(m, glm::vec3(d.radius * 1.6f, 0.7f, d.radius * 1.3f)));
        g_cube->draw();
    }
    for (const auto& o : m_hazards.obstacles)
    {
        shader.setVec3("tintColor", glm::vec3(0.95f, 0.75f, 0.10f));
        glm::mat4 m = glm::translate(glm::mat4(1.0f), o.position + glm::vec3(0.0f, 0.5f, 0.0f));
        shader.setMat4("model", glm::scale(m, glm::vec3(o.radius * 1.6f, 1.0f, o.radius * 1.6f)));
        g_cube->draw();
    }
    // El cubo visible y el bloqueo de navegación comparten la misma huella.
    for (const auto& o : m_placed)
    {
        shader.setVec3("tintColor", glm::vec3(1.0f, 0.39f, 0.05f));
        glm::mat4 m = glm::translate(glm::mat4(1.0f), o.position + glm::vec3(0.0f, o.radius, 0.0f));
        shader.setMat4("model", glm::scale(m, glm::vec3(o.radius * 2.0f)));
        g_cube->draw();
    }
}

void CrowdSimulator::releaseGL()
{
    g_cube.reset();
    m_capsule.reset();
    m_bodies.reset();
    m_bodiesTried = false;
}

float CrowdSimulator::civilRemaining()
{
    if (m_civilRestTime == m_time) return m_civilRest;
    m_civilRestTime = m_time;
    m_civilRest = 0.0f;
    // Válvula: si en 30 s no salió ningún ocupante, los que quedan están atascados o encerrados y no se los espera
    if (m_time - std::max(m_alarmTime, m_lastCivilExit) > 30.0f && m_time - m_alarmTime > 60.0f) return m_civilRest;
    for (const auto& o : m_agents)
    {
        if (o.isTeamMember || !o.isActive()) continue;
        if (o.state == AgentState::Evacuate || o.state == AgentState::Assist)
            m_civilRest = std::max(m_civilRest, remainingPathLength(o));
        else
            m_civilRest = std::max(m_civilRest, 1e3f);   // aún sin salir (aviso, espera de ruta, orden)
    }
    return m_civilRest;
}

float CrowdSimulator::remainingPathLength(const CrowdAgent& a) const
{
    const auto& w = a.path.waypoints;
    if (!a.path.found() || a.waypoint >= w.size()) return 0.0f;
    float d = glm::distance(a.position, w[a.waypoint]);
    for (size_t k = a.waypoint + 1; k < w.size(); ++k) d += glm::distance(w[k - 1], w[k]);
    return d;
}
