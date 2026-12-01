#include "CommandExecutor.h"
#include "../sim/CrowdSimulator.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <sstream>

using json = nlohmann::json;

std::string formatMeters(float m)
{
    const int v = static_cast<int>(std::lround(m));
    return std::to_string(v) + (v == 1 ? " metro" : " metros");
}

std::string formatSeconds(float s)
{
    const int v = static_cast<int>(std::lround(s));
    if (v < 60) return std::to_string(v) + (v == 1 ? " segundo" : " segundos");
    const int mm = v / 60, ss = v % 60;
    return std::to_string(mm) + (mm == 1 ? " minuto" : " minutos") + (ss ? " y " + std::to_string(ss) + " segundos" : "");
}

namespace
{
    ExecResult reject(const std::string& code, const std::string& msg, json facts = json::object())
    {
        return { false, code, msg, std::move(facts) };
    }

    std::string joinNames(const std::vector<std::string>& v)
    {
        std::string s;
        for (size_t i = 0; i < v.size(); ++i) s += (i ? (i + 1 == v.size() ? " y " : ", ") : "") + v[i];
        return s;
    }

    std::string firstName(const std::string& full)
    {
        const auto sp = full.find(' ');
        return sp == std::string::npos ? full : full.substr(0, sp);
    }
}

CommandExecutor::CommandExecutor(NavMesh& nav, CrowdSimulator& sim, const VoiceContext& ctx, LightingControl& lights, InspectRequest& inspect)
    : m_nav(nav), m_sim(sim), m_ctx(ctx), m_lights(lights), m_inspect(inspect)
{
}

void CommandExecutor::onScenarioReset() { m_blocks.clear(); }

std::vector<std::string> CommandExecutor::userBlocks() const
{
    std::vector<std::string> out;
    for (const auto& b : m_blocks) out.push_back(m_ctx.displayName(b.kind, b.id));
    return out;
}

std::vector<int> CommandExecutor::resolveAgents(const std::vector<std::string>& keys) const
{
    std::vector<int> out;
    for (const auto& k : keys)
    {
        if (k == "todos")
        {
            for (size_t i = 0; i < m_sim.agents().size(); ++i)
                if (m_sim.agents()[i].isTeamMember) out.push_back(static_cast<int>(i));
            continue;
        }
        const int i = agentIndex(k);
        if (i >= 0) out.push_back(i);
    }
    return out;
}

bool CommandExecutor::resolvePosition(TargetKind k, const std::string& id, int floorHint, const glm::vec3& from, glm::vec3& out, std::string& label) const
{
    label = m_ctx.displayName(k, id);
    switch (k)
    {
    case TargetKind::Room:
        if (const NavRoom* r = m_nav.findRoom(id)) { out = r->position; return true; }
        return false;
    case TargetKind::Exit:
        if (const NavExit* e = m_nav.findExit(id)) { out = e->position; return true; }
        return false;
    case TargetKind::Agent:
    {
        const int i = agentIndex(id);
        if (i < 0) return false;
        out = m_sim.agents()[i].position;
        label = agentLabel(i);
        return true;
    }
    case TargetKind::Floor:
    {
        // Punto de referencia del piso: hall central (x≈43) sobre la celda transitable más cercana
        const int f = std::atoi(id.c_str());
        if (f < 1 || f > 3) return false;
        const int n = m_nav.nearestNode(glm::vec3(43.0f, NavMesh::floorElevation(f), -11.0f), 6.0f, false);
        if (n < 0) return false;
        out = m_nav.nodePosition(n);
        label = "piso " + id;
        return true;
    }
    case TargetKind::Stair:
    {
        // Pie/cabeza de la escalera en el piso del agente: nodo de escalera más cercano en ese nivel
        const int f = floorHint > 0 ? floorHint : NavMesh::floorFromHeight(from.y);
        if (id == "@generica")
        {
            float best = 1e9f;
            for (const char* stair : { "ESCALERA_PRINCIPAL", "ESCALERA_POSTERIOR" })
            {
                glm::vec3 candidate;
                std::string candidateLabel;
                if (!resolvePosition(TargetKind::Stair, stair, f, from, candidate, candidateLabel)) continue;
                const auto path = m_nav.findPathTo(from, candidate);
                if (path.found() && path.length < best)
                {
                    best = path.length;
                    out = candidate;
                    label = candidateLabel;
                }
            }
            return best < 1e8f;
        }
        label = id == "ESCALERA_PRINCIPAL" ? "la escalera principal" : "la escalera posterior";
        const bool principal = id == "ESCALERA_PRINCIPAL";
        float best = 1e9f;
        for (size_t i = 0; i < m_nav.nodeCount(); ++i)
        {
            const int n = static_cast<int>(i);
            if (m_nav.nodeKind(n) == NavNodeKind::Floor || m_nav.isBlocked(n)) continue;
            const auto& p = m_nav.nodePosition(n);
            if (std::abs(p.y - NavMesh::floorElevation(f)) > 0.08f ||
                (principal ? p.x >= 10.0f : p.x <= 70.0f)) continue;
            const auto route = m_nav.findPathTo(from, p);
            if (route.found() && route.length < best) { best = route.length; out = p; }
        }
        return best < 1e8f;
    }
    case TargetKind::Hazard:
        if (!m_sim.hazards().fireActive) return false;
        out = m_sim.hazards().fireOrigin;
        return true;
    default:
        return false;
    }
}

float CommandExecutor::maxSmokeAlong(const NavPath& p) const
{
    float m = 0.0f;
    for (size_t i = 0; i < p.nodes.size(); i += 4) m = std::max(m, m_sim.hazards().smokeAt(m_nav.nodePosition(p.nodes[i])));
    return m;
}

float CommandExecutor::maxDensityAlong(const NavPath& p) const
{
    float m = 0.0f;
    for (int n : p.nodes) m = std::max(m, m_nav.densityCost(n));
    return m;
}

int CommandExecutor::stairsUsed(const NavPath& p) const
{
    int changes = 0;
    for (size_t i = 1; i < p.nodes.size(); ++i)
        if (m_nav.nodeFloor(p.nodes[i]) != m_nav.nodeFloor(p.nodes[i - 1])) changes++;
    return changes;
}

int CommandExecutor::countReplans()
{
    int n = 0;
    for (const auto& a : m_sim.agents())
    {
        if (!a.isActive() || !a.path.found()) continue;
        for (int node : a.path.nodes)
            if (m_nav.isBlocked(node)) { n++; break; }
    }
    return n;
}

void CommandExecutor::rebuildObstacleBlocks()
{
    m_nav.clearBlocks(BLOCK_OBSTACLE);
    const auto& p = m_sim.params();
    if (p.type == ScenarioType::Congestion && !p.closedExit.empty())
        if (const NavExit* e = m_nav.findExit(p.closedExit)) m_nav.blockSphere(e->position, 2.0f, BLOCK_OBSTACLE);
    for (const auto& b : m_blocks)
        if (b.kind == TargetKind::Exit)
            if (const NavExit* e = m_nav.findExit(b.id)) m_nav.blockSphere(e->position, 2.0f, BLOCK_OBSTACLE);
    for (const auto& o : m_sim.placedObstacles()) m_nav.blockSphere(o.position, o.radius, BLOCK_OBSTACLE, 1.0f);
}

