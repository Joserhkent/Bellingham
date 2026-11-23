#include "MetricsRecorder.h"
#include "CrowdAgent.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <numeric>

using json = nlohmann::json;

void MetricsRecorder::reset(const json& scenario)
{
    m_scenario = scenario;
    m_samples.clear();
    m_events.clear();
}

void MetricsRecorder::addEvent(float t, int agent, const std::string& name, const std::string& type, const std::string& detail)
{
    m_events.push_back({ t, agent, name, type, detail });
    if (m_events.size() > 20000) m_events.erase(m_events.begin(), m_events.begin() + 5000);
}

json MetricsRecorder::summary(const std::vector<CrowdAgent>& agents, float simTime, float alarmTime) const
{
    std::vector<float> times, dists;
    int evac = 0, incap = 0, waiting = 0, contacts = 0, wall = 0, replans = 0;
    std::map<std::string, int> perExit;
    float smoke = 0.0f;
    for (const auto& a : agents)
    {
        if (a.state == AgentState::Evacuated)
        {
            evac++;
            times.push_back(a.evacuationTime);
            dists.push_back(a.distanceTravelled);
            perExit[a.exitId]++;
        }
        if (a.state == AgentState::Incapacitated) incap++;
        if (a.state == AgentState::Wait) waiting++;
        contacts += a.agentContacts;
        wall += a.wallContacts;
        replans += a.replans;
        smoke += a.smokeExposure;
    }
    std::sort(times.begin(), times.end());
    auto pct = [&](float q) { return times.empty() ? 0.0f : times[std::min(times.size() - 1, static_cast<size_t>(q * static_cast<float>(times.size() - 1) + 0.5f))]; };
    const float meanT = times.empty() ? 0.0f : std::accumulate(times.begin(), times.end(), 0.0f) / static_cast<float>(times.size());
    const float meanD = dists.empty() ? 0.0f : std::accumulate(dists.begin(), dists.end(), 0.0f) / static_cast<float>(dists.size());
    float maxDensity = 0.0f;
    int maxCongested = 0;
    for (const auto& s : m_samples) { maxDensity = std::max(maxDensity, s.maxDensity); maxCongested = std::max(maxCongested, s.congestedCells); }
    return json{
        { "escenario", m_scenario },
        { "tiempo_simulado_s", simTime },
        { "alarma_s", alarmTime },
        { "agentes_total", agents.size() },
        { "evacuados", evac },
        { "incapacitados", incap },
        { "sin_ruta_esperando", waiting },
        { "tiempo_evacuacion_medio_s", meanT },
        { "tiempo_evacuacion_p50_s", pct(0.5f) },
        { "tiempo_evacuacion_p90_s", pct(0.9f) },
        { "tiempo_evacuacion_total_s", times.empty() ? 0.0f : times.back() },
        { "distancia_media_m", meanD },
        { "evacuados_por_salida", perExit },
        { "contactos_entre_agentes", contacts },
        { "contactos_con_muros", wall },
        { "replanificaciones", replans },
        { "densidad_max_p_m2", maxDensity },
        { "celdas_congestionadas_max", maxCongested },
        { "exposicion_humo_total", smoke },
    };
}

bool MetricsRecorder::exportTo(const std::string& dir, const std::vector<CrowdAgent>& agents, float simTime, float alarmTime) const
{
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    if (ec) return false;
    {
        std::ofstream f(dir + "/agentes.csv");
        f << "id,nombre,integrante,movilidad,ambiente_inicial,estado,salida,tiempo_evacuacion_s,distancia_m,"
             "longitud_planificada_m,replanificaciones,contactos_agentes,contactos_muros,exposicion_humo\n";
        for (const auto& a : agents)
            f << a.id << ",\"" << a.name << "\"," << (a.isTeamMember ? 1 : 0) << ","
              << (a.mobility == MobilityProfile::REDUCED ? "reducida" : "normal") << "," << a.homeRoom << ","
              << agentStateName(a.state) << "," << a.exitId << "," << a.evacuationTime << "," << a.distanceTravelled << ","
              << a.plannedLength << "," << a.replans << "," << a.agentContacts << "," << a.wallContacts << ","
              << a.smokeExposure << "\n";
    }
    {
        std::ofstream f(dir + "/serie_temporal.csv");
        f << "t_s,evacuados,evacuando,esperando,incapacitados,activos,velocidad_media_ms,densidad_max_p_m2,"
             "celdas_congestionadas,contactos_agentes,contactos_muros,replanificaciones\n";
        for (const auto& s : m_samples)
            f << s.t << "," << s.evacuated << "," << s.evacuating << "," << s.waiting << "," << s.incapacitated << ","
              << s.active << "," << s.meanSpeed << "," << s.maxDensity << "," << s.congestedCells << ","
              << s.agentContacts << "," << s.wallContacts << "," << s.replans << "\n";
    }
    {
        std::ofstream f(dir + "/eventos.csv");
        f << "t_s,agente,nombre,evento,detalle\n";
        for (const auto& e : m_events)
            f << e.t << "," << e.agent << ",\"" << e.name << "\"," << e.type << ",\"" << e.detail << "\"\n";
    }
    std::ofstream(dir + "/resumen.json") << summary(agents, simTime, alarmTime).dump(2) << "\n";
    return true;
}
