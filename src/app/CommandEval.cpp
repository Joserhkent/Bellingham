#include "CommandEval.h"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <sstream>

using json = nlohmann::json;

std::vector<CorpusItem> loadCorpus(const std::string& path)
{
    std::vector<CorpusItem> out;
    std::ifstream f(path);
    if (!f) return out;
    const json j = json::parse(f, nullptr, false);
    if (j.is_discarded() || !j.contains("frases")) return out;
    for (const auto& e : j["frases"])
    {
        CorpusItem c;
        c.text = e.value("texto", "");
        c.intent = e.value("intencion", "desconocido");
        c.target = e.value("destino", "");
        c.accept = e.value("aceptar", true);
        c.needsAlarm = e.value("requiere_alarma", false);
        out.push_back(c);
    }
    return out;
}

std::vector<TeamMemberSpec> defaultTeam()
{
    return {
        { "joserh", "Joserh Kent", "P3_LAB_C", { 0.10f, 0.85f, 0.70f }, 1.40f },
        { "jean", "Jean Pierre", "P3_SECRETARIA", { 0.95f, 0.55f, 0.15f }, 1.35f },
        { "joaquin", "Joaquin Charcape", "P3_SALA_REUNIONES_PROFESORES", { 0.85f, 0.30f, 0.85f }, 1.30f },
        { "alex", "Alex Velasquez", "P3_LAB_A", { 0.35f, 0.90f, 0.20f }, 1.38f },
        { "arnold", "Arnold Vasquez", "P3_AULA_INFO_5", { 0.95f, 0.85f, 0.20f }, 1.28f },
    };
}

std::vector<std::pair<std::string, std::string>> teamNames(const std::vector<TeamMemberSpec>& team)
{
    std::vector<std::pair<std::string, std::string>> v;
    for (const auto& t : team) v.emplace_back(t.key, t.name);
    return v;
}

EvalOutcome evaluateTranscript(const std::string& transcript, const CorpusItem& item, NavMesh& nav, CrowdSimulator& sim,
                               const VoiceContext& ctx, const std::string& activeAgent)
{
    ScenarioParams p = ScenarioParams::defaults(ScenarioType::Fire);
    p.agentCount = 20;
    p.startAlarmImmediately = false;
    sim.loadScenario(p);
    if (item.needsAlarm) sim.triggerAlarm();
    for (int i = 0; i < 25; ++i) sim.stepOnce();   // medio segundo: estado estable

    LightingControl lights;
    InspectRequest inspect;
    CommandExecutor exec(nav, sim, ctx, lights, inspect);
    CommandValidator validator(ctx);
    RuleInterpreter rules(ctx);

    EvalOutcome o;
    const Interpretation in = rules.interpret(transcript);
    o.nluMs = in.latencyMs;
    if (!in.commands.empty())
    {
        o.predictedIntent = intentId(in.commands.front().intent);
        o.predictedTarget = in.commands.front().target;
    }
    else
    {
        o.predictedIntent = "desconocido";
    }
    if (in.needsClarification) { o.code = "ambigua"; o.response = in.clarification; return o; }
    if (in.commands.empty()) { o.code = "desconocida"; return o; }

    const auto t0 = std::chrono::steady_clock::now();
    bool allOk = true;
    for (Command c : in.commands)
    {
        const ValidationResult v = validator.validate(c, activeAgent);
        if (!v.ok) { o.code = v.code; o.response = v.reason; allOk = false; break; }
        const ExecResult r = exec.execute(c, activeAgent);
        o.response += (o.response.empty() ? "" : " ") + r.response;
        if (!r.ok) { o.code = r.code; allOk = false; break; }
    }
    o.execMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    o.executed = allOk;
    if (allOk) o.code = "ok";
    return o;
}

void EvalStats::add(const CorpusItem& item, const EvalOutcome& o, double latencyMs)
{
    total++;
    const bool intentOk = o.predictedIntent == item.intent;
    if (intentOk) intentCorrect++;
    confusion[item.intent][o.predictedIntent]++;
    if (item.accept)
    {
        shouldAccept++;
        const bool targetOk = item.target.empty() || o.predictedTarget == item.target;
        if (o.executed && intentOk && targetOk) accepted++;
    }
    else
    {
        shouldReject++;
        if (!o.executed) rejectedOk++;
        else falseAccept++;
    }
    latencies.push_back(latencyMs);
}

json EvalStats::toJson() const
{
    std::vector<double> l = latencies;
    std::sort(l.begin(), l.end());
    auto pct = [&](double q) { return l.empty() ? 0.0 : l[std::min(l.size() - 1, static_cast<size_t>(q * static_cast<double>(l.size())))]; };
    double mean = 0.0;
    for (double x : l) mean += x;
    if (!l.empty()) mean /= static_cast<double>(l.size());
    return { { "frases", total },
             { "precision_intencion", intentAccuracy() },
             { "tasa_exito", successRate() },
             { "tasa_rechazo_correcto", rejectionRate() },
             { "aceptaciones_indebidas", falseAccept },
             { "latencia_media_ms", mean },
             { "latencia_p50_ms", pct(0.5) },
             { "latencia_p90_ms", pct(0.9) },
             { "matriz_confusion", confusion } };
}

std::string EvalStats::confusionTable() const
{
    std::vector<std::string> labels;
    for (int i = 0; i < kCanonicalIntentCount; ++i) labels.push_back(intentId(static_cast<Intent>(i)));
    labels.push_back(intentId(Intent::SimularEmergencia));   // acción de operador (prueba final)
    labels.push_back("desconocido");
    std::ostringstream ss;
    ss << std::setw(17) << "esperado\\pred";
    for (const auto& l : labels) ss << std::setw(5) << l.substr(0, 4);
    ss << "\n";
    for (const auto& row : labels)
    {
        auto it = confusion.find(row);
        if (it == confusion.end()) continue;
        ss << std::setw(17) << row;
        for (const auto& col : labels)
        {
            auto c = it->second.find(col);
            ss << std::setw(5) << (c == it->second.end() ? 0 : c->second);
        }
        ss << "\n";
    }
    return ss.str();
}
