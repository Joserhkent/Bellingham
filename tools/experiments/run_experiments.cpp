// Experimentos reproducibles de evacuación (sección 8): cada escenario × varias semillas, sin ventana.
// Uso: run_experiments [semillas=5] [agentes=60]
// Salida: results/experimentos/<escenario>_s<semilla>/ (CSV por agente y series) y resumen.csv agregado.
#include "app/CommandEval.h"
#include "core/Platform.h"
#include "nav/NavMesh.h"
#include "sim/CrowdSimulator.h"

#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <numeric>

int main(int argc, char** argv)
{
    grafik::enterProjectRoot();
    const int seeds = argc > 1 ? std::max(1, std::atoi(argv[1])) : 5;
    const int agents = argc > 2 ? std::max(0, std::atoi(argv[2])) : 60;

    NavMesh nav;
    if (!nav.load("assets/data/navigation_graph.json", "assets/data/rooms.json")) return 1;
    const auto team = defaultTeam();
    std::filesystem::create_directories("results/experimentos");
    std::ofstream csv("results/experimentos/resumen.csv");
    csv << "escenario,semilla,agentes,evacuados,incapacitados,sin_ruta,t_total_s,t_medio_s,t_p90_s,densidad_max,contactos_muro,replanificaciones,cpu_ms\n";

    for (ScenarioType type : { ScenarioType::Fire, ScenarioType::Earthquake, ScenarioType::Congestion })
    {
        std::vector<double> totals;
        for (int s = 0; s < seeds; ++s)
        {
            CrowdSimulator sim;
            sim.init(&nav, team);
            ScenarioParams p = ScenarioParams::defaults(type);
            p.seed = 1000u + static_cast<uint32_t>(s);
            p.agentCount = agents;
            sim.loadScenario(p);
            float maxDensity = 0.0f;
            const auto t0 = std::chrono::steady_clock::now();
            while (!sim.finished() && sim.simTime() < p.maxSimTime + 5.0f)
            {
                sim.update(0.1f);
                maxDensity = std::max(maxDensity, sim.stats().maxDensity);
            }
            const double cpuMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
            const auto j = sim.metrics().summary(sim.agents(), sim.simTime(), sim.alarmTime());
            const auto st = sim.stats();
            const std::string dir = "results/experimentos/" + std::string(scenarioId(type)) + "_s" + std::to_string(p.seed);
            sim.metrics().exportTo(dir, sim.agents(), sim.simTime(), sim.alarmTime());
            const double total = j.value("tiempo_evacuacion_total_s", 0.0);
            totals.push_back(total);
            csv << scenarioId(type) << ',' << p.seed << ',' << st.total << ',' << st.evacuated << ',' << st.incapacitated << ','
                << st.waiting << ',' << total << ',' << j.value("tiempo_evacuacion_medio_s", 0.0) << ','
                << j.value("tiempo_evacuacion_p90_s", 0.0) << ',' << maxDensity << ',' << st.wallContacts << ',' << st.replans << ','
                << cpuMs << '\n';
            std::cout << scenarioLabel(type) << " semilla " << p.seed << ": " << st.evacuated << "/" << st.total << " evacuados en "
                      << total << " s (CPU " << static_cast<int>(cpuMs) << " ms)\n";
        }
        const double mean = std::accumulate(totals.begin(), totals.end(), 0.0) / totals.size();
        double var = 0.0;
        for (double t : totals) var += (t - mean) * (t - mean);
        std::cout << "  -> " << scenarioLabel(type) << ": tiempo total medio " << mean << " s, desv. " << std::sqrt(var / totals.size())
                  << " s (" << seeds << " semillas)\n\n";
    }
    std::cout << "Resumen en results/experimentos/resumen.csv\n";
    return 0;
}
