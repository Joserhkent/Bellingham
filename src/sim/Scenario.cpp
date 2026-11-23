#include "Scenario.h"
#include "../nav/NavMesh.h"

#include <algorithm>
#include <cmath>
#include <fstream>

using json = nlohmann::json;

const char* scenarioId(ScenarioType t)
{
    switch (t)
    {
    case ScenarioType::Normal: return "normal";
    case ScenarioType::Fire: return "incendio";
    case ScenarioType::Earthquake: return "sismo";
    case ScenarioType::Congestion: return "congestion";
    }
    return "normal";
}

const char* scenarioLabel(ScenarioType t)
{
    switch (t)
    {
    case ScenarioType::Normal: return "Normal (sin emergencia)";
    case ScenarioType::Fire: return "Incendio con perdida de visibilidad";
    case ScenarioType::Earthquake: return "Sismo con rutas bloqueadas";
    case ScenarioType::Congestion: return "Evacuacion con congestion y obstaculos dinamicos";
    }
    return "?";
}

ScenarioType scenarioFromId(const std::string& id)
{
    if (id == "incendio" || id == "fire") return ScenarioType::Fire;
    if (id == "sismo" || id == "earthquake") return ScenarioType::Earthquake;
    if (id == "congestion") return ScenarioType::Congestion;
    return ScenarioType::Normal;
}

ScenarioParams ScenarioParams::defaults(ScenarioType t)
{
    ScenarioParams p;
    p.type = t;
    switch (t)
    {
    case ScenarioType::Normal:
        p.startAlarmImmediately = false;
        break;
    case ScenarioType::Fire:
        p.agentCount = 60;
        break;
    case ScenarioType::Earthquake:
        p.agentCount = 60;
        p.preMovementMean = 3.0f;   // tras la sacudida
        break;
    case ScenarioType::Congestion:
        p.agentCount = 180;
        p.preMovementMean = 3.0f;
        p.preMovementStd = 1.5f;
        break;
    }
    return p;
}

json ScenarioParams::toJson() const
{
    return json{
        { "tipo", scenarioId(type) }, { "semilla", seed }, { "agentes", agentCount },
        { "fraccion_movilidad_reducida", reducedMobilityFraction },
        { "premovimiento_media_s", preMovementMean }, { "premovimiento_desv_s", preMovementStd },
        { "velocidad_media_ms", speedMean }, { "velocidad_desv_ms", speedStd },
        { "alarma_inmediata", startAlarmImmediately },
        { "incendio", { { "ambiente", fireRoom }, { "radio_inicial_m", fireInitialRadius }, { "propagacion_ms", fireSpreadRate },
                        { "radio_max_m", fireMaxRadius }, { "humo_ms", smokeSpreadRate }, { "humo_radio_max_m", smokeMaxRadius },
                        { "humo_vertical", smokeVerticalSpread }, { "factor_velocidad_humo", smokeSpeedFactor },
                        { "dosis_incapacitante", incapacitationDose } } },
        { "sismo", { { "duracion_s", shakeDuration }, { "amplitud_m", shakeAmplitude }, { "escalera_bloqueada", blockedStair },
                     { "escombros", debrisCount }, { "radio_escombro_m", debrisRadius }, { "corte_energia", powerOutage } } },
        { "congestion", { { "obstaculos_dinamicos", dynamicObstacleCount }, { "velocidad_obstaculo_ms", obstacleSpeed },
                          { "radio_obstaculo_m", obstacleRadius }, { "peso_densidad", densityCostWeight }, { "salida_cerrada", closedExit } } },
        { "paso_fijo_s", fixedDt }, { "tiempo_max_s", maxSimTime },
    };
}

