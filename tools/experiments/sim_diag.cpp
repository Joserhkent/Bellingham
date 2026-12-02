// Diagnóstico del simulacro: dónde se atascan y se enciman los agentes.
// Uso: ./build/sim_diag [incendio|sismo|congestion] [agentes] [tiempoMax] [pesoDensidad] [semilla]
// Imprime cada 30 s cuántos hay en cada estado y, al final, los agentes que no evacuaron (estado, posición, piso,
// ambiente de origen, si tienen ruta, velocidad) y los pares encimados con si su posición es transitable.
#include "core/Platform.h"
#include "nav/NavMesh.h"
#include "sim/CrowdSimulator.h"
#include "app/CommandEval.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <algorithm>
#include <map>
#include <sstream>
#include <string>

int main(int argc, char** argv)
{
    grafik::enterProjectRoot();
    const std::string nombre = argc > 1 ? argv[1] : "incendio";
    const ScenarioType ty = nombre == "sismo" ? ScenarioType::Earthquake
                          : nombre == "congestion" ? ScenarioType::Congestion : ScenarioType::Fire;
    NavMesh nav;
    if (!nav.load("assets/data/navigation_graph.json", "assets/data/rooms.json")) return 1;
    if (std::getenv("GRAFIK_RUTA"))
    {
        float x, y, z;
        if (std::sscanf(std::getenv("GRAFIK_RUTA"), "%f,%f,%f", &x, &y, &z) == 3)
        {
            const auto r = nav.findPathToNearestExit(glm::vec3(x, y, z), true);
            std::cout << "Ruta desde (" << x << "," << y << "," << z << "): " << (r.found() ? r.exitId : "sin ruta") << ", "
                      << r.length << " m, nodos:";
            for (size_t k = 0; k < r.nodes.size() && k < 30; ++k)
            {
                const auto p = nav.nodePosition(r.nodes[k]);
                std::cout << " (" << p.x << "," << p.y << "," << p.z << ")";
            }
            std::cout << "\n";
            return 0;
        }
    }
    CrowdSimulator sim;
    sim.init(&nav, defaultTeam());
    ScenarioParams p = ScenarioParams::defaults(ty);
    if (argc > 2) p.agentCount = std::atoi(argv[2]);
    if (argc > 3) p.maxSimTime = std::stof(argv[3]);
    if (argc > 4) p.densityCostWeight = std::stof(argv[4]);
    if (argc > 5) p.seed = static_cast<uint32_t>(std::stoul(argv[5]));
    sim.loadScenario(p);
    sim.triggerAlarm();

    std::vector<glm::vec3> lastMoved(sim.agents().size());
    std::vector<float> stillSince(sim.agents().size(), 0.0f);
    int worstOverlapStep = 0;
    float worstOverlap = 1e9f;
    float nextReport = 30.0f;
    std::map<std::string, int> solapes;   // pasos con solape > 10 cm, por tipo y lugar
    std::string peorPar;
    while (!sim.finished() && sim.simTime() < p.maxSimTime + 5.0f)
    {
        sim.stepOnce();
        const auto& A = sim.agents();
        for (size_t i = 0; i < A.size(); ++i)
        {
            if (glm::distance(A[i].position, lastMoved[i]) > 0.3f) { lastMoved[i] = A[i].position; stillSince[i] = sim.simTime(); }
            for (size_t j = i + 1; j < A.size(); ++j)
            {
                if (!A[i].isActive() || !A[j].isActive()) continue;
                glm::vec3 d = A[i].position - A[j].position;
                if (std::abs(d.y) > 1.2f) continue;
                const float h = std::hypot(d.x, d.z) - (A[i].radius + A[j].radius);
                if (h < worstOverlap)
                {
                    worstOverlap = h;
                    worstOverlapStep = static_cast<int>(sim.simTime());
                    std::ostringstream o;
                    for (size_t q : { i, j })
                    {
                        const auto& x = A[q];
                        o << "    #" << q << (x.onRail ? " RAIL" : " piso") << " " << agentStateName(x.state) << " pos(" << x.position.x << ","
                          << x.position.y << "," << x.position.z << ") v(" << x.velocity.x << "," << x.velocity.z << ") wp " << x.waypoint
                          << "/" << x.path.waypoints.size() << " salida " << x.exitId << " railWait " << x.railWait;
                        if (x.waypoint < x.path.waypoints.size())
                            o << " -> (" << x.path.waypoints[x.waypoint].x << "," << x.path.waypoints[x.waypoint].y << "," << x.path.waypoints[x.waypoint].z << ")";
                        o << "\n";
                    }
                    peorPar = o.str();
                }
                if (h < -0.1f)
                {
                    const std::string k = std::string(A[i].onRail ? "raíl" : "piso") + "+" + (A[j].onRail ? "raíl" : "piso")
                        + " piso " + std::to_string(static_cast<int>(std::round(A[i].position.y / 4.0f)) + 1)
                        + " x" + std::to_string(static_cast<int>(std::floor(A[i].position.x)))
                        + " z" + std::to_string(static_cast<int>(std::floor(A[i].position.z)))
                        + " " + agentStateName(A[i].state) + "/" + agentStateName(A[j].state);
                    solapes[k]++;
                }
            }
        }
        if (sim.simTime() >= nextReport)
        {
            nextReport += 30.0f;
            std::map<std::string, int> n;
            for (const auto& a : A) n[agentStateName(a.state)]++;
            std::cout << "t=" << static_cast<int>(sim.simTime()) << "s";
            for (const auto& [k, v] : n) std::cout << "  " << k << ":" << v;
            for (const auto& x : A)
                if (x.isTeamMember) std::cout << " | " << x.name.substr(0, 5) << ":" << agentStateName(x.state) << "@" << x.position.y;
            std::cout << "\n";
        }
    }
    const auto& A = sim.agents();
    {
        float ultimoCivil = 0.0f;
        int evac = 0;
        for (const auto& a : A)
            if (a.state == AgentState::Evacuated) { ++evac; if (!a.isTeamMember) ultimoCivil = std::max(ultimoCivil, a.evacuationTime); }
        std::cout << "Evacuados " << evac << "/" << A.size() << "; ultimo ocupante sale en t=" << ultimoCivil << " s\n";
        for (const auto& a : A)
            if (a.isTeamMember)
                std::cout << "  integrante " << a.name << ": "
                          << (a.state == AgentState::Evacuated ? "sale en t=" + std::to_string(a.evacuationTime) : std::string("NO salio (") + agentStateName(a.state) + ")")
                          << (a.state == AgentState::Evacuated && a.evacuationTime + 0.01f >= ultimoCivil ? "  [despues del ultimo]" : "") << "\n";
    }
    std::cout << "\nPeor solape " << worstOverlap << " m en t=" << worstOverlapStep << " s\n" << peorPar;
    std::cout << "\nSolapes > 10 cm (pasos), por tipo y lugar:\n";
    std::vector<std::pair<int, std::string>> orden;
    for (const auto& [k, v] : solapes) orden.push_back({ v, k });
    std::sort(orden.rbegin(), orden.rend());
    for (size_t i = 0; i < orden.size() && i < 15; ++i) std::cout << "  " << orden[i].first << "  " << orden[i].second << "\n";
    std::cout << "\nAgentes junto a la escalera oeste del piso 3 (detalle de ruta):\n";
    for (size_t i = 0; i < A.size(); ++i)
    {
        const auto& a = A[i];
        if (!a.isActive() || a.position.x > 3.0f || a.position.z < -16.0f || a.position.z > -14.0f) continue;
        std::cout << "  #" << i << " " << agentStateName(a.state) << (a.onRail ? " RAIL" : " piso") << " pos(" << a.position.x << ","
                  << a.position.y << "," << a.position.z << ") wp " << a.waypoint << "/" << a.path.waypoints.size() << " salida "
                  << a.exitId << " railWait " << a.railWait << " stuck " << a.stuckTimer;
        for (size_t k = a.waypoint; k < a.path.waypoints.size() && k < a.waypoint + 3; ++k)
            std::cout << " -> (" << a.path.waypoints[k].x << "," << a.path.waypoints[k].y << "," << a.path.waypoints[k].z << ")";
        std::cout << "\n";
    }
    std::cout << "\nNo evacuados:\n";
    std::map<std::string, int> porZona;
    for (size_t i = 0; i < A.size(); ++i)
    {
        const auto& a = A[i];
        if (a.state == AgentState::Evacuated) continue;
        const float v = std::hypot(a.velocity.x, a.velocity.z);
        const int piso = static_cast<int>(std::round(a.position.y / 4.0f)) + 1;
        const bool walk = nav.walkable(a.position);
        std::cout << "  #" << i << " " << agentStateName(a.state) << " piso " << piso << " pos (" << a.position.x << ", " << a.position.y << ", "
                  << a.position.z << ") origen " << a.homeRoom << " ruta " << (a.path.found() ? "si" : "no")
                  << " v " << v << " quieto desde t=" << static_cast<int>(stillSince[i]) << " transitable " << walk;
        if (a.waypoint < a.path.waypoints.size())
        {
            const auto& w = a.path.waypoints[a.waypoint];
            std::cout << " | wp " << a.waypoint << "/" << a.path.waypoints.size() << " -> (" << w.x << "," << w.y << "," << w.z
                      << ") dist " << glm::distance(w, a.position) << " vista " << nav.lineOfSight(a.position, w);
        }
        if (a.state == AgentState::Wait)
        {
            const int nn = nav.nearestNode(a.position, 3.0f, true);
            const auto ruta = nav.findPathToNearestExit(a.position, true);
            std::cout << " | nodo " << nn << " bloqueo " << (nn >= 0 ? static_cast<int>(nav.blockReason(nn)) : -1)
                      << " libre_cercano " << nav.nearestNode(a.position, 3.0f, false) << " ruta_ahora " << (ruta.found() ? "si" : "no");
        }
        std::cout << "\n";
        const std::string zona = "piso " + std::to_string(piso) + " x" + std::to_string(static_cast<int>(a.position.x / 4) * 4)
                               + " z" + std::to_string(static_cast<int>(a.position.z / 4) * 4);
        porZona[zona]++;
    }
    std::cout << "\nAtascados por zona (celdas de 4 m):\n";
    for (const auto& [k, v] : porZona) std::cout << "  " << k << ": " << v << "\n";
    return 0;
}