ExecResult CommandExecutor::execute(const Command& cmdIn, const std::string& activeAgent)
{
    Command c = cmdIn;
    if (m_dynCacheTime != m_sim.simTime()) { m_dynCache.clear(); m_dynCacheTime = m_sim.simTime(); }
    std::string dynErr;
    if (!resolveDynamic(c, activeAgent, dynErr)) return reject("coordenadas", dynErr);
    if (c.intent == Intent::ConsultarEstado)
    {
        if (c.query == "sin_ruta") return trappedReport();
        if (c.query == "riesgo") return riskReport();
        if (c.query == "visibilidad") return visibilityReport(activeAgent);
    }
    switch (c.intent)
    {
    case Intent::SimularEmergencia: return simulateEmergency(c, activeAgent);
    case Intent::Cancelar: return cancelPrevious(c);
    case Intent::Moverse: return moveAgents(c);
    case Intent::Detenerse: return stopAgents(c);
    case Intent::Seguir: return followAgent(c);
    case Intent::Inspeccionar: return inspect(c, activeAgent);
    case Intent::Localizar: return locate(c);
    case Intent::Evacuar: return evacuate(c);
    case Intent::BloquearRuta: return blockRoute(c);
    case Intent::ActivarLuces: return lights(c);
    case Intent::ConsultarEstado: return status(c);
    case Intent::CompararRutas: return compare(c, activeAgent);
    default: return reject("esquema", "Orden no ejecutable.");
    }
}

ExecResult CommandExecutor::moveAgents(const Command& c)
{
    if (c.targetKind == TargetKind::Hazard)
        return reject("peligro", "Orden rechazada: no se envia a nadie hacia el incendio o una zona de escombros.");
    const auto idx = resolveAgents(c.agents);
    if (idx.empty()) return reject("catalogo", "No encontre a los integrantes indicados.");

    json facts = json::array();
    std::vector<std::string> parts, failures;
    for (int i : idx)
    {
        const CrowdAgent& a = m_sim.agents()[i];
        glm::vec3 goal;
        std::string label;
        if (!resolvePosition(c.targetKind, c.target, c.floor, a.position, goal, label))
            return reject("coordenadas", "No pude ubicar " + m_ctx.displayName(c.targetKind, c.target) + " en el modelo.");
        const int goalNode = m_nav.nearestNode(goal, 3.0f, true);
        if (goalNode >= 0 && m_nav.isBlocked(goalNode))
        {
            const uint8_t r = m_nav.blockReason(goalNode);
            return reject("peligro", "Orden rechazada: " + label + (r & BLOCK_FIRE ? " esta en la zona del incendio." :
                                     r & BLOCK_DEBRIS ? " esta bloqueado por escombros." : " esta bloqueado."));
        }
        if (c.targetKind == TargetKind::Agent && m_sim.findAgentByKey(c.target) == i)
            return reject("precondicion", firstName(a.name) + " no puede ir hacia si mismo.");
        NavPath path;
        std::string reason;
        if (!m_sim.commandGoTo(i, goal, label, &reason, &path))
        {
            failures.push_back(firstName(a.name) + ": " + reason);
            continue;
        }
        const float smoke = maxSmokeAlong(path);
        if (smoke > 0.7f && m_sim.alarmActive())
        {
            m_sim.commandStop(i);
            return reject("peligro", "Orden rechazada: la unica ruta de " + firstName(a.name) + " hacia " + label +
                                         " atraviesa humo denso (" + std::to_string(static_cast<int>(smoke * 100)) + "%).");
        }
        const float eta = path.length / std::max(0.3f, a.desiredSpeed);
        parts.push_back(firstName(a.name) + " va hacia " + label + ": " + formatMeters(path.length) + ", aproximadamente " + formatSeconds(eta));
        if (!a.memberKey.empty()) m_lastOrder[a.memberKey] = "ir a " + label;
        facts.push_back({ { "agente", a.name }, { "destino", label }, { "distancia_m", path.length },
                          { "eta_s", eta }, { "cambios_de_piso", stairsUsed(path) }, { "humo_max", smoke } });
    }
    if (parts.empty()) return reject("ruta", "No hay ruta: " + joinNames(failures) + ".", facts);
    std::string resp = joinNames(parts) + ".";
    if (!failures.empty()) resp += " Sin ruta: " + joinNames(failures) + ".";
    return { true, "ok", resp, facts };
}

ExecResult CommandExecutor::stopAgents(const Command& c)
{
    const auto idx = resolveAgents(c.agents);
    if (idx.empty()) return reject("catalogo", "No encontre a los integrantes indicados.");
    std::vector<std::string> names;
    json facts = json::array();
    for (int i : idx)
    {
        const CrowdAgent& a = m_sim.agents()[i];
        if (!a.isActive()) continue;
        m_sim.commandStop(i);
        names.push_back(firstName(a.name));
        facts.push_back({ { "agente", a.name }, { "ubicacion", m_nav.describeLocation(a.position) } });
    }
    if (names.empty()) return reject("precondicion", "Los integrantes indicados ya no estan en el edificio.");
    std::string where = idx.size() == 1 ? " en " + m_nav.describeLocation(m_sim.agents()[idx[0]].position) : "";
    std::string resp = joinNames(names) + (names.size() == 1 ? " se detiene" : " se detienen") + where + ".";
    if (m_sim.alarmActive()) resp += " Atencion: la alarma sigue activa.";
    return { true, "ok", resp, facts };
}

ExecResult CommandExecutor::followAgent(const Command& c)
{
    const int leader = agentIndex(c.target);
    if (leader < 0) return reject("catalogo", "No encontre a la persona a seguir.");
    const auto idx = resolveAgents(c.agents);
    std::vector<std::string> names;
    json facts = json::array();
    for (int i : idx)
    {
        if (i == leader) continue;
        std::string reason;
        if (!m_sim.commandFollow(i, leader, &reason)) return reject("ruta", "No es posible: " + reason + ".");
        const float d = m_sim.agents()[i].path.length;
        names.push_back(firstName(m_sim.agents()[i].name));
        facts.push_back({ { "agente", m_sim.agents()[i].name }, { "lider", m_sim.agents()[leader].name }, { "distancia_m", d } });
        if (!m_sim.agents()[i].memberKey.empty()) m_lastOrder[m_sim.agents()[i].memberKey] = "acompanar a " + agentLabel(leader);
    }
    if (names.empty()) return reject("precondicion", "Un integrante no puede seguirse a si mismo.");
    const float d = facts.empty() ? 0.0f : facts[0]["distancia_m"].get<float>();
    std::string resp = joinNames(names) + (names.size() == 1 ? " acompana a " : " acompanan a ") + agentLabel(leader) +
                       " (" + m_nav.describeLocation(m_sim.agents()[leader].position) + "), a " + formatMeters(d) + " por la ruta.";
    if (auto it = m_dynCache.find("@mas_alejado"); it != m_dynCache.end() && it->second == c.target)
    {
        const auto field = m_nav.exitDistanceField(true);
        const int n = m_nav.nearestNode(m_sim.agents()[leader].position, 3.0f, true);
        if (n >= 0 && std::isfinite(field[n]))
            resp += " Es la persona mas alejada de una salida: " + formatMeters(field[n]) + " hasta la mas cercana.";
    }
    return { true, "ok", resp, facts };
}