ScenarioParams ScenarioParams::fromJson(const json& j)
{
    ScenarioParams p = defaults(scenarioFromId(j.value("tipo", "incendio")));
    p.seed = j.value("semilla", p.seed);
    p.agentCount = j.value("agentes", p.agentCount);
    p.reducedMobilityFraction = j.value("fraccion_movilidad_reducida", p.reducedMobilityFraction);
    p.preMovementMean = j.value("premovimiento_media_s", p.preMovementMean);
    p.preMovementStd = j.value("premovimiento_desv_s", p.preMovementStd);
    p.speedMean = j.value("velocidad_media_ms", p.speedMean);
    p.speedStd = j.value("velocidad_desv_ms", p.speedStd);
    p.startAlarmImmediately = j.value("alarma_inmediata", p.startAlarmImmediately);
    if (j.contains("incendio"))
    {
        const auto& f = j["incendio"];
        p.fireRoom = f.value("ambiente", p.fireRoom);
        p.fireInitialRadius = f.value("radio_inicial_m", p.fireInitialRadius);
        p.fireSpreadRate = f.value("propagacion_ms", p.fireSpreadRate);
        p.fireMaxRadius = f.value("radio_max_m", p.fireMaxRadius);
        p.smokeSpreadRate = f.value("humo_ms", p.smokeSpreadRate);
        p.smokeMaxRadius = f.value("humo_radio_max_m", p.smokeMaxRadius);
        p.smokeVerticalSpread = f.value("humo_vertical", p.smokeVerticalSpread);
        p.smokeSpeedFactor = f.value("factor_velocidad_humo", p.smokeSpeedFactor);
        p.incapacitationDose = f.value("dosis_incapacitante", p.incapacitationDose);
    }
    if (j.contains("sismo"))
    {
        const auto& s = j["sismo"];
        p.shakeDuration = s.value("duracion_s", p.shakeDuration);
        p.shakeAmplitude = s.value("amplitud_m", p.shakeAmplitude);
        p.blockedStair = s.value("escalera_bloqueada", p.blockedStair);
        p.debrisCount = s.value("escombros", p.debrisCount);
        p.debrisRadius = s.value("radio_escombro_m", p.debrisRadius);
        p.powerOutage = s.value("corte_energia", p.powerOutage);
    }
    if (j.contains("congestion"))
    {
        const auto& c = j["congestion"];
        p.dynamicObstacleCount = c.value("obstaculos_dinamicos", p.dynamicObstacleCount);
        p.obstacleSpeed = c.value("velocidad_obstaculo_ms", p.obstacleSpeed);
        p.obstacleRadius = c.value("radio_obstaculo_m", p.obstacleRadius);
        p.densityCostWeight = c.value("peso_densidad", p.densityCostWeight);
        p.closedExit = c.value("salida_cerrada", p.closedExit);
    }
    p.fixedDt = std::clamp(j.value("paso_fijo_s", p.fixedDt), 0.005f, 0.05f);
    p.maxSimTime = j.value("tiempo_max_s", p.maxSimTime);
    return p;
}

bool ScenarioParams::save(const std::string& path) const
{
    std::ofstream f(path);
    if (!f) return false;
    f << toJson().dump(2) << "\n";
    return true;
}

bool ScenarioParams::load(const std::string& path, ScenarioParams& out)
{
    std::ifstream f(path);
    if (!f) return false;
    try
    {
        json j;
        f >> j;
        out = fromJson(j);
        return true;
    }
    catch (...)
    {
        return false;
    }
}

float HazardState::smokeAt(const glm::vec3& p) const
{
    if (!fireActive || smokeRadius <= 0.0f) return 0.0f;
    const int fFloor = NavMesh::floorFromHeight(fireOrigin.y);
    const int pFloor = NavMesh::floorFromHeight(p.y);
    float vertical = 1.0f;
    if (pFloor != fFloor)
    {
        // El humo sube por las escaleras: invade primero el piso superior
        vertical = (pFloor > fFloor ? 1.0f : 0.4f) * smokeOtherFloors / static_cast<float>(std::abs(pFloor - fFloor));
        if (vertical <= 0.0f) return 0.0f;
    }
    const float d = glm::length(glm::vec2(p.x - fireOrigin.x, p.z - fireOrigin.z));
    if (d > smokeRadius) return 0.0f;
    // Perfil: denso cerca del foco, decae hacia el frente (capa de humo de un recinto)
    const float x = d / std::max(smokeRadius, 0.01f);
    return std::clamp((1.0f - x * x) * vertical, 0.0f, 1.0f);
}
