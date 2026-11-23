// Valida la malla de navegación horneada en Blender contra las distancias de referencia
// calculadas por tools/blender/Facultad_UNT/navigation_demo.py (assets/data/route_tests.json).
#include "core/Platform.h"
#include "nav/NavMesh.h"

#include <nlohmann/json.hpp>
#include <chrono>
#include <cmath>
#include <fstream>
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
    check(nav.nodeCount() == 34202, "34202 celdas");
    check(nav.rooms().size() == 30, "30 ambientes");

    std::ifstream f("assets/data/route_tests.json");
    nlohmann::json ref;
    f >> ref;

    // Las distancias de referencia son de Dijkstra sobre longitud pura: factor de escalera 1.0
    nav.stairCostFactor = 1.0f;
    const std::pair<const char*, int> scenarios[] = { { "normal", -1 }, { "principal_blocked", 0 }, { "posterior_blocked", 1 } };
    for (const auto& [label, stair] : scenarios)
    {
        nav.setStairBlocked(0, stair == 0);
        nav.setStairBlocked(1, stair == 1);
        const auto& dists = ref["scenarios"][label]["room_distances_to_ground_exit_m"];
        int matched = 0, total = 0;
        double worst = 0.0;
        for (const auto& [roomId, d] : dists.items())
        {
            const NavRoom* room = nav.findRoom(roomId);
            if (!room) continue;
            total++;
            NavPath p = nav.findPathToNearestExit(room->position, true);
            if (!p.found()) continue;
            double err = std::abs(p.length - d.get<double>());
            worst = std::max(worst, err);
            if (err < 0.05) matched++;
        }
        check(matched == total, std::string("escenario ") + label + ": " + std::to_string(matched) + "/" +
                                    std::to_string(total) + " distancias = referencia Blender (peor error " +
                                    std::to_string(worst) + " m)");
    }
    nav.setStairBlocked(0, false);
    nav.setStairBlocked(1, false);
    nav.stairCostFactor = 1.6f;

    // El suavizado no debe atravesar celdas inexistentes (muros) ni acortar por debajo de la recta
    const NavRoom* labC = nav.findRoom("P3_LAB_C");
    NavPath p = nav.findPathToNearestExit(labC->position, true);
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

    auto t0 = std::chrono::steady_clock::now();
    for (const auto& room : nav.rooms()) nav.findPathToNearestExit(room.position, true);
    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    check(ms / nav.rooms().size() < 50.0, "A* medio por consulta: " + std::to_string(ms / nav.rooms().size()) + " ms");

    std::cout << (g_failures == 0 ? "\nTEST_NAVMESH: TODAS LAS PRUEBAS PASARON\n" : "\nTEST_NAVMESH: HAY FALLOS\n");
    return g_failures == 0 ? 0 : 1;
}