ExecResult CommandExecutor::inspect(const Command& c, const std::string& activeAgent)
{
    TargetKind k = c.targetKind;
    std::string id = c.target;
    if (id.empty() && !c.agents.empty()) { k = TargetKind::Agent; id = c.agents.front(); }
    glm::vec3 pos;
    std::string label;
    const glm::vec3 from = m_sim.findAgentByKey(activeAgent) >= 0 ? m_sim.agents()[m_sim.findAgentByKey(activeAgent)].position : glm::vec3(43, 0, -11);
    if (!resolvePosition(k, id, c.floor, from, pos, label))
        return reject("coordenadas", "No pude ubicar " + m_ctx.displayName(k, id) + " en el modelo.");

    json facts = { { "objetivo", label }, { "posicion", { pos.x, pos.y, pos.z } } };
    std::ostringstream ss;
    ss << "Camara de inspeccion sobre " << label << ".";
    if (k == TargetKind::Room)
    {
        const NavRoom* r = m_nav.findRoom(id);
        int people = 0;
        for (const auto& a : m_sim.agents())
            if (a.isActive() && r && m_nav.roomAt(a.position) == r) people++;
        const float smoke = m_sim.hazards().smokeAt(pos);
        const bool locked = m_nav.isDoorLocked("DOOR_" + id);
        ss << " Hay " << people << (people == 1 ? " persona" : " personas") << " dentro";
        if (smoke > 0.05f) ss << ", humo al " << static_cast<int>(smoke * 100) << " por ciento";
        if (locked) ss << ", acceso bloqueado";
        ss << ".";
        facts["personas"] = people;
        facts["humo"] = smoke;
        facts["acceso_bloqueado"] = locked;
    }
    else if (k == TargetKind::Agent)
    {
        const int i = m_sim.findAgentByKey(id);
        ss << " " << m_sim.describeAgent(i) << ".";
        m_inspect.agentIndex = i;
    }
    else if (k == TargetKind::Exit)
    {
        const int node = m_nav.findExit(id) ? m_nav.findExit(id)->nodeId : -1;
        const bool blocked = node >= 0 && m_nav.isBlocked(node);
        int evacuated = 0;
        for (const auto& a : m_sim.agents()) if (a.state == AgentState::Evacuated && a.exitId == id) evacuated++;
        ss << (blocked ? " Esta bloqueada." : " Esta habilitada.") << " Evacuados por ella: " << evacuated << ".";
        facts["bloqueada"] = blocked;
        facts["evacuados"] = evacuated;
    }
    m_inspect.pending = true;
    m_inspect.target = pos;
    m_inspect.label = label;
    m_inspect.radius = k == TargetKind::Agent ? 4.0f : 9.0f;
    if (k != TargetKind::Agent) m_inspect.agentIndex = -1;
    return { true, "ok", ss.str(), facts };
}

ExecResult CommandExecutor::locate(const Command& c)
{
    std::vector<std::string> targets = c.agents;
    if (c.targetKind == TargetKind::Agent && !c.target.empty()) targets.insert(targets.begin(), c.target);
    json facts = json::array();
    std::vector<std::string> parts;
    if (!targets.empty())
    {
        for (int i : resolveAgents(targets))
        {
            const CrowdAgent& a = m_sim.agents()[i];
            std::string s = firstName(a.name);
            if (a.state == AgentState::Evacuated) s += " ya salio por " + m_ctx.displayName(TargetKind::Exit, a.exitId);
            else s += " esta en " + m_nav.describeLocation(a.position) + ", " + agentStateName(a.state);
            parts.push_back(s);
            facts.push_back({ { "agente", a.name }, { "estado", agentStateName(a.state) },
                              { "ubicacion", m_nav.describeLocation(a.position) },
                              { "posicion", { a.position.x, a.position.y, a.position.z } } });
        }
        if (parts.empty()) return reject("catalogo", "No encontre a ese integrante.");
        return { true, "ok", joinNames(parts) + ".", facts };
    }
    glm::vec3 pos;
    std::string label;
    if (!resolvePosition(c.targetKind, c.target, c.floor, glm::vec3(0.0f), pos, label))
        return reject("coordenadas", "No pude ubicar ese lugar en el modelo.");
    std::string where = label;
    if (c.targetKind == TargetKind::Room) where += " esta en el piso " + std::to_string(NavMesh::floorFromHeight(pos.y));
    else where += " esta en el piso " + std::to_string(NavMesh::floorFromHeight(pos.y));
    return { true, "ok", where + ".", { { "objetivo", label }, { "posicion", { pos.x, pos.y, pos.z } } } };
}

ExecResult CommandExecutor::evacuate(const Command& c)
{
    if (!c.target.empty())
    {
        const NavExit* e = m_nav.findExit(c.target);
        if (!e) return reject("catalogo", "Esa salida no existe.");
        if (!e->isGroundExit)
            return reject("peligro", "Orden rechazada: el puente del piso 2 no es una ruta relevada hasta el suelo. Use una salida del piso 1.");
        if (m_nav.isBlocked(e->nodeId)) return reject("ruta", e->name + " esta bloqueada.");
    }
    const bool everyone = c.agents.size() == 1 && c.agents[0] == "todos";
    json facts;
    if (everyone && c.target.empty())
    {
        const bool wasActive = m_sim.alarmActive();
        if (!wasActive) m_sim.triggerAlarm();
        // Los integrantes en órdenes manuales también pasan a evacuar
        for (size_t i = 0; i < m_sim.agents().size(); ++i)
        {
            const auto& a = m_sim.agents()[i];
            if (a.isTeamMember && a.isActive() && a.state != AgentState::Evacuate && !a.isManual)
                m_sim.commandEvacuate(static_cast<int>(i), "", nullptr);
        }
        const auto s = m_sim.stats();
        facts = { { "personas_en_edificio", s.total - s.evacuated - s.incapacitated }, { "alarma_previa", wasActive } };
        std::ostringstream ss;
        ss << (wasActive ? "La evacuacion ya estaba en curso: " : "Evacuacion general iniciada: ")
           << (s.total - s.evacuated - s.incapacitated) << " personas en el edificio, " << s.evacuated << " ya evacuadas.";
        return { true, "ok", ss.str(), facts };
    }
    std::vector<std::string> parts, fails;
    facts = json::array();
    for (int i : resolveAgents(c.agents))
    {
        NavPath p;
        std::string reason;
        const CrowdAgent& a = m_sim.agents()[i];
        if (!m_sim.commandEvacuate(i, c.target, &reason, &p)) { fails.push_back(firstName(a.name) + ": " + reason); continue; }
        parts.push_back(firstName(a.name) + " por " + m_ctx.displayName(TargetKind::Exit, p.exitId) + ", " + formatMeters(p.length));
        facts.push_back({ { "agente", a.name }, { "salida", p.exitId }, { "distancia_m", p.length } });
    }
    if (parts.empty()) return reject("ruta", "No hay ruta de evacuacion: " + joinNames(fails) + ".", facts);
    return { true, "ok", "Evacuando: " + joinNames(parts) + "." + (fails.empty() ? "" : " Sin ruta: " + joinNames(fails) + "."), facts };
}

