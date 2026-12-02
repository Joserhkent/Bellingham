// Experimentos reproducibles (secciones 8 y 9 del enunciado), sin ventana. Cada experimento responde una pregunta y
// usa las MISMAS semillas en todas sus variantes, para comparar por pares.
// Uso: run_experiments [semillas=30] [agentes=60] [directorio=results/experimentos]
// Salida en results/experimentos/:
//   resumen.csv            E1: tres escenarios (además, CSV por agente, serie y eventos de cada corrida)
//   variantes.csv          E2 población, E3 costo de congestión, E4 escalera bloqueada, E5 humo, E6 paso de integración
//   rutas.csv              E7: A* frente a Dijkstra
//   reproducibilidad.csv   E8: misma semilla, dos corridas
//   labios.csv             E9: sincronía labial (apagada / por letra / por fonema)
#include "app/CommandEval.h"
#include "core/Platform.h"
#include "nav/NavMesh.h"
#include "sim/CrowdSimulator.h"
#include "voice/TextToSpeech.h"
#include "voice/Visemes.h"

#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>

namespace
{
    const char* kColumns = "agentes,evacuados,incapacitados,sin_ruta,sin_terminar,t_total_s,t_medio_s,t_p90_s,densidad_max,contactos_muro,replanificaciones,cpu_ms";

    struct Result { std::string row; std::vector<float> times; int unfinished{0}; };

    double now() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

    Result run(NavMesh& nav, const ScenarioParams& p, const std::string& exportDir = "")
    {
        nav.setDensityCost({});   // sin restos de la corrida anterior
        CrowdSimulator sim;
        sim.init(&nav, defaultTeam());
        sim.loadScenario(p);
        float maxDensity = 0.0f;
        const double t0 = now();
        while (!sim.finished() && sim.simTime() < p.maxSimTime + 5.0f)
        {
            sim.update(0.1f);
            maxDensity = std::max(maxDensity, sim.stats().maxDensity);
        }
        const double cpu = now() - t0;
        const auto j = sim.metrics().summary(sim.agents(), sim.simTime(), sim.alarmTime());
        const auto st = sim.stats();
        if (!exportDir.empty()) sim.metrics().exportTo(exportDir, sim.agents(), sim.simTime(), sim.alarmTime());
        Result r;
        r.unfinished = st.total - st.evacuated - st.incapacitated - st.waiting;
        std::ostringstream o;
        o << st.total << ',' << st.evacuated << ',' << st.incapacitated << ',' << st.waiting << ',' << r.unfinished << ','
          << j.value("tiempo_evacuacion_total_s", 0.0) << ',' << j.value("tiempo_evacuacion_medio_s", 0.0) << ','
          << j.value("tiempo_evacuacion_p90_s", 0.0) << ',' << maxDensity << ',' << st.wallContacts << ',' << st.replans << ',' << cpu;
        r.row = o.str();
        for (const auto& a : sim.agents()) r.times.push_back(a.evacuationTime);
        return r;
    }
}

