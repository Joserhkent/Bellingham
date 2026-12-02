// Regresión: (1) cada integrante se puede mover con WASD desde su posición inicial (aunque su caja de
// colisión aparezca rozando un muro o una puerta) y (2) en los simulacros ningún agente se encima sobre
// otro: holgura mínima r_i + r_j + margen (enunciado §8: colisiones y evitación de otros agentes).
#include <map>
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <cmath>
#include <iostream>
#include "core/Platform.h"
#include "core/Model.h"
#include "core/Entity.h"
#include "core/PlayerCollision.h"
#include "core/DoorSystem.h"
#include "nav/NavMesh.h"
#include "nav/SeatApproach.h"
#include <nlohmann/json.hpp>
#include <fstream>
#include "sim/CrowdSimulator.h"
#include "app/CommandEval.h"

static int g_fail = 0;
#define CHECK(c, msg) do { if (c) std::cout << "  [OK]   " << msg << "\n"; else { std::cout << "  [FAIL] " << msg << "\n"; ++g_fail; } } while (0)

int main()
{
    grafik::enterProjectRoot();
    if (!grafik::initGlfw()) return 1;
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    GLFWwindow* w = glfwCreateWindow(64, 64, "test", nullptr, nullptr);
    if (!w) return 1;
    glfwMakeContextCurrent(w);
    gladLoadGL(glfwGetProcAddress);
    {
        NavMesh nav;
        if (!nav.load("assets/data/navigation_graph.json", "assets/data/rooms.json")) return 1;
        const auto team = defaultTeam();

        std::cout << "1) Control manual (WASD) desde la posicion inicial de cada integrante\n";
        Model bm("assets/models/pabellon_informatica_p3.obj");
        Entity be(1, "Pabellon", &bm);
        PlayerCollision pc;
        pc.loadColliders("assets/data/wall_colliders.json");
        DoorSystem ds;
        ds.init("assets/data/doors.json", "assets/data/rooms.json");
        ds.update(0.0f, glm::vec3(0.0f), glm::vec3(0, 0, -1), pc);
        CrowdSimulator sim;
        sim.init(&nav, team);
        ScenarioParams p = ScenarioParams::defaults(ScenarioType::Normal);
        p.agentCount = 40;
        sim.loadScenario(p);
        pc.playerRadius = pc.avatarBodyRadius;
        for (const auto& t : team)
        {
            const glm::vec3 s = sim.agents()[sim.findAgentByKey(t.key)].position;
            float best = 0.0f;
            for (glm::vec3 d : { glm::vec3(0, 0, -1), glm::vec3(0, 0, 1), glm::vec3(-1, 0, 0), glm::vec3(1, 0, 0) })
            {
                glm::vec3 q = s;
                pc.isGrounded = true;
                pc.verticalVelocity = 0.0f;
                for (int f = 0; f < 60; ++f) q = pc.resolveFootMovement(q, d * (1.3f / 60.0f), &be, 1.0f / 60.0f);
                best = std::max(best, glm::length(glm::vec2(q.x - s.x, q.z - s.z)));
            }
            CHECK(best > 1.0f, t.name + " avanza con WASD (" + std::to_string(best) + " m en 1 s)");
        }
        // Un solape previo no permite atravesar el muro: hacia dentro sigue bloqueado
        if (!pc.wallColliders.empty())
        {
            const ColliderAABB& c = pc.wallColliders.front();
            const glm::vec3 center = (c.minPoint + c.maxPoint) * 0.5f;
            glm::vec3 start(c.maxPoint.x + pc.playerRadius - 0.05f, c.minPoint.y, center.z);   // 5 cm dentro
            const glm::vec3 q = pc.resolveFootMovement(start, glm::vec3(-0.02f, 0, 0), nullptr, 1.0f / 60.0f);
            CHECK(q.x >= start.x - 1e-5f, "desde un solape no se puede hundir mas en el muro");
        }

        std::cout << "2) Puertas: se abren solo para quien las cruza; en emergencia quedan abiertas\n";
        if (!ds.portals.empty())
        {
            auto step = [&](DoorSystem& d, const std::vector<DoorTraffic>& t, bool alarma, int frames) {
                for (int f = 0; f < frames; ++f) { d.autoOpenForAgents(t, 1.0f / 60.0f, alarma); d.update(1.0f / 60.0f, glm::vec3(0, -50, 0), glm::vec3(0, 0, -1), pc); }
            };
            auto isOpen = [](const DoorPortal& p) { return p.state == DoorState::OPEN || p.state == DoorState::OPENING; };
            for (bool alarma : { true, false })
            {
                DoorSystem d2;
                d2.init("assets/data/doors.json", "assets/data/rooms.json");
                DoorPortal& pt = d2.portals.front();
                const glm::vec3 c = pt.doorwayCenter;
                const glm::vec3 n = glm::normalize(glm::cross(pt.doorwayAxis, glm::vec3(0, 1, 0)));   // eje de paso
                // Agente a 1.5 m del vano cuya ruta lo atraviesa
                DoorTraffic cruza{ c - n * 1.5f, { c - n * 0.3f, c + n * 1.5f } };
                step(d2, { cruza }, alarma, 120);
                CHECK(isOpen(pt), std::string("se abre para quien la cruza") + (alarma ? " (alarma)" : ""));
                step(d2, {}, alarma, 600);
                const std::string msg = alarma ? "con alarma la puerta sigue abierta 10 s despues del ultimo agente"
                                               : "sin alarma la puerta se cierra sola tras el paso";
                CHECK(isOpen(pt) == alarma, msg);
            }
            {
                // Pasar al lado por el pasillo (paralelo a la pared, a 1 m del vano) no la abre
                DoorSystem d3;
                d3.init("assets/data/doors.json", "assets/data/rooms.json");
                DoorPortal& pt = d3.portals.front();
                const glm::vec3 c = pt.doorwayCenter;
                const glm::vec3 n = glm::normalize(glm::cross(pt.doorwayAxis, glm::vec3(0, 1, 0)));
                const glm::vec3 lane = c - n * 1.0f;
                DoorTraffic pasa{ lane - pt.doorwayAxis * 2.0f, { lane + pt.doorwayAxis * 2.0f } };
                bool abrio = false;
                for (int f = 0; f < 120; ++f)
                {
                    const float k = static_cast<float>(f) / 120.0f;
                    pasa.position = lane + pt.doorwayAxis * (-2.0f + 4.0f * k);
                    step(d3, { pasa }, false, 1);
                    abrio = abrio || isOpen(pt);
                }
                CHECK(!abrio, "pasar al lado por el pasillo no la abre");
            }
            {
                // La hoja no atraviesa a quien está en su recorrido: se detiene al tocarlo y sigue al apartarse
                DoorSystem d4;
                d4.init("assets/data/doors.json", "assets/data/rooms.json");
                PlayerCollision pc4;
                int checked = 0;
                for (size_t pi = 0; pi < d4.portals.size() && checked < 6; ++pi)
                {
                    DoorPortal& pt = d4.portals[pi];
                    if (pt.locked) continue;
                    ++checked;
                    const glm::vec3 c = pt.doorwayCenter;
                    const glm::vec3 feet(c.x, d4.leaves[pt.leafIndices[0]].hinge.y, c.z);
                    auto minGap = [&]() { float g = 1e9f; for (size_t l : pt.leafIndices) g = std::min(g, d4.leafBodyGap(d4.leaves[l], d4.leaves[l].currentAngle)); return g; };
                    // a) cerrar con la persona parada en el vano
                    pt.state = DoorState::OPEN; pt.animProgress = 1.0f;
                    for (size_t l : pt.leafIndices) d4.leaves[l].currentAngle = d4.leaves[l].targetOpenAngle;
                    d4.setBodies({ feet });
                    d4.togglePortal(static_cast<int>(pi));
                    float worst = 1e9f;
                    for (int f = 0; f < 120; ++f) { d4.update(1.0f / 60.0f, feet + glm::vec3(0, 1.4f, 0), glm::vec3(1, 0, 0), pc4); worst = std::min(worst, minGap()); }
                    CHECK(worst > -0.01f && pt.state != DoorState::CLOSED, pt.id + ": no se cierra atravesando a quien esta en el vano (holgura " + std::to_string(worst) + " m)");
                    d4.setBodies({});
                    for (int f = 0; f < 120; ++f) d4.update(1.0f / 60.0f, feet + glm::vec3(0, 1.4f, 0), glm::vec3(1, 0, 0), pc4);
                    CHECK(pt.state == DoorState::CLOSED, pt.id + ": al apartarse termina de cerrarse");
                    // b) abrir con la persona en el arco que barre la hoja (a 45 grados, a media hoja)
                    const DoorLeaf& l0 = d4.leaves[pt.leafIndices[0]];
                    const float a = l0.initialYaw + l0.targetOpenAngle * 0.5f;
                    const glm::vec2 dir = glm::vec2(std::cos(a), -std::sin(a)) * l0.sign;
                    const glm::vec3 inArc(l0.hinge.x + dir.x * l0.width * 0.6f, l0.hinge.y, l0.hinge.z + dir.y * l0.width * 0.6f);
                    d4.setBodies({ inArc });
                    d4.togglePortal(static_cast<int>(pi));
                    worst = 1e9f;
                    for (int f = 0; f < 120; ++f) { d4.update(1.0f / 60.0f, inArc + glm::vec3(0, 1.4f, 0), glm::vec3(1, 0, 0), pc4); worst = std::min(worst, minGap()); }
                    CHECK(worst > -0.01f, pt.id + ": al abrirse no atraviesa a quien esta detras de la hoja (holgura " + std::to_string(worst) + " m)");
                    d4.setBodies({});
                    pt.state = DoorState::CLOSED; pt.animProgress = 0.0f;
                    for (size_t l : pt.leafIndices) d4.leaves[l].currentAngle = 0.0f;
                }
            }
            {
                // Ocupación: aula con alumnos -> cerrada; la misma semilla da el mismo pabellón
                DoorSystem a, b;
                a.init("assets/data/doors.json", "assets/data/rooms.json");
                b.init("assets/data/doors.json", "assets/data/rooms.json");
                std::map<std::string, int> occ;
                for (const auto& p : a.portals) if (p.roomType == "classroom") { occ[p.roomId] = 25; break; }
                a.applyOccupancy(occ, 7);
                b.applyOccupancy(occ, 7);
                bool claseCerrada = !occ.empty(), igual = true;
                int abiertas = 0, cerradas = 0;
                for (size_t i = 0; i < a.portals.size(); ++i)
                {
                    const auto& p = a.portals[i];
                    if (occ.count(p.roomId) && isOpen(p)) claseCerrada = false;
                    if (isOpen(p) != isOpen(b.portals[i])) igual = false;
                    if (!p.roomId.empty() && !occ.count(p.roomId)) (isOpen(p) ? abiertas : cerradas)++;
                }
                CHECK(claseCerrada, "aula en clase: puerta cerrada");
                CHECK(abiertas > 0 && cerradas > 0, "aulas libres: unas abiertas y otras cerradas (" + std::to_string(abiertas) + "/" + std::to_string(cerradas) + ")");
                CHECK(igual, "misma semilla, mismas puertas (reproducible)");
            }
        }

        // Puertas nuevas del primer piso y entrada existente: la hoja girada y el vano usan colisiones distintas.
        for (const char* id : { "DOOR_P1_FISICA_DER_2", "DOOR_P1_FISICA_IZQ_1", "DOOR_P1_PRINCIPAL" })
        {
            const int index = ds.findPortal(id);
            CHECK(index >= 0, std::string("presente: ") + id);
            if (index < 0) continue;
            DoorPortal& portal = ds.portals[index];
            const glm::vec3 center = portal.doorwayCenter;
            const glm::vec3 across = glm::normalize(glm::cross(portal.doorwayAxis, glm::vec3(0, 1, 0)));
            const auto walk = [&](const glm::vec3& origin, const glm::vec3& step) {
                glm::vec3 q = origin;
                for (int i = 0; i < 110; ++i)
                    q = pc.resolveFootMovement(q, step, nullptr, 1.0f / 60.0f);
                return q;
            };
            portal.state = DoorState::CLOSED;
            portal.animProgress = 0.0f;
            ds.update(0.0f, center, across, pc);
            CHECK(glm::dot(walk(center - across * 1.1f, across * 0.02f) - center, across) < 0.0f,
                  std::string(id) + ": el vano cerrado impide pasar");

            portal.state = DoorState::OPENING;
            portal.animProgress = 0.5f;
            ds.update(0.0f, center, across, pc);
            const DoorLeaf& leaf = ds.leaves[portal.leafIndices.front()];
            const float yaw = leaf.initialYaw + leaf.currentAngle;
            const glm::vec3 dir(std::cos(yaw) * leaf.sign, 0.0f, -std::sin(yaw) * leaf.sign);
            const glm::vec3 normal(-dir.z, 0, dir.x);
            const auto middle = leaf.hinge + dir * (0.55f * leaf.width);
            bool matchesVisibleLeaf = false;
            for (const auto& collider : pc.doorLeaves)
                if (glm::distance(collider.hinge, leaf.hinge) < 0.001f && glm::distance(collider.direction, dir) < 0.001f)
                    matchesVisibleLeaf = collider.blocksStep(middle - normal, middle + normal, pc.playerRadius) &&
                                         collider.blocksStep(middle + normal, middle - normal, pc.playerRadius);
            CHECK(matchesVisibleLeaf, std::string(id) + ": la hoja girada bloquea ambos sentidos");

            portal.state = DoorState::OPENING;
            ds.update(0.25f, center, across, pc);
            CHECK(glm::dot(walk(center - across * 1.1f, across * 0.02f) - center, across) > 0.35f,
                  std::string(id) + ": el vano abierto permite cruzar por el centro");
        }

        std::cout << "2b) Sentarse sin atravesar muebles (carpeta real y escritorio docente)\n";
        {
            nlohmann::json seats;
            std::ifstream("assets/data/seats_v2.json") >> seats;
            auto seatByName = [&](const std::string& n, glm::vec3& pos, glm::vec3& facing, float& floorY) {
                for (const auto& s : seats["seats"])
                    if (s["name"] == n)
                    {
                        pos = glm::vec3(s["pos"][0].get<float>(), s["pos"][1].get<float>(), s["pos"][2].get<float>());
                        facing = glm::vec3(s["facing"][0].get<float>(), 0.0f, s["facing"][1].get<float>());
                        floorY = s["floor_y"].get<float>();
                        return true;
                    }
                return false;
            };
            struct Case { std::string seat, desc; float df, dl; };
            // Partidas reales del piso 3 relevado (commit caf870d): las filas de pupitres de INFO 2 están a 1.25 m, así que
            // al pupitre se llega por el pasillo lateral o en diagonal; la silla del profesor, por delante o de costado.
            const Case cases[] = {
                { "P3_INFO_2_PUPITRE_3_4", "pupitre: desde el pasillo (derecha)", 0.0f, 0.75f },
                { "P3_INFO_2_PUPITRE_3_4", "pupitre: desde el pasillo (izquierda)", 0.0f, -0.75f },
                { "P3_INFO_2_PUPITRE_3_4", "pupitre: en diagonal", 0.35f, 0.75f },
                { "P3_INFO_2_PROFESOR_SILLA_ASIENTO", "escritorio docente: delante del escritorio", 1.45f, 0.0f },
                { "P3_INFO_2_PROFESOR_SILLA_ASIENTO", "escritorio docente: de costado", 0.3f, 0.9f },
            };
            for (const auto& c : cases)
            {
                glm::vec3 seat, facing; float floorY = 0.0f;
                if (!seatByName(c.seat, seat, facing, floorY)) { CHECK(false, "asiento " + c.seat); continue; }
                const glm::vec3 fwd = glm::normalize(facing), right(-fwd.z, 0.0f, fwd.x);
                const glm::vec3 start = glm::vec3(seat.x, floorY, seat.z) + fwd * c.df + right * c.dl;
                const glm::vec3 preferred = glm::vec3(seat.x, floorY, seat.z) + fwd * 0.40f;   // lo que propone el avatar
                SeatSpace space;
                space.pc = &pc;
                space.building = &be;
                space.floorY = floorY;
                const SeatApproach plan = planSeatApproach(space, start, preferred, seat, facing);
                // Verificación independiente del planificador: cada tramo muestreado cada 2 cm contra la malla real
                bool clear = plan.found;
                if (plan.found)
                {
                    const bool startOverlaps = !space.freeAt(start);
                    std::vector<glm::vec3> pts{ start };
                    for (const auto& v : plan.via) pts.push_back(v);
                    pts.push_back(plan.stand);
                    for (size_t k = 0; k + 1 < pts.size(); ++k)
                    {
                        const float L = glm::distance(glm::vec2(pts[k].x, pts[k].z), glm::vec2(pts[k + 1].x, pts[k + 1].z));
                        for (float d = (k == 0 ? (startOverlaps ? 0.30f : 0.08f) : 0.0f); d <= L; d += 0.02f)
                            if (!space.freeAt(glm::mix(pts[k], pts[k + 1], d / std::max(L, 1e-4f)))) clear = false;
                    }
                }
                // Al sentarse se desliza del punto de pie al asiento: no por detrás del respaldo
                if (plan.found)
                {
                    const glm::vec3 rel = plan.stand - glm::vec3(seat.x, floorY, seat.z);
                    if (glm::dot(rel, fwd) < -0.10f) clear = false;
                }
                const float standFromSeat = plan.found ? glm::distance(glm::vec2(plan.stand.x, plan.stand.z), glm::vec2(seat.x, seat.z)) : -1.0f;
                CHECK(clear && standFromSeat < 1.1f, c.desc + ": llega sin atravesar muebles (" + std::to_string(plan.via.size()) +
                      " desvio, de pie a " + std::to_string(standFromSeat) + " m del asiento)");
            }
        }

        {
            CrowdSimulator evac;
            evac.init(&nav, team);
            evac.setDoorSystem(&ds);
            ScenarioParams sp = ScenarioParams::defaults(ScenarioType::Congestion);
            sp.agentCount = 35;
            evac.loadScenario(sp);
            std::map<std::string, int> occupancy;
            for (const auto& agent : evac.agents()) ++occupancy[agent.homeRoom];
            ds.applyOccupancy(occupancy, sp.seed);
            std::vector<DoorTraffic> traffic;
            std::vector<glm::vec3> teamBodies, otherBodies;
            while (!evac.finished())
            {
                evac.stepOnce();
                traffic.clear();
                teamBodies.clear();
                otherBodies.clear();
                for (const auto& agent : evac.agents())
                {
                    if (!agent.isActive()) continue;
                    DoorTraffic route{agent.position, {}};
                    for (size_t k = agent.waypoint; k < agent.path.waypoints.size() && route.ahead.size() < 6; ++k)
                        route.ahead.push_back(agent.path.waypoints[k]);
                    traffic.push_back(std::move(route));
                    (agent.isTeamMember ? teamBodies : otherBodies).push_back(agent.position);
                }
                ds.autoOpenForAgents(traffic, sp.fixedDt, true);
                ds.setBodies(teamBodies, otherBodies, 0.32f, 0.33f);
                ds.update(sp.fixedDt, glm::vec3(0, -50, 0), glm::vec3(1, 0, 0), pc);
            }
            int mainEvacuated = 0;
            for (const auto& agent : evac.agents())
                if (agent.isTeamMember && agent.state == AgentState::Evacuated) ++mainEvacuated;
            CHECK(mainEvacuated == 5, "avatares principales evacuados con puertas físicas: " + std::to_string(mainEvacuated) + "/5");
            int lowerEvacuated = 0, lowerTotal = 0;
            for (const auto& agent : evac.agents())
            {
                const NavRoom* origin = nav.findRoom(agent.homeRoom);
                if (!origin || origin->floor > 2) continue;
                ++lowerTotal;
                if (agent.state == AgentState::Evacuated) ++lowerEvacuated;
            }
            const auto result = evac.stats();
            CHECK(result.evacuated >= 34 && lowerTotal >= 18 && lowerEvacuated * 10 >= lowerTotal * 9,
                  "evacuacion con puertas fisicas activas: " + std::to_string(result.evacuated) + "/40, " +
                  std::to_string(lowerEvacuated) + "/" + std::to_string(lowerTotal) + " desde pisos 1 y 2");
        }

        std::cout << "3) Simulacros: sin agentes encimados (holgura minima = margen)\n";
        for (auto ty : { ScenarioType::Fire, ScenarioType::Earthquake, ScenarioType::Congestion })
        {
            CrowdSimulator s2;
            s2.init(&nav, team);
            ScenarioParams sp = ScenarioParams::defaults(ty);
            sp.agentCount = 40;
            s2.loadScenario(sp);
            s2.triggerAlarm();
            float worst = 1e9f;
            for (int k = 0; k < static_cast<int>(120.0f / sp.fixedDt); ++k)
            {
                s2.stepOnce();
                const auto& A = s2.agents();
                for (size_t i = 0; i < A.size(); ++i)
                    for (size_t j = i + 1; j < A.size(); ++j)
                    {
                        if (!A[i].isActive() || !A[j].isActive()) continue;
                        const glm::vec3 d = A[i].position - A[j].position;
                        if (std::abs(d.y) > 1.2f) continue;
                        worst = std::min(worst, std::hypot(d.x, d.z) - (A[i].radius + A[j].radius));
                    }
            }
            CHECK(worst > 0.03f, "escenario " + std::to_string(static_cast<int>(ty)) + ": holgura minima entre agentes " +
                                     std::to_string(worst) + " m");
        }
    }
    glfwDestroyWindow(w);
    glfwTerminate();
    std::cout << (g_fail ? "TEST_CONTROL_Y_SEPARACION: HAY FALLOS\n" : "TEST_CONTROL_Y_SEPARACION: TODAS LAS PRUEBAS PASARON\n");
    return g_fail ? 1 : 0;
}