ExecResult CommandExecutor::blockRoute(const Command& c)
{
    const std::string label = m_ctx.displayName(c.targetKind, c.target);
    const NavRoom* probe = m_nav.findRoom("P3_LAB_C");
    json facts = { { "objetivo", label }, { "bloquear", c.enable } };

    if (c.targetKind == TargetKind::Stair)
    {
        const int stair = c.target == "ESCALERA_PRINCIPAL" ? 0 : 1;
        if (!c.enable && m_sim.scenarioBlockedStair() == stair)
            return reject("precondicion", "No se puede habilitar: " + label + " esta obstruida por escombros del sismo.");
        if (c.enable == m_nav.isStairBlocked(stair))
            return { true, "ok", label + (c.enable ? " ya estaba bloqueada." : " ya estaba habilitada."), facts };
        m_nav.setStairBlocked(stair, c.enable);
        if (c.enable && probe && !m_nav.findPathToNearestExit(probe->position, true).found())
        {
            m_nav.setStairBlocked(stair, false);
            return reject("peligro", "Orden rechazada: bloquear " + label + " dejaria a los pisos 2 y 3 sin salida.");
        }
    }
    else if (c.targetKind == TargetKind::Exit)
    {
        auto it = std::find_if(m_blocks.begin(), m_blocks.end(), [&](const UserBlock& b) { return b.kind == c.targetKind && b.id == c.target; });
        if (c.enable && it == m_blocks.end()) m_blocks.push_back({ c.targetKind, c.target });
        if (!c.enable && it != m_blocks.end()) m_blocks.erase(it);
        rebuildObstacleBlocks();
        if (c.enable && probe && !m_nav.findPathToNearestExit(probe->position, true).found())
        {
            m_blocks.erase(std::remove_if(m_blocks.begin(), m_blocks.end(), [&](const UserBlock& b) { return b.id == c.target; }), m_blocks.end());
            rebuildObstacleBlocks();
            return reject("peligro", "Orden rechazada: bloquear " + label + " dejaria el edificio sin ninguna salida.");
        }
    }
    else if (c.targetKind == TargetKind::Room)
    {
        const std::string portal = "DOOR_" + c.target;
        int inside = 0;
        const NavRoom* r = m_nav.findRoom(c.target);
        for (const auto& a : m_sim.agents())
            if (a.isActive() && r && m_nav.roomAt(a.position) == r) inside++;
        if (c.enable && inside > 0)
            return reject("peligro", "Orden rechazada: hay " + std::to_string(inside) + (inside == 1 ? " persona" : " personas") +
                                         " dentro de " + label + "; bloquear su acceso las dejaria atrapadas.");
        m_nav.setDoorLocked(portal, c.enable);
        if (onDoorLock) onDoorLock(portal, c.enable);
        facts["puerta"] = portal;
    }
    else if (c.targetKind == TargetKind::Hazard)
    {
        return reject("esquema", "La zona del incendio ya se excluye automaticamente de todas las rutas.");
    }
    else
    {
        return reject("esquema", "Solo se pueden bloquear escaleras, salidas o accesos a ambientes.");
    }

    const int affected = countReplans();
    facts["rutas_afectadas"] = affected;
    std::ostringstream ss;
    ss << label << (c.enable ? " bloqueada." : " habilitada.");
    if (c.enable) ss << " " << affected << (affected == 1 ? " persona replanifica su ruta." : " personas replanifican su ruta.");
    if (probe)
    {
        const NavPath p = m_nav.findPathToNearestExit(probe->position, true);
        if (p.found())
        {
            ss << " Desde el laboratorio C la salida mas cercana queda a " << formatMeters(p.length) << ".";
            facts["ruta_referencia_m"] = p.length;
        }
    }
    return { true, "ok", ss.str(), facts };
}

ExecResult CommandExecutor::lights(const Command& c)
{
    const std::string kind = c.lights.empty() ? "normal" : c.lights;
    json facts = { { "luces", kind }, { "encender", c.enable } };
    if (kind == "emergencia")
    {
        if (!c.enable && m_sim.alarmActive())
            return reject("peligro", "Orden rechazada: no se apagan las luces de emergencia durante una evacuacion.");
        m_lights.emergencyLights = c.enable;
        return { true, "ok", c.enable ? "Luces de emergencia encendidas." : "Luces de emergencia apagadas.", facts };
    }
    if (kind == "linterna")
    {
        m_lights.flashlight = c.enable;
        return { true, "ok", c.enable ? "Linterna encendida." : "Linterna apagada.", facts };
    }
    if (c.enable && m_sim.hazards().powerOut)
        return reject("precondicion", "No hay energia electrica por el sismo: solo funcionan las luces de emergencia.", facts);
    m_lights.blackout = !c.enable;
    if (!c.enable && m_sim.alarmActive() && !m_lights.emergencyLights)
    {
        m_lights.emergencyLights = true;
        return { true, "ok", "Iluminacion normal apagada; se encendieron las luces de emergencia por la evacuacion en curso.", facts };
    }
    return { true, "ok", c.enable ? "Iluminacion normal encendida." : "Iluminacion normal apagada.", facts };
}

