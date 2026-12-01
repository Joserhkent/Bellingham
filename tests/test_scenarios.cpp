// Ejecuta los tres escenarios sin render (paso fijo) y verifica propiedades físicas y de evacuación.
#include "core/Platform.h"
#include "nav/NavMesh.h"
#include "sim/CrowdSimulator.h"

#include <chrono>
#include <cmath>
#include <iostream>

namespace
{
    int g_fail = 0;
    void check(bool ok, const std::string& what)
    {
        std::cout << (ok ? "  [OK]   " : "  [FAIL] ") << what << "\n";
        if (!ok) g_fail++;
    }

    std::vector<TeamMemberSpec> team()
    {
        return {
            { "joserh", "Joserh Kent", "P3_LAB_C", { 0.1f, 0.85f, 0.7f }, 1.40f },
            { "jean", "Jean Pierre", "P3_SECRETARIA", { 0.95f, 0.55f, 0.15f }, 1.35f },
            { "joaquin", "Joaquin Charcape", "P3_SALA_REUNIONES_PROFESORES", { 0.85f, 0.3f, 0.85f }, 1.30f },
            { "alex", "Alex Velasquez", "P3_LAB_A", { 0.35f, 0.9f, 0.2f }, 1.38f },
            { "arnold", "Arnold Vasquez", "P3_AULA_INFO_5", { 0.95f, 0.85f, 0.2f }, 1.28f },
        };
    }

    struct RunResult { CrowdSimulator::Stats stats; float simTime; double wallMs; float maxSpeed; float maxAccel; int wallPenetrations; };

    RunResult run(CrowdSimulator& sim, NavMesh& nav, const ScenarioParams& p)
    {
        sim.loadScenario(p);
        RunResult r{};
        std::vector<glm::vec3> prevVel(sim.agents().size(), glm::vec3(0.0f));
        const auto t0 = std::chrono::steady_clock::now();
        while (!sim.finished() && sim.simTime() < p.maxSimTime + 5.0f)
        {
            sim.stepOnce();
            for (size_t i = 0; i < sim.agents().size(); ++i)
            {
                const auto& a = sim.agents()[i];
                if (!a.isActive()) continue;
                const float v = glm::length(glm::vec2(a.velocity.x, a.velocity.z));
                r.maxSpeed = std::max(r.maxSpeed, v);
                if (!a.wallImpact)
                {
                    const glm::vec3 dv = a.velocity - prevVel[i];
                    r.maxAccel = std::max(r.maxAccel, glm::length(glm::vec2(dv.x, dv.z)) / p.fixedDt);
                }
                prevVel[i] = a.velocity;
                // Penetración de muros: agente en piso fuera de celdas transitables (tolerancia de radio de celda)
                if (!a.onRail && nav.cellAt(a.position) < 0 && nav.nearestNode(a.position, 0.4f, true) < 0) r.wallPenetrations++;
            }
        }
        r.wallMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        r.simTime = sim.simTime();
        r.stats = sim.stats();
        return r;
    }
}

int main()
{
    grafik::enterProjectRoot();
    NavMesh nav;
    if (!nav.load("assets/data/navigation_graph.json", "assets/data/rooms.json")) return 1;
    CrowdSimulator sim;
    sim.init(&nav, team());

    for (ScenarioType t : { ScenarioType::Fire, ScenarioType::Earthquake, ScenarioType::Congestion })
    {
        ScenarioParams p = ScenarioParams::defaults(t);
        p.maxSimTime = 420.0f;
        std::cout << "\n== " << scenarioLabel(t) << " (" << p.agentCount + 5 << " agentes, semilla " << p.seed << ")\n";
        const RunResult r = run(sim, nav, p);
        const auto& s = r.stats;
        const nlohmann::json sum = sim.metrics().summary(sim.agents(), sim.simTime(), sim.alarmTime());
        std::cout << "  evacuados " << s.evacuated << "/" << s.total << ", incapacitados " << s.incapacitated
                  << ", esperando " << s.waiting << ", t_sim " << r.simTime << " s (" << r.wallMs / 1000.0 << " s reales, "
                  << r.simTime / (r.wallMs / 1000.0) << "x)\n"
                  << "  T_evac medio " << sum["tiempo_evacuacion_medio_s"] << " s, p90 " << sum["tiempo_evacuacion_p90_s"]
                  << " s, total " << sum["tiempo_evacuacion_total_s"] << " s, por salida " << sum["evacuados_por_salida"] << "\n"
                  << "  contactos " << s.agentContacts << ", muros " << s.wallContacts << ", replan " << s.replans
                  << ", densidad max " << sum["densidad_max_p_m2"] << " p/m2\n"
                  << "  v_max " << r.maxSpeed << " m/s, a_max " << r.maxAccel << " m/s2, penetraciones " << r.wallPenetrations << "\n";

        check(s.evacuated + s.incapacitated + s.waiting == s.total || sim.finished(), "la simulacion termina");
        check(s.evacuated >= static_cast<int>(0.85f * static_cast<float>(s.total)), "al menos 85% evacuados");
        check(r.maxSpeed <= 2.5f + 1e-3f, "velocidad maxima fisicamente plausible (<= 2.5 m/s)");
        check(r.maxAccel <= 6.0f + 0.5f, "aceleracion acotada fuera de impactos con muros (<= 6 m/s2)");
        check(r.wallPenetrations == 0, "ningun agente atraviesa muros");
        if (t == ScenarioType::Earthquake)
            check(nav.isStairBlocked(1), "sismo: escalera posterior bloqueada segun parametros");
        if (t == ScenarioType::Congestion) check(s.agentContacts > 0 && s.replans > 0, "congestion: hay contactos y replanificacion");
        if (t == ScenarioType::Fire) check(sim.hazards().smokeRadius > 5.0f, "incendio: el humo se propaga");
        sim.metrics().exportTo(std::string("results/test_") + scenarioId(t), sim.agents(), sim.simTime(), sim.alarmTime());
    }

    // Independencia del paso de render: mismos resultados con fotogramas de 1/30 y 1/144 s
    ScenarioParams p = ScenarioParams::defaults(ScenarioType::Fire);
    p.agentCount = 20;
    sim.loadScenario(p);
    for (int i = 0; i < 30 * 40; ++i) sim.update(1.0f / 30.0f);
    const auto a30 = sim.agents()[3].position;
    sim.loadScenario(p);
    for (int i = 0; i < 144 * 40; ++i) sim.update(1.0f / 144.0f);
    const auto a144 = sim.agents()[3].position;
    check(glm::distance(a30, a144) < 0.05f, "resultado independiente de la tasa de render (desvio " +
                                                std::to_string(glm::distance(a30, a144)) + " m)");

    std::cout << (g_fail == 0 ? "\nTEST_SCENARIOS: TODAS LAS PRUEBAS PASARON\n" : "\nTEST_SCENARIOS: HAY FALLOS\n");
    return g_fail == 0 ? 0 : 1;
}
