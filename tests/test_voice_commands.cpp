// Corpus etiquetado -> intérprete local -> validador -> motor. Mide precisión por intención,
// tasa de éxito, tasa de rechazo correcto y matriz de confusión (requisito 9.5).
#include "app/CommandEval.h"
#include "core/Platform.h"
#include "voice/CommandSchema.h"
#include "voice/LlmInterpreter.h"

#include <cstdlib>

#include <filesystem>
#include <fstream>
#include <iostream>

// setenv/unsetenv no existen en Windows (MSVC/MinGW): se usa _putenv_s alli
static void ponerVariable(const char* k, const char* v) {
#ifdef _WIN32
    _putenv_s(k, v ? v : "");
#else
    if (v) setenv(k, v, 1); else unsetenv(k);
#endif
}

int main()
{
    grafik::enterProjectRoot();
    NavMesh nav;
    if (!nav.load("assets/data/navigation_graph.json", "assets/data/rooms.json")) return 1;
    const auto team = defaultTeam();
    CrowdSimulator sim;
    sim.init(&nav, team);
    VoiceContext ctx;
    ctx.build(nav, teamNames(team));

    const auto corpus = loadCorpus("tests/data/voice_corpus.json");
    if (corpus.empty()) { std::cerr << "Corpus vacio\n"; return 1; }

    EvalStats stats;
    int shown = 0;
    for (const auto& item : corpus)
    {
        const EvalOutcome o = evaluateTranscript(item.text, item, nav, sim, ctx, "joserh");
        stats.add(item, o, o.nluMs + o.execMs);
        const bool intentOk = o.predictedIntent == item.intent;
        const bool outcomeOk = item.accept ? (o.executed && (item.target.empty() || o.predictedTarget == item.target)) : !o.executed;
        if (!intentOk || !outcomeOk || shown < 0)
        {
            std::cout << (outcomeOk && intentOk ? "  [OK]   " : "  [FAIL] ") << '"' << item.text << "\" -> " << o.predictedIntent
                      << " [" << o.predictedTarget << "] " << o.code << ": " << o.response << "\n";
        }
    }
    const auto j = stats.toJson();
    std::cout << "\nMatriz de confusion (filas = esperado):\n" << stats.confusionTable() << "\n";
    std::cout << "Precision de intencion: " << stats.intentAccuracy() * 100 << "%\n"
              << "Tasa de exito:          " << stats.successRate() * 100 << "% (" << stats.accepted << "/" << stats.shouldAccept << ")\n"
              << "Rechazo correcto:       " << stats.rejectionRate() * 100 << "% (" << stats.rejectedOk << "/" << stats.shouldReject << ")\n"
              << "Aceptaciones indebidas: " << stats.falseAccept << "\n"
              << "Latencia interpretacion+ejecucion p50 " << j["latencia_p50_ms"] << " ms, p90 " << j["latencia_p90_ms"] << " ms\n";

    std::filesystem::create_directories("results");
    std::ofstream("results/voice_commands_texto.json") << j.dump(2);

    // Tope de costo de la IA (secciones 3 y 9.5): con el tope agotado no se llama a la red y se informa el motivo
    bool capOk = true;
    {
        ponerVariable("ANTHROPIC_API_KEY", "clave-de-prueba-sin-red");
        ponerVariable("GRAFIK_CLAUDE_MAX_LLAMADAS", "0");
        LlmInterpreter llm(ctx);
        const Interpretation in = llm.interpret("evacuen todos", "");
        capOk = llm.hasKey() && !llm.available() && llm.budgetExhausted() && llm.calls() == 0 &&
                in.error.find("tope") != std::string::npos;
        ponerVariable("GRAFIK_CLAUDE_MAX_LLAMADAS", nullptr);
        LlmInterpreter llm2(ctx);
        llm2.config.maxUsdPerSession = 0.0;
        capOk = capOk && llm2.budgetExhausted();
        ponerVariable("ANTHROPIC_API_KEY", nullptr);
        std::cout << "Tope de costo de la IA: " << (capOk ? "OK" : "FALLA") << " (" << in.error << ")\n";
    }

    // Variantes por hablante (docs/GUIONES_VOZ.md): nadie se nombra a sí mismo; las etiquetas deben seguir cumpliéndose
    bool variantsOk = true;
    for (const char* who : { "joserh", "jean", "joaquin", "alex", "arnold" })
    {
        const auto v = loadCorpus(std::string("tests/data/voz_hablantes/") + who + ".json");
        if (v.size() != corpus.size()) { std::cout << "Variante " << who << ": falta o no coincide\n"; variantsOk = false; continue; }
        EvalStats vs;
        for (const auto& item : v)
        {
            const EvalOutcome o = evaluateTranscript(item.text, item, nav, sim, ctx, "joserh");
            vs.add(item, o, 0.0);
            const bool ok = item.accept ? (o.executed && o.predictedIntent == item.intent && (item.target.empty() || o.predictedTarget == item.target))
                                        : !o.executed;
            if (!ok) std::cout << "  [FAIL variante " << who << "] \"" << item.text << "\" -> " << o.predictedIntent << " [" << o.predictedTarget << "] " << o.code << "\n";
        }
        const bool ok = vs.intentAccuracy() >= 0.9f && vs.successRate() >= 0.9f && vs.rejectionRate() >= 0.9f && vs.falseAccept == 0;
        std::cout << "Variante " << who << ": intencion " << vs.intentAccuracy() * 100 << "%, exito " << vs.successRate() * 100
                  << "%, rechazo " << vs.rejectionRate() * 100 << "%" << (ok ? "" : "  <-- FALLA") << "\n";
        variantsOk = variantsOk && ok;
    }

    // Verify arrival in the running simulation after dispatching a recognized command.
    const struct RouteCase { const char* actor; const char* order; glm::vec3 start; } routes[] = {
        { "joserh", "Joserh, ve al laboratorio C", { 16.2f, 8.0f, -10.8f } },
        { "jean", "Jean, camina al laboratorio A", { 23.125f, 8.0f, -11.125f } },
        { "joaquin", "Joaquin, sube al segundo piso", { 7.4f, 0.0f, -15.05f } },
        { "alex", "Alex, baja al primer piso", { 7.4f, 4.0f, -15.05f } },
        { "arnold", "Arnold, ve a la escalera principal", { 16.2f, 8.0f, -10.8f } },
        { "joserh", "Joserh, ve al laboratorio B", { 47.125f, 8.0f, -11.125f } },
        { "jean", "Jean, camina hasta Info 2", { 15.125f, 8.0f, -11.125f } },
        { "joaquin", "Joaquin, ve al aula Info 3", { 22.125f, 8.0f, -11.125f } },
        { "alex", "Alex, ve al aula Info 5", { 34.125f, 8.0f, -11.125f } },
        { "arnold", "Arnold, ve a Direccion de Escuela", { 13.125f, 8.0f, -11.125f } },
        { "joserh", "Joserh, entra a Info 3", { 20.125f, 8.0f, -11.125f } },
        { "jean", "Jean, acercate al Lab B", { 44.125f, 8.0f, -11.125f } },
        { "joaquin", "Joaquin, regresa a Secretaria", { 18.125f, 8.0f, -11.125f } },
        { "alex", "Alex, anda a la sala de docentes", { 15.125f, 8.0f, -11.125f } },
        { "arnold", "Arnold, vuelve a Info 2", { 22.125f, 8.0f, -11.125f } },
    };
    bool routesOk = true;
    for (const auto& route : routes)
    {
        auto scenario = ScenarioParams::defaults(ScenarioType::Fire);
        scenario.agentCount = 0;
        scenario.startAlarmImmediately = false;
        sim.loadScenario(scenario);
        const int index = sim.findAgentByKey(route.actor);
        sim.setManualPosition(index, route.start, 0.0f);
        for (auto& agent : sim.agents())
            if (agent.id != index) agent.state = AgentState::Evacuated;
        LightingControl lights;
        InspectRequest inspection;
        CommandExecutor executor(nav, sim, ctx, lights, inspection);
        auto interpreted = RuleInterpreter(ctx).interpret(route.order);
        bool arrived = !interpreted.needsClarification && interpreted.commands.size() == 1;
        if (arrived)
        {
            auto& command = interpreted.commands.front();
            const auto validation = CommandValidator(ctx).validate(command, "joserh");
            const auto result = validation.ok ? executor.execute(command, "joserh") : ExecResult{};
            arrived = validation.ok && result.ok;
            if (!arrived) std::cout << validation.reason << " " << result.response << "\n";
        }
        if (arrived)
        {
            auto& agent = sim.agents()[index];
            arrived = !agent.path.waypoints.empty();
            if (arrived)
            {
                const auto goal = agent.path.waypoints.back();
                for (int step = 0; step < 9000 && agent.state == AgentState::GoTo; ++step)
                    sim.stepOnce();
                arrived = glm::distance(agent.position, goal) < 0.65f && agent.state == AgentState::Idle;
                if (!arrived)
                    std::cout << "  Posicion " << agent.position.x << ", " << agent.position.y << ", " << agent.position.z
                              << " | destino " << goal.x << ", " << goal.y << ", " << goal.z
                              << " | waypoint " << agent.waypoint << "\n";
                if (!arrived) for (const auto& p : agent.path.waypoints) std::cout << p.x << "," << p.y << "," << p.z << " ";
                if (!arrived) std::cout << "\n";
            }
        }
        std::cout << (arrived ? "  [OK llegada] " : "  [FAIL llegada] ") << route.order << "\n";
        routesOk = routesOk && arrived;
    }

    const CorpusItem unscripted[] = {
        { "Joserh, observa el laboratorio B", "inspeccionar", "P3_LAB_A_REPLICA" },
        { "Jean, ubica a Alex", "localizar", "alex" },
        { "Joaquin, quedate ahi", "detenerse", "" },
        { "Alex, entra al aula Info 6", "moverse", "", false },
        { "Arnold, acercate al laboratorio D", "moverse", "", false },
    };
    bool unscriptedOk = true;
    for (const auto& item : unscripted)
    {
        const auto outcome = evaluateTranscript(item.text, item, nav, sim, ctx, "joserh");
        const bool ok = item.accept ? outcome.executed && outcome.predictedIntent == item.intent &&
                                      (item.target.empty() || outcome.predictedTarget == item.target)
                                    : !outcome.executed;
        std::cout << (ok ? "  [OK frase nueva] " : "  [FAIL frase nueva] ") << item.text
                  << " -> " << outcome.predictedIntent << " [" << outcome.predictedTarget << "] " << outcome.code << "\n";
        unscriptedOk = unscriptedOk && ok;
    }

    const bool pass = unscriptedOk && routesOk && variantsOk && capOk && stats.intentAccuracy() >= 0.9f && stats.successRate() >= 0.9f && stats.rejectionRate() >= 0.9f && stats.falseAccept == 0;
    std::cout << (pass ? "\nTEST_VOICE_COMMANDS: TODAS LAS PRUEBAS PASARON\n" : "\nTEST_VOICE_COMMANDS: HAY FALLOS\n");
    return pass ? 0 : 1;
}