ExecResult CommandExecutor::status(const Command& c)
{
    if (!c.agents.empty() && !(c.agents.size() == 1 && c.agents[0] == "todos"))
    {
        Command loc = c;
        return locate(loc);
    }
    const auto s = m_sim.stats();
    const float t = m_sim.alarmActive() ? m_sim.simTime() - m_sim.alarmTime() : 0.0f;
    json facts = { { "escenario", scenarioId(m_sim.params().type) }, { "alarma", m_sim.alarmActive() }, { "t_desde_alarma_s", t },
                   { "total", s.total }, { "evacuados", s.evacuated }, { "evacuando", s.evacuating }, { "esperando", s.waiting },
                   { "incapacitados", s.incapacitated }, { "densidad_max", s.maxDensity }, { "bloqueos", userBlocks() } };
    std::ostringstream ss;
    if (!m_sim.alarmActive())
    {
        ss << "Sin emergencia activa. Hay " << s.total << " personas en el edificio";
    }
    else
    {
        ss << scenarioLabel(m_sim.params().type) << ", " << formatSeconds(t) << " desde la alarma. Evacuados " << s.evacuated
           << " de " << s.total << "; " << s.evacuating << " en camino";
        if (s.warned) ss << ", " << s.warned << " reaccionando";
        if (s.waiting) ss << ", " << s.waiting << " sin ruta esperando";
        if (s.incapacitated) ss << ", " << s.incapacitated << " incapacitados";
        if (s.maxDensity >= 3.0f) ss << ". Congestion de hasta " << static_cast<int>(s.maxDensity) << " personas por metro cuadrado";
    }
    if (m_nav.isStairBlocked(0)) ss << ". Escalera principal bloqueada";
    if (m_nav.isStairBlocked(1)) ss << ". Escalera posterior bloqueada";
    ss << ".";
    return { true, "ok", ss.str(), facts };
}

ExecResult CommandExecutor::compare(const Command& c, const std::string& activeAgent)
{
    std::string who = activeAgent;
    if (!c.agents.empty() && c.agents[0] != "todos") who = c.agents[0];
    int ai = m_sim.findAgentByKey(who);
    if (c.originKind == TargetKind::Agent && !c.origin.empty()) ai = agentIndex(c.origin);   // desde la persona acompañada
    if (ai < 0) return reject("incompleta", "¿Desde la posicion de que integrante comparo las rutas?");
    CrowdAgent a = m_sim.agents()[ai];   // copia: el origen puede ser el destino de la orden anterior
    std::string originLabel;
    if (c.originKind != TargetKind::None && c.originKind != TargetKind::Agent && !c.origin.empty())
    {
        glm::vec3 o;
        if (!resolvePosition(c.originKind, c.origin, c.floor, a.position, o, originLabel))
            return reject("coordenadas", "No pude ubicar el punto de partida de la comparacion.");
        a.position = o;
    }

    // "verifica si la salida esta bloqueada": la salida a nivel de suelo geométricamente más cercana al origen
    std::string verifyText;
    json verifyFacts;
    if (c.query == "verificar_salida")
    {
        const NavExit* nearest = nullptr;
        if (c.targetKind == TargetKind::Exit) nearest = m_nav.findExit(c.target);
        float best = 1e9f;
        if (!nearest)
            for (const auto& e : m_nav.exits())
            {
                if (!e.isGroundExit) continue;
                const float d = glm::distance(glm::vec2(e.position.x, e.position.z), glm::vec2(a.position.x, a.position.z)) +
                                std::abs(e.position.y - a.position.y) * 3.0f;
                if (d < best) { best = d; nearest = &e; }
            }
        if (nearest)
        {
            const bool blocked = nearest->nodeId >= 0 && m_nav.isBlocked(nearest->nodeId);
            const bool reachable = m_nav.findPathToExit(a.position, nearest->id).found();
            std::string why;
            if (blocked)
            {
                const uint8_t r = m_nav.blockReason(nearest->nodeId);
                why = r & BLOCK_FIRE ? " por el incendio" : r & BLOCK_DEBRIS ? " por escombros" : " por un obstaculo";
            }
            verifyText = nearest->name + (blocked ? " esta bloqueada" + why : reachable ? " esta libre" : " esta libre, pero no hay ruta hasta ella") + ". ";
            verifyFacts = { { "salida", nearest->id }, { "bloqueada", blocked }, { "alcanzable", reachable } };
        }
    }

    struct Option { std::string label; NavPath path; };
    std::vector<Option> opts;
    auto addTarget = [&](TargetKind k, const std::string& id) {
        NavPath p;
        if (k == TargetKind::Exit) p = m_nav.findPathToExit(a.position, id);
        else if (k == TargetKind::Room) p = m_nav.findPathToRoom(a.position, id);
        else if (k == TargetKind::Stair)
        {
            glm::vec3 pos; std::string l;
            if (resolvePosition(k, id, 0, a.position, pos, l)) p = m_nav.findPathTo(a.position, pos);
        }
        opts.push_back({ m_ctx.displayName(k, id), p });
    };
    if (!c.target.empty()) addTarget(c.targetKind, c.target);
    if (!c.targetB.empty()) addTarget(c.targetKindB, c.targetB);
    if (opts.size() < 2)
    {
        // Completa con las salidas a nivel de suelo
        for (const auto& e : m_nav.exits())
        {
            if (!e.isGroundExit || (!opts.empty() && opts[0].label == e.name)) continue;
            addTarget(TargetKind::Exit, e.id);
        }
        std::sort(opts.begin() + (c.target.empty() ? 0 : 1), opts.end(), [](const Option& x, const Option& y) {
            if (x.path.found() != y.path.found()) return x.path.found();
            return x.path.cost < y.path.cost;
        });
        opts.resize(std::min<size_t>(opts.size(), 2));
    }
    if (opts.size() < 2) return reject("ruta", "No hay dos rutas comparables desde la posicion de " + firstName(a.name) + ".");

    json facts = json::array();
    std::ostringstream ss;
    ss << verifyText;
    ss << "Desde " << (originLabel.empty() ? (ai != m_sim.findAgentByKey(who) ? agentLabel(ai) + ", en " : std::string()) +
                                             m_nav.describeLocation(a.position) : originLabel) << ": ";
    for (size_t i = 0; i < opts.size(); ++i)
    {
        const auto& o = opts[i];
        if (i) ss << "; ";
        if (!o.path.found())
        {
            ss << o.label << " sin ruta disponible";
            facts.push_back({ { "destino", o.label }, { "disponible", false } });
            continue;
        }
        const float eta = o.path.length / std::max(0.3f, a.desiredSpeed);
        const float smoke = maxSmokeAlong(o.path);
        ss << o.label << " " << formatMeters(o.path.length) << ", aproximadamente " << formatSeconds(eta);
        if (smoke > 0.05f) ss << ", humo maximo " << static_cast<int>(smoke * 100) << "%";
        const float dens = maxDensityAlong(o.path);
        if (dens > 0.5f) ss << ", con congestion";
        facts.push_back({ { "destino", o.label }, { "disponible", true }, { "distancia_m", o.path.length },
                          { "eta_s", eta }, { "costo_astar", o.path.cost }, { "humo_max", smoke }, { "congestion", dens },
                          { "cambios_de_piso", stairsUsed(o.path) } });
    }
    const bool f0 = opts[0].path.found(), f1 = opts[1].path.found();
    if (f0 || f1)
    {
        const size_t best = (f0 && (!f1 || opts[0].path.cost <= opts[1].path.cost)) ? 0 : 1;
        const size_t other = 1 - best;
        ss << ". Recomiendo " << opts[best].label;
        if (opts[other].path.found())
        {
            const float diff = opts[other].path.length - opts[best].path.length;
            if (diff > 0.5f) ss << ", " << formatMeters(diff) << " mas corta";
            else if (opts[best].path.cost < opts[other].path.cost) ss << ", con menos humo o congestion";
        }
        if (c.query == "explicar")
        {
            // Justificación con los términos reales del costo A* (distancia × escaleras × (1 + humo + congestión))
            const NavPath& bp = opts[best].path;
            const float smoke = maxSmokeAlong(bp), dens = maxDensityAlong(bp);
            ss << ". Motivo: el planificador A* minimiza distancia por factor de escaleras (" << m_nav.stairCostFactor
               << ") por recargo de humo y congestion; esta ruta tiene costo " << static_cast<int>(std::lround(bp.cost));
            if (opts[other].path.found()) ss << " frente a " << static_cast<int>(std::lround(opts[other].path.cost)) << " de la otra";
            else ss << " y la otra no tiene ruta";
            const int st = stairsUsed(bp);
            ss << ", " << (st == 0 ? "no usa escaleras" : st == 1 ? "baja un piso" : "baja " + std::to_string(st) + " pisos");
            ss << (smoke > 0.05f ? ", humo maximo " + std::to_string(static_cast<int>(smoke * 100)) + "%" : ", sin humo");
            ss << (dens > 0.5f ? " y algo de congestion" : " y sin congestion");
            if (m_sim.hazards().fireActive)
                ss << "; evita el nucleo del incendio en " << m_nav.describeLocation(m_sim.hazards().fireOrigin);
            int blockedCount = 0;
            for (const auto& e : m_nav.exits()) if (e.isGroundExit && e.nodeId >= 0 && m_nav.isBlocked(e.nodeId)) blockedCount++;
            if (blockedCount) ss << "; " << blockedCount << (blockedCount == 1 ? " salida bloqueada queda descartada" : " salidas bloqueadas quedan descartadas");
        }
    }
    ss << ".";
    if (!verifyFacts.is_null()) facts.push_back({ { "verificacion", verifyFacts } });
    return { true, "ok", ss.str(), facts };
}

