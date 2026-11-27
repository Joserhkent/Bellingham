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

    const bool pass = variantsOk && capOk && stats.intentAccuracy() >= 0.9f && stats.successRate() >= 0.9f && stats.rejectionRate() >= 0.9f && stats.falseAccept == 0;
    std::cout << (pass ? "\nTEST_VOICE_COMMANDS: TODAS LAS PRUEBAS PASARON\n" : "\nTEST_VOICE_COMMANDS: HAY FALLOS\n");
    return pass ? 0 : 1;
}
