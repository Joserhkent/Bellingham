#pragma once

// Evaluación reproducible de la cadena interpretación -> validación -> ejecución sobre el motor real.
// La usan tests/test_voice_commands (texto) y tools/experiments/voice_eval (audio con hablantes y ruido).

#include "CommandExecutor.h"
#include "../sim/CrowdSimulator.h"
#include "../voice/CommandValidator.h"
#include "../voice/RuleInterpreter.h"

#include <map>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

struct CorpusItem
{
    std::string text;
    std::string intent;      // id canónico esperado ("desconocido" si no corresponde a ninguna)
    std::string target;      // id esperado del destino (opcional)
    bool accept{true};       // el sistema debe ejecutarla
    bool needsAlarm{false};
};

std::vector<CorpusItem> loadCorpus(const std::string& path);

struct EvalOutcome
{
    std::string predictedIntent;
    std::string predictedTarget;
    bool executed{false};
    std::string code;        // "ok" o código de rechazo
    std::string response;
    double nluMs{0.0};
    double execMs{0.0};
};

struct EvalStats
{
    int total{0};
    int intentCorrect{0};
    int shouldAccept{0}, accepted{0};         // éxito: debía ejecutarse y se ejecutó con intención y destino correctos
    int shouldReject{0}, rejectedOk{0};       // rechazo correcto
    int falseAccept{0};                       // se ejecutó algo que debía rechazarse
    std::map<std::string, std::map<std::string, int>> confusion;   // esperado -> predicho -> n
    std::vector<double> latencies;
    void add(const CorpusItem& item, const EvalOutcome& o, double latencyMs);
    nlohmann::json toJson() const;
    std::string confusionTable() const;
    float successRate() const { return shouldAccept ? float(accepted) / float(shouldAccept) : 0.0f; }
    float rejectionRate() const { return shouldReject ? float(rejectedOk) / float(shouldReject) : 0.0f; }
    float intentAccuracy() const { return total ? float(intentCorrect) / float(total) : 0.0f; }
};

std::vector<TeamMemberSpec> defaultTeam();
std::vector<std::pair<std::string, std::string>> teamNames(const std::vector<TeamMemberSpec>& team);

// Ejecuta una transcripción en un escenario recién cargado (estado idéntico para cada frase)
EvalOutcome evaluateTranscript(const std::string& transcript, const CorpusItem& item, NavMesh& nav, CrowdSimulator& sim,
                               const VoiceContext& ctx, const std::string& activeAgent);