std::string CommandExecutor::stateSummary(const std::string& activeAgent) const
{
    const auto s = m_sim.stats();
    std::ostringstream ss;
    ss << "Escenario: " << scenarioLabel(m_sim.params().type) << (m_sim.alarmActive() ? " (alarma activa)" : " (sin alarma)") << "\n";
    ss << "Personas: " << s.total << ", evacuadas " << s.evacuated << ", en camino " << s.evacuating << "\n";
    ss << "Integrante activo: " << (activeAgent.empty() ? "ninguno" : activeAgent) << "\n";
    for (const auto& a : m_sim.agents())
        if (a.isTeamMember)
            ss << "- " << a.memberKey << " (" << a.name << "): " << agentStateName(a.state) << ", " << m_nav.describeLocation(a.position) << "\n";
    ss << "Escalera principal " << (m_nav.isStairBlocked(0) ? "bloqueada" : "habilitada") << ", escalera posterior "
       << (m_nav.isStairBlocked(1) ? "bloqueada" : "habilitada") << "\n";
    ss << "Luces: normal " << (m_lights.blackout ? "apagada" : "encendida") << ", emergencia " << (m_lights.emergencyLights ? "encendida" : "apagada") << "\n";
    return ss.str();
}

// ---------------------------------------------------------------------------------------------------------------
// Órdenes compuestas del enunciado (9.4) y de la prueba final integradora

int CommandExecutor::agentIndex(const std::string& key) const
{
    if (!key.empty() && key[0] == '#')
    {
        const int i = std::atoi(key.c_str() + 1);
        return (i >= 0 && i < static_cast<int>(m_sim.agents().size())) ? i : -1;
    }
    return m_sim.findAgentByKey(key);
}

std::string CommandExecutor::agentLabel(int i) const
{
    const CrowdAgent& a = m_sim.agents()[i];
    if (a.isTeamMember) return firstName(a.name);
    return a.name + (a.mobility == MobilityProfile::REDUCED ? " (movilidad reducida)" : "");
}

glm::vec3 CommandExecutor::referencePosition(const std::string& who, const std::string& activeAgent) const
{
    int i = who.empty() || who == "todos" ? -1 : agentIndex(who);
    if (i < 0) i = m_sim.findAgentByKey(activeAgent);
    return i >= 0 ? m_sim.agents()[i].position : glm::vec3(43.0f, 0.0f, -11.0f);
}

std::string CommandExecutor::resolveDynamicId(TargetKind k, const std::string& id, const std::string& who,
                                              const std::string& activeAgent, std::string& error)
{
    if (id.empty() || id[0] != '@') return id;
    const std::string cacheKey = id + "|" + who;
    if (auto it = m_dynCache.find(id == "@mas_alejado" || id == "@mayor_riesgo" ? id : cacheKey); it != m_dynCache.end()) return it->second;
    const glm::vec3 from = referencePosition(who, activeAgent);
    std::string out;
    if (id == "@yo")
    {
        out = (who.empty() || who == "todos") ? activeAgent : who;
        if (out.empty()) error = "¿La posicion de que integrante?";
    }
    else if (id == "@mas_alejado")
    {
        const auto field = m_nav.exitDistanceField(true);
        float best = -1.0f;
        int bi = -1;
        const int self = who.empty() || who == "todos" ? m_sim.findAgentByKey(activeAgent) : agentIndex(who);
        for (size_t i = 0; i < m_sim.agents().size(); ++i)
        {
            const CrowdAgent& a = m_sim.agents()[i];
            if (!a.isActive() || static_cast<int>(i) == self) continue;
            const int n = m_nav.nearestNode(a.position, 3.0f, true);
            if (n < 0 || !std::isfinite(field[n])) continue;   // sin ruta: no se le puede acompañar a una salida
            if (field[n] > best) { best = field[n]; bi = static_cast<int>(i); }
        }
        if (bi < 0) error = "No hay ninguna persona con ruta a una salida para acompanar.";
        else out = m_sim.agents()[bi].isTeamMember ? m_sim.agents()[bi].memberKey : "#" + std::to_string(bi);
        m_dynCache[id] = out;
        return out;
    }
    else if (id == "@mayor_riesgo")
    {
        // Para calcular rutas alternativas: la persona de mayor riesgo que todavía tiene ruta (quien no la tiene ya
        // aparece en el reporte de riesgo como "sin ruta", y su única opción es el rescate)
        const auto r = rankRisk();
        const Risk* pick = nullptr;
        for (const auto& x : r) if (x.exitDistance >= 0.0f) { pick = &x; break; }
        if (!pick && !r.empty()) pick = &r.front();
        if (!pick) error = "No hay personas en el edificio.";
        else out = m_sim.agents()[pick->agent].isTeamMember ? m_sim.agents()[pick->agent].memberKey : "#" + std::to_string(pick->agent);
        m_dynCache[id] = out;
        return out;
    }
    else if (id.rfind("@cercano:", 0) == 0)
    {
        const std::string type = id.substr(9);   // LAB | AULA
        float best = 1e9f;
        const NavRoom* here = m_nav.roomAt(from);   // si ya está en uno, "al laboratorio" es otro
        for (const auto& r : m_nav.rooms())
        {
            if (r.id.find("_" + type) == std::string::npos || (here && here->id == r.id)) continue;
            const NavPath p = m_nav.findPathToRoom(from, r.id);
            if (p.found() && p.length < best) { best = p.length; out = r.id; }
        }
        if (out.empty()) error = std::string("No encontre ") + (type == "LAB" ? "un laboratorio" : "un aula") + " alcanzable.";
    }
    else if (id == "@generica")
    {
        if (k == TargetKind::Stair)
        {
            float best = 1e9f;
            for (const char* s : { "ESCALERA_PRINCIPAL", "ESCALERA_POSTERIOR" })
            {
                glm::vec3 p; std::string l;
                if (resolvePosition(TargetKind::Stair, s, 0, from, p, l) && glm::distance(p, from) < best) { best = glm::distance(p, from); out = s; }
            }
        }
        else
        {
            float best = 1e9f;
            for (const auto& e : m_nav.exits())
                if (e.isGroundExit && glm::distance(e.position, from) < best) { best = glm::distance(e.position, from); out = e.id; }
        }
        if (out.empty()) error = "No pude ubicar ese lugar.";
    }
    else
    {
        error = "Referencia '" + id + "' desconocida.";
    }
    m_dynCache[cacheKey] = out;
    return out;
}

