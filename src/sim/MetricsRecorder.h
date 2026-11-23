#pragma once

#include <string>
#include <vector>
#include <nlohmann/json.hpp>

struct CrowdAgent;

// Registro de métricas exigido por el enunciado (8): tiempos, distancias, rutas, congestión,
// colisiones y agentes evacuados. Se exporta a CSV/JSON para el informe.
class MetricsRecorder
{
public:
    struct Sample
    {
        float t;
        int evacuated, evacuating, waiting, incapacitated, active;
        float meanSpeed, maxDensity;
        int congestedCells, agentContacts, wallContacts, replans;
    };
    struct Event
    {
        float t;
        int agent;
        std::string name;
        std::string type;
        std::string detail;
    };

    void reset(const nlohmann::json& scenario);
    void addSample(const Sample& s) { m_samples.push_back(s); }
    void addEvent(float t, int agent, const std::string& name, const std::string& type, const std::string& detail);
    const std::vector<Event>& events() const { return m_events; }
    const std::vector<Sample>& samples() const { return m_samples; }

    nlohmann::json summary(const std::vector<CrowdAgent>& agents, float simTime, float alarmTime) const;
    // Escribe agentes.csv, serie_temporal.csv, eventos.csv y resumen.json en 'dir'
    bool exportTo(const std::string& dir, const std::vector<CrowdAgent>& agents, float simTime, float alarmTime) const;

private:
    nlohmann::json m_scenario;
    std::vector<Sample> m_samples;
    std::vector<Event> m_events;
};