int main(int argc, char** argv)
{
    grafik::enterProjectRoot();
    const int seeds = argc > 1 ? std::max(1, std::atoi(argv[1])) : 30;
    const int agents = argc > 2 ? std::max(0, std::atoi(argv[2])) : 60;
    const std::filesystem::path output = argc > 3 ? argv[3] : "results/experimentos";
    const std::string kDir = output.generic_string() + "/";
    NavMesh nav;
    if (!nav.load("assets/data/navigation_graph.json", "assets/data/rooms.json")) return 1;
    std::filesystem::create_directories(kDir);
    auto params = [&](ScenarioType t, int s) {
        ScenarioParams p = ScenarioParams::defaults(t);
        p.seed = 1000u + static_cast<uint32_t>(s);
        p.agentCount = agents;
        return p;
    };

    // E1: línea base de los tres escenarios
    {
        std::ofstream csv(kDir + "resumen.csv");
        csv << "escenario,semilla," << kColumns << '\n';
        for (ScenarioType t : { ScenarioType::Fire, ScenarioType::Earthquake, ScenarioType::Congestion })
            for (int s = 0; s < seeds; ++s)
            {
                const auto p = params(t, s);
                csv << scenarioId(t) << ',' << p.seed << ',' << run(nav, p, kDir + scenarioId(t) + "_s" + std::to_string(p.seed)).row << '\n';
            }
        std::cout << "E1 listo\n";
    }

    // E2-E6: variantes de un solo parámetro
    {
        std::ofstream csv(kDir + "variantes.csv");
        csv << "experimento,variante,escenario,semilla," << kColumns << '\n';
        auto sweep = [&](const char* exp, ScenarioType t, const std::string& name, int n, const std::function<void(ScenarioParams&)>& edit) {
            for (int s = 0; s < n; ++s)
            {
                auto p = params(t, s);
                edit(p);
                csv << exp << ',' << name << ',' << scenarioId(t) << ',' << p.seed << ',' << run(nav, p).row << '\n';
            }
            csv.flush();
            std::cout << exp << ' ' << name << " listo\n";
        };
        const int half = std::max(1, seeds / 2);
        for (int n : { 30, 60, 120, 180 })
            sweep("E2_poblacion", ScenarioType::Congestion, std::to_string(n), half, [&](ScenarioParams& p) { p.agentCount = n; });
        for (float w : { 0.0f, 0.6f, 1.5f })
            sweep("E3_costo_congestion", ScenarioType::Congestion, std::to_string(w).substr(0, 3), seeds,
                  [&](ScenarioParams& p) { p.agentCount = 120; p.densityCostWeight = w; });
        for (int b : { -1, 0, 1 })
            sweep("E4_escalera", ScenarioType::Earthquake, b < 0 ? "ninguna" : (b == 0 ? "principal" : "posterior"), seeds,
                  [&](ScenarioParams& p) { p.blockedStair = b; p.debrisCount = 0; });
        for (float v : { 0.2f, 0.35f, 0.7f })
            sweep("E5_humo", ScenarioType::Fire, std::to_string(v).substr(0, 4), seeds, [&](ScenarioParams& p) { p.smokeSpreadRate = v; });
        for (float dt : { 0.01f, 0.02f, 0.04f })
            sweep("E6_paso", ScenarioType::Congestion, std::to_string(dt).substr(0, 4), half, [&](ScenarioParams& p) { p.fixedDt = dt; });
    }

    // E7: A* frente a Dijkstra, de cada ambiente a su salida más cercana y entre pares de ambientes
    {
        nav.setDensityCost({});
        CrowdSimulator sim;   // deja la malla sin bloqueos
        sim.init(&nav, defaultTeam());
        sim.loadScenario(params(ScenarioType::Normal, 0));
        std::ofstream csv(kDir + "rutas.csv");
        csv << "caso,nodos_astar,nodos_dijkstra,ms_astar,ms_dijkstra,costo_astar,costo_dijkstra\n";
        auto compare = [&](const std::string& name, const std::function<NavPath()>& query) {
            NavPath path[2];
            double ms[2];
            for (int k = 0; k < 2; ++k)
            {
                nav.heuristicWeight = k == 0 ? 1.0f : 0.0f;
                ms[k] = 1e9;
                for (int rep = 0; rep < 5; ++rep)   // el mínimo de 5 descarta interrupciones del sistema
                {
                    const double t0 = now();
                    path[k] = query();
                    ms[k] = std::min(ms[k], now() - t0);
                }
            }
            nav.heuristicWeight = 1.0f;
            if (path[0].found() && path[1].found())
                csv << name << ',' << path[0].expanded << ',' << path[1].expanded << ',' << ms[0] << ',' << ms[1] << ',' << path[0].cost
                    << ',' << path[1].cost << '\n';
        };
        const auto& rooms = nav.rooms();
        for (size_t i = 0; i < rooms.size(); ++i)
        {
            compare("salida:" + rooms[i].id, [&] { return nav.findPathToNearestExit(rooms[i].position, true); });
            const auto& other = rooms[(i * 7 + 11) % rooms.size()];
            if (other.id != rooms[i].id) compare("par:" + rooms[i].id + ">" + other.id, [&] { return nav.findPathTo(rooms[i].position, other.position); });
        }
        std::cout << "E7 listo\n";
    }

    // E8: reproducibilidad exacta
    {
        std::ofstream csv(kDir + "reproducibilidad.csv");
        csv << "escenario,semilla,diferencia_max_s\n";
        for (ScenarioType t : { ScenarioType::Fire, ScenarioType::Earthquake, ScenarioType::Congestion })
            for (int s = 0; s < 5; ++s)
            {
                const auto p = params(t, s);
                const auto a = run(nav, p).times, b = run(nav, p).times;
                float d = 0.0f;
                for (size_t i = 0; i < a.size(); ++i) d = std::max(d, std::abs(a[i] - b[i]));
                csv << scenarioId(t) << ',' << p.seed << ',' << d << '\n';
            }
        std::cout << "E8 listo\n";
    }

    // E9: sincronía labial. Se correlaciona la apertura de la boca con la envolvente del audio desplazando una
    // respecto a la otra; el desplazamiento de máxima correlación estima el desfase.
    TextToSpeech tts;
    if (tts.init())
    {
        std::ofstream csv(kDir + "labios.csv");
        csv << "frase,modo,correlacion_sin_desplazar,correlacion_max,desfase_ms\n";
        const char* phrases[] = { "La salida principal está bloqueada, busca una ruta alternativa.",
                                  "Estoy en el laboratorio C, en el tercer piso.",
                                  "Evacúa por la escalera posterior y espera en la explanada.",
                                  "Faltan doce personas por evacuar en el edificio.",
                                  "La ruta más corta mide ochenta y cuatro metros.",
                                  "Enciende las luces de emergencia y avisa al equipo." };
        for (int f = 0; f < 6; ++f)
        {
            TextToSpeech::Utterance u;
            if (!tts.synthesize(phrases[f], {}, u)) continue;
            const double step = 10.0;
            const int n = static_cast<int>(u.durationMs / step), w = tts.sampleRate() / 100;
            std::vector<double> env(n, 0.0);
            for (int i = 0; i < n; ++i)
            {
                double e = 0.0;
                int c = 0;
                for (int k = i * w - w; k < i * w + w; ++k)
                    if (k >= 0 && k < static_cast<int>(u.pcm.size())) { e += double(u.pcm[k]) * u.pcm[k]; ++c; }
                env[i] = c ? std::sqrt(e / c) : 0.0;
            }
            for (int mode = 0; mode < 3; ++mode)
            {
                VisemeTrack track;
                if (mode == 1) track.setNaiveFromText(phrases[f]);
                if (mode == 2) track.setFromPhonemes(u.phonemes, u.durationMs);
                std::vector<double> open(n, 0.0);
                for (int i = 0; i < n; ++i)
                {
                    const auto m = track.sample(i * step);
                    open[i] = m[0] + 0.6 * m[1] + 0.35 * m[2] + 0.7 * m[3] + 0.4 * m[4];   // apertura relativa de A E I O U
                }
                auto corr = [&](int lag) {   // lag > 0: la boca va retrasada respecto al audio
                    double ma = 0, mb = 0; int c = 0;
                    for (int i = 0; i < n; ++i) if (i + lag >= 0 && i + lag < n) { ma += env[i]; mb += open[i + lag]; ++c; }
                    if (!c) return 0.0;
                    ma /= c; mb /= c;
                    double sab = 0, saa = 0, sbb = 0;
                    for (int i = 0; i < n; ++i)
                        if (i + lag >= 0 && i + lag < n)
                        {
                            const double x = env[i] - ma, y = open[i + lag] - mb;
                            sab += x * y; saa += x * x; sbb += y * y;
                        }
                    return saa > 0 && sbb > 0 ? sab / std::sqrt(saa * sbb) : 0.0;
                };
                int best = 0;
                for (int lag = -20; lag <= 20; ++lag) if (corr(lag) > corr(best)) best = lag;
                csv << f << ',' << (mode == 0 ? "apagada" : mode == 1 ? "por_letra" : "por_fonema") << ',' << corr(0) << ',' << corr(best)
                    << ',' << best * step << '\n';
            }
        }
        std::cout << "E9 listo\n";
    }
    std::cout << "Resultados en " << kDir << "\n";
    return 0;
}