bool CommandExecutor::resolveDynamic(Command& c, const std::string& activeAgent, std::string& error)
{
    const std::string who = c.agents.empty() ? activeAgent : c.agents.front();
    c.target = resolveDynamicId(c.targetKind, c.target, who, activeAgent, error);
    if (!error.empty()) return false;
    c.targetB = resolveDynamicId(c.targetKindB, c.targetB, who, activeAgent, error);
    if (!error.empty()) return false;
    c.origin = resolveDynamicId(c.originKind, c.origin, who, activeAgent, error);
    return error.empty();
}

ExecResult CommandExecutor::simulateEmergency(const Command& c, const std::string& activeAgent)
{
    glm::vec3 pos;
    std::string label;
    int floorHint = c.floor;
    if (floorHint == 0 && c.targetKind == TargetKind::Stair) floorHint = NavMesh::floorFromHeight(referencePosition("", activeAgent).y);
    if (!c.target.empty() && !resolvePosition(c.targetKind, c.target, floorHint, referencePosition("", activeAgent), pos, label))
        return reject("coordenadas", "No pude ubicar " + m_ctx.displayName(c.targetKind, c.target) + " en el modelo.");
    if (c.target.empty())   // sismo sin lugar: hall central del piso 2
    {
        resolvePosition(TargetKind::Floor, "2", 0, glm::vec3(0.0f), pos, label);
    }
    const bool wasActive = m_sim.alarmActive();
    const int floor = NavMesh::floorFromHeight(pos.y);
    json facts = { { "escenario", c.scenario }, { "lugar", label }, { "posicion", { pos.x, pos.y, pos.z } }, { "piso", floor },
                   { "alarma_previa", wasActive } };
    std::ostringstream ss;
    if (c.scenario == "sismo")
    {
        m_sim.earthquakeAt(pos, label);
        rebuildObstacleBlocks();
        ss << "Sismo simulado: escombros en " << label << ", piso " << floor;
        if (m_sim.hazards().powerOut) ss << ", corte de energia";
    }
    else
    {
        m_sim.igniteAt(pos, label);
        ss << "Incendio iniciado en " << label << (label.find("piso") == std::string::npos ? ", piso " + std::to_string(floor) : "");
        if (c.targetKind == TargetKind::Stair)
        {
            const int stair = c.target == "ESCALERA_PRINCIPAL" ? 0 : 1;
            ss << "; " << NavMesh::stairName(stair) << " queda comprometida en ese piso";
        }
        else if (c.targetKind == TargetKind::Exit)
        {
            ss << "; esa salida queda fuera de servicio";
        }
    }
    const auto s = m_sim.stats();
    ss << ". " << (wasActive ? "La alarma ya estaba activa" : "Alarma activada") << ": " << (s.total - s.evacuated - s.incapacitated)
       << " personas en el edificio replanifican su ruta.";
    return { true, "ok", ss.str(), facts };
}

ExecResult CommandExecutor::cancelPrevious(const Command& c)
{
    const auto idx = resolveAgents(c.agents);
    if (idx.empty()) return reject("incompleta", "¿La orden de que integrante cancelo?");
    std::vector<std::string> parts;
    json facts = json::array();
    for (int i : idx)
    {
        const CrowdAgent& a = m_sim.agents()[i];
        auto it = m_lastOrder.find(a.memberKey);
        const bool had = it != m_lastOrder.end();
        const std::string prev = had ? it->second : "";
        if (a.isActive() && (a.state == AgentState::GoTo || a.state == AgentState::Follow)) m_sim.commandStop(i);
        if (had) m_lastOrder.erase(it);
        parts.push_back(had ? firstName(a.name) + ": cancelada la orden de " + prev : firstName(a.name) + " no tenia una orden de movimiento pendiente");
        facts.push_back({ { "agente", a.name }, { "orden_cancelada", prev } });
    }
    std::string resp = joinNames(parts) + ".";
    if (m_sim.alarmActive()) resp += " La alarma sigue activa.";
    return { true, "ok", resp, facts };
}

