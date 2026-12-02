// Comprueba que A* coincide con Dijkstra sobre la malla que carga la aplicación.
#include "core/Platform.h"
#include "nav/NavMesh.h"
#include "sim/CrowdSimulator.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>

namespace
{
    int g_failures = 0;
    void check(bool ok, const std::string& what)
    {
        std::cout << (ok ? "  [OK]   " : "  [FAIL] ") << what << "\n";
        if (!ok) g_failures++;
    }
}

int main()
{
    grafik::enterProjectRoot();
    NavMesh nav;
    check(nav.load("assets/data/navigation_graph.json", "assets/data/rooms.json"), "carga de navigation_graph.json");
    if (!nav.isLoaded()) return 1;
    check(nav.nodeCount() > 1000 && nav.edgeCount() > nav.nodeCount(), "malla de celdas conectadas");
    check(nav.rooms().size() >= 3 && nav.exits().size() >= 2, "ambientes y salidas alternativas");

    const std::pair<const char*, int> scenarios[] = {
        { "normal", -1 }, { "principal bloqueada", 0 }, { "posterior bloqueada", 1 }
    };
    for (const auto& [label, stair] : scenarios)
    {
        nav.setStairBlocked(0, stair == 0);
        nav.setStairBlocked(1, stair == 1);
        size_t reachable = 0;
        double worst = 0.0;
        for (const auto& room : nav.rooms())
        {
            nav.heuristicWeight = 1.0f;
            const NavPath astar = nav.findPathToNearestExit(room.position);
            nav.heuristicWeight = 0.0f;
            const NavPath dijkstra = nav.findPathToNearestExit(room.position);
            check(astar.found() == dijkstra.found(), room.id + ": misma accesibilidad");
            if (!astar.found() || !dijkstra.found()) continue;
            ++reachable;
            worst = std::max(worst, static_cast<double>(std::abs(astar.cost - dijkstra.cost)));
            check(std::none_of(astar.nodes.begin(), astar.nodes.end(),
                               [&](int node) { return nav.isBlocked(node); }), room.id + ": ruta sin bloqueos");
        }
        check(reachable >= 3 && worst < 0.01, std::string(label) + ": A* coincide en costo con Dijkstra en " +
              std::to_string(reachable) + " ambientes (error máximo " + std::to_string(worst) + ")");
    }
    nav.setStairBlocked(0, false);
    nav.setStairBlocked(1, false);
    nav.heuristicWeight = 1.0f;

    // El suavizado no debe atravesar celdas inexistentes (muros) ni acortar por debajo de la recta
    const NavRoom* labC = nav.findRoom("P3_LAB_C");
    if (!labC) return 1;
    NavPath p = nav.findPathToNearestExit(labC->position, true);
    if (!p.found()) return 1;
    bool losOk = true;
    for (size_t i = 1; i < p.waypoints.size(); ++i)
    {
        const auto& a = p.waypoints[i - 1];
        const auto& b = p.waypoints[i];
        if (NavMesh::floorFromHeight(a.y) == NavMesh::floorFromHeight(b.y) &&
            nav.nodeKind(nav.nearestNode(a, 1.0f, true)) == NavNodeKind::Floor &&
            nav.nodeKind(nav.nearestNode(b, 1.0f, true)) == NavNodeKind::Floor)
        {
            losOk = losOk && nav.lineOfSight(a, b);
        }
    }
    check(losOk, "ruta suavizada de LAB C con linea de vision en cada tramo (" + std::to_string(p.waypoints.size()) +
                     " waypoints, " + std::to_string(p.length) + " m, salida " + p.exitId + ")");

    // Bloqueo dinámico: un obstáculo en la salida elegida obliga a otra salida
    const NavExit* chosen = nav.findExit(p.exitId);
    if (!chosen) return 1;
    nav.blockSphere(chosen->position, 1.5f, BLOCK_OBSTACLE);
    NavPath alt = nav.findPathToNearestExit(labC->position, true);
    check(alt.found() && alt.exitId != p.exitId, "replanificacion tras bloquear " + p.exitId + " -> " + alt.exitId);
    nav.clearBlocks();

    // Ambas escaleras bloqueadas: el piso 3 queda sin salida a nivel de suelo
    nav.setStairBlocked(0, true);
    nav.setStairBlocked(1, true);
    check(!nav.findPathToNearestExit(labC->position, true).found(), "sin escaleras no hay ruta desde el piso 3");
    nav.setStairBlocked(0, false);
    nav.setStairBlocked(1, false);

    check(nav.roomAt(labC->position) == labC, "roomAt(LAB C) identifica el ambiente");

    unsigned labCount[2]{};
    for (const auto& room : nav.rooms())
    {
        if (room.floor > 2) continue;
        if (room.type == "physics_lab") ++labCount[room.floor - 1];
        const std::string portal = "DOOR_" + room.id;
        const auto open = nav.findPathToNearestExit(room.position);
        check(open.found(), room.id + ": tiene salida con su puerta abierta");
        nav.setDoorLocked(portal, true);
        check(nav.isDoorLocked(portal) && !nav.findPathToNearestExit(room.position).found(),
              room.id + ": la malla respeta el cierre del vano");
        nav.setDoorLocked(portal, false);
    }
    check(labCount[0] >= 8 && labCount[1] >= 8, "al menos ocho laboratorios con rutas por piso de Fisica");

    // Probar la misma operación que ofrece F4, con rutas que ya están calculadas.
    CrowdSimulator cubeSimulation;
    cubeSimulation.init(&nav, {});
    for (int floor = 1; floor <= 3; ++floor)
    {
        bool changed = false;
        for (const auto& room : nav.rooms())
        {
            if (room.floor != floor) continue;
            const auto before = nav.findPathToNearestExit(room.position);
            for (size_t i = 10; i + 7 < before.nodes.size() && !changed; i += 6)
            {
                const int node = before.nodes[i];
                if (nav.nodeFloor(node) != floor || nav.nodeKind(node) != NavNodeKind::Floor) continue;
                cubeSimulation.placeObstacle(nav.nodePosition(node), 0.90f);
                const auto after = nav.findPathToNearestExit(room.position);
                changed = nav.isBlocked(node) && after.found() && before.nodes != after.nodes &&
                          std::none_of(after.nodes.begin(), after.nodes.end(), [&](int id) { return nav.isBlocked(id); });
                cubeSimulation.clearPlacedObstacles();
            }
            if (changed) break;
        }
        check(changed, "el cubo en vivo produce una ruta alternativa en piso " + std::to_string(floor));
    }

    auto t0 = std::chrono::steady_clock::now();
    for (const auto& room : nav.rooms()) nav.findPathToNearestExit(room.position, true);
    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    check(ms / nav.rooms().size() < 50.0, "A* medio por consulta: " + std::to_string(ms / nav.rooms().size()) + " ms");

    std::cout << (g_failures == 0 ? "\nTEST_NAVMESH: TODAS LAS PRUEBAS PASARON\n" : "\nTEST_NAVMESH: HAY FALLOS\n");
    return g_failures == 0 ? 0 : 1;
}
