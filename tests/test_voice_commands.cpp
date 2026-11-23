// Corpus etiquetado -> intérprete local -> validador -> motor. Mide precisión por intención,
// tasa de éxito, tasa de rechazo correcto y matriz de confusión (requisito 9.5).
#include "app/CommandEval.h"
#include "core/Platform.h"
#include "voice/CommandSchema.h"

#include <filesystem>
#include <fstream>
#include <iostream>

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

    const bool pass = stats.intentAccuracy() >= 0.9f && stats.successRate() >= 0.9f && stats.rejectionRate() >= 0.9f && stats.falseAccept == 0;
    std::cout << (pass ? "\nTEST_VOICE_COMMANDS: TODAS LAS PRUEBAS PASARON\n" : "\nTEST_VOICE_COMMANDS: HAY FALLOS\n");
    return pass ? 0 : 1;
}