std::vector<CommandExecutor::Risk> CommandExecutor::rankRisk() const
{
    const auto field = m_nav.exitDistanceField(true);
    float maxD = 1.0f;
    for (float d : field) if (std::isfinite(d)) maxD = std::max(maxD, d);
    const HazardState& hz = m_sim.hazards();
    std::vector<Risk> out;
    for (size_t i = 0; i < m_sim.agents().size(); ++i)
    {
        const CrowdAgent& a = m_sim.agents()[i];
        if (!a.isActive()) continue;
        Risk r{ static_cast<int>(i), 0.0f, -1.0f, "" };
        std::vector<std::string> why;
        const int n = m_nav.nearestNode(a.position, 3.0f, true);
        const float d = n >= 0 ? field[n] : std::numeric_limits<float>::infinity();
        if (!std::isfinite(d)) { r.score += 50.0f; why.push_back("sin ruta a una salida"); }
        else { r.exitDistance = d; r.score += 20.0f * d / maxD; if (d > 0.6f * maxD) why.push_back(formatMeters(d) + " de la salida"); }
        const float smoke = hz.smokeAt(a.position);
        if (smoke > 0.05f) { r.score += 30.0f * smoke; why.push_back("humo " + std::to_string(static_cast<int>(smoke * 100)) + "%"); }
        if (hz.fireActive && NavMesh::floorFromHeight(a.position.y) == NavMesh::floorFromHeight(hz.fireOrigin.y))
        {
            const float df = glm::distance(a.position, hz.fireOrigin);
            if (df < 12.0f) { r.score += 25.0f * (1.0f - df / 12.0f); why.push_back("a " + formatMeters(df) + " del fuego"); }
        }
        if (a.mobility == MobilityProfile::REDUCED) { r.score += 12.0f; why.push_back("movilidad reducida"); }
        if (a.smokeExposure > 1.0f) { r.score += 10.0f * std::min(1.0f, a.riskScore / 100.0f); why.push_back("dosis de humo acumulada"); }
        if (a.localDensity >= 4) { r.score += 5.0f; why.push_back("en congestion"); }
        r.score = std::min(100.0f, r.score);
        for (size_t k = 0; k < why.size(); ++k) r.reasons += (k ? ", " : "") + why[k];
        out.push_back(r);
    }
    std::sort(out.begin(), out.end(), [](const Risk& x, const Risk& y) { return x.score > y.score; });
    return out;
}

ExecResult CommandExecutor::riskReport()
{
    const auto r = rankRisk();
    if (r.empty()) return { true, "ok", "No quedan personas en el edificio.", json::object() };
    json facts = json::array();
    std::ostringstream ss;
    const size_t n = std::min<size_t>(3, r.size());
    ss << "Personas en mayor riesgo: ";
    for (size_t k = 0; k < n; ++k)
    {
        const CrowdAgent& a = m_sim.agents()[r[k].agent];
        if (k) ss << "; ";
        ss << k + 1 << ") " << agentLabel(r[k].agent) << " en " << m_nav.describeLocation(a.position)
           << ", riesgo " << static_cast<int>(std::lround(r[k].score)) << (r[k].reasons.empty() ? "" : " (" + r[k].reasons + ")");
    }
    for (size_t k = 0; k < std::min<size_t>(10, r.size()); ++k)
    {
        const CrowdAgent& a = m_sim.agents()[r[k].agent];
        facts.push_back({ { "persona", a.name }, { "riesgo", r[k].score }, { "motivos", r[k].reasons },
                          { "distancia_salida_m", r[k].exitDistance }, { "ubicacion", m_nav.describeLocation(a.position) } });
    }
    ss << ".";
    return { true, "ok", ss.str(), facts };
}

ExecResult CommandExecutor::trappedReport()
{
    const auto field = m_nav.exitDistanceField(true);
    std::vector<std::string> names;
    json facts = json::array();
    int trapped = 0, inSmoke = 0;
    for (size_t i = 0; i < m_sim.agents().size(); ++i)
    {
        const CrowdAgent& a = m_sim.agents()[i];
        if (!a.isActive()) continue;
        const int n = m_nav.nearestNode(a.position, 3.0f, true);
        if (m_sim.hazards().smokeAt(a.position) > 0.3f) inSmoke++;
        if (n >= 0 && std::isfinite(field[n])) continue;
        trapped++;
        if (names.size() < 4) names.push_back(agentLabel(static_cast<int>(i)) + " en " + m_nav.describeLocation(a.position));
        facts.push_back({ { "persona", a.name }, { "ubicacion", m_nav.describeLocation(a.position) } });
    }
    const auto s = m_sim.stats();
    std::ostringstream ss;
    if (trapped == 0) ss << "Ninguna persona queda sin ruta: las " << (s.total - s.evacuated - s.incapacitated)
                         << " personas en el edificio pueden llegar a una salida";
    else ss << "Hay " << trapped << (trapped == 1 ? " persona sin ruta de evacuacion: " : " personas sin ruta de evacuacion: ") << joinNames(names)
            << (trapped > static_cast<int>(names.size()) ? " y otras" : "");
    if (s.incapacitated) ss << ". Ademas " << s.incapacitated << (s.incapacitated == 1 ? " persona esta incapacitada" : " personas estan incapacitadas");
    if (inSmoke) ss << ". " << inSmoke << (inSmoke == 1 ? " persona esta" : " personas estan") << " en humo denso";
    ss << ".";
    return { true, "ok", ss.str(), { { "sin_ruta", trapped }, { "incapacitados", s.incapacitated }, { "en_humo", inSmoke }, { "detalle", facts } } };
}

ExecResult CommandExecutor::visibilityReport(const std::string& activeAgent)
{
    // Mismo factor de luminancia que usa el render (main.cpp: sceneVisibility 1.0 / 0.35 / 0.12) combinado con la
    // distancia de visibilidad en humo de Jin (1978): V = K / sigma, K = 8 para señales luminosas, 3 para objetos
    // iluminados; sigma = coeficiente de extinción, aquí 2.0 m^-1 por unidad de densidad de humo del simulador.
    const glm::vec3 p = referencePosition("", activeAgent);
    const float smoke = m_sim.hazards().smokeAt(p);
    const float sigma = std::max(0.01f, 2.0f * smoke);
    auto vis = [&](float K, float light) { return std::min(30.0f, K / sigma) * light; };
    const bool normalOn = !m_lights.blackout && !m_sim.hazards().powerOut;
    const float lNormal = 1.0f, lEmerg = 0.35f, lDark = 0.12f;
    const float vNormal = vis(3.0f, lNormal), vEmerg = vis(3.0f, lEmerg), vSigns = std::min(30.0f, 8.0f / sigma);
    std::ostringstream ss;
    ss << "En " << m_nav.describeLocation(p);
    ss << (smoke > 0.05f ? " con humo al " + std::to_string(static_cast<int>(smoke * 100)) + " por ciento" : " sin humo") << ": ";
    ss << "con iluminacion normal se distinguen objetos a unos " << formatMeters(vNormal)
       << "; solo con luces de emergencia, a unos " << formatMeters(vEmerg)
       << " (luminancia al " << static_cast<int>(lEmerg * 100) << " por ciento); a oscuras, " << formatMeters(vis(3.0f, lDark))
       << ". La senalizacion luminosa de salida se ve a " << formatMeters(vSigns) << ".";
    ss << " Estado actual: luz normal " << (normalOn ? "encendida" : "apagada") << ", emergencia "
       << (m_lights.emergencyLights ? "encendida" : "apagada") << ".";
    json facts = { { "humo", smoke }, { "sigma_m-1", sigma }, { "vis_normal_m", vNormal }, { "vis_emergencia_m", vEmerg },
                   { "vis_oscuridad_m", vis(3.0f, lDark) }, { "vis_senales_m", vSigns }, { "luz_normal", normalOn },
                   { "luz_emergencia", m_lights.emergencyLights }, { "modelo", "Jin 1978, K=3 objetos / K=8 senales" } };
    return { true, "ok", ss.str(), facts };
}
