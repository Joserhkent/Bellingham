#include "CommandValidator.h"

#include <algorithm>
#include <iterator>

namespace
{
    ValidationResult fail(const std::string& code, const std::string& reason) { return { false, code, reason }; }
}

ValidationResult CommandValidator::validate(Command& c, const std::string& activeAgent) const
{
    if (c.intent == Intent::Desconocido) return fail("esquema", "No reconoci ninguna de las diez ordenes permitidas.");
    if (c.intent == Intent::Repetir) return { true, "ok", "" };

    // Permisos por categoría
    switch (c.intent)
    {
    case Intent::Moverse: case Intent::Detenerse: case Intent::Seguir: case Intent::Cancelar:
        if (!permissions.controlAgents) return fail("permiso", "El control de integrantes esta deshabilitado en este modo.");
        break;
    case Intent::BloquearRuta: case Intent::ActivarLuces: case Intent::SimularEmergencia:
        if (!permissions.controlEnvironment) return fail("permiso", "El control del entorno esta deshabilitado en este modo.");
        break;
    case Intent::Evacuar:
        if (!permissions.orderEvacuation) return fail("permiso", "No tiene permiso para ordenar una evacuacion.");
        break;
    default:
        if (!permissions.allowQueries) return fail("permiso", "Las consultas estan deshabilitadas.");
        break;
    }

    // Integrantes: deben existir en el catálogo; vacío = integrante activo (salvo evacuar = todos)
    for (const auto& a : c.agents)
        if (!m_ctx.find(TargetKind::Agent, a)) return fail("catalogo", "No existe el integrante '" + a + "'.");
    std::sort(c.agents.begin(), c.agents.end());
    c.agents.erase(std::unique(c.agents.begin(), c.agents.end()), c.agents.end());
    if (std::find(c.agents.begin(), c.agents.end(), "todos") != c.agents.end()) c.agents = { "todos" };
    if (c.agents.empty())
    {
        if (c.intent == Intent::Evacuar) c.agents = { "todos" };
        else if (c.intent == Intent::Moverse || c.intent == Intent::Detenerse || c.intent == Intent::Seguir || c.intent == Intent::Cancelar)
        {
            if (activeAgent.empty()) return fail("incompleta", "¿A que integrante se refiere?");
            c.agents = { activeAgent };
        }
    }

    // Destinos: el id debe existir y el tipo debe ser coherente con la intención
    auto checkTarget = [&](TargetKind k, const std::string& id) -> ValidationResult {
        if (id.empty()) return { true, "ok", "" };
        if (k == TargetKind::Floor)
        {
            if (id != "1" && id != "2" && id != "3") return fail("catalogo", "El pabellon solo tiene pisos 1, 2 y 3.");
            return { true, "ok", "" };
        }
        if (k == TargetKind::Door) return { true, "ok", "" };
        // Ids dinámicos: los resuelve el ejecutor contra el estado actual del motor (segunda barrera)
        if (!id.empty() && id[0] == '@')
        {
            const bool ok = (id == "@mas_alejado" || id == "@yo" || id == "@mayor_riesgo") ? k == TargetKind::Agent
                          : id.rfind("@cercano:", 0) == 0 ? k == TargetKind::Room
                          : id == "@generica" ? (k == TargetKind::Stair || k == TargetKind::Exit) : false;
            if (!ok) return fail("catalogo", "Referencia '" + id + "' no valida para ese tipo de destino.");
            return { true, "ok", "" };
        }
        if (!m_ctx.find(k, id)) return fail("catalogo", "No existe '" + id + "' en el modelo del edificio.");
        return { true, "ok", "" };
    };
    if (auto r = checkTarget(c.targetKind, c.target); !r.ok) return r;
    if (auto r = checkTarget(c.targetKindB, c.targetB); !r.ok) return r;
    if (auto r = checkTarget(c.originKind, c.origin); !r.ok) return r;
    static const char* kQueries[] = { "", "riesgo", "sin_ruta", "visibilidad", "verificar_salida", "explicar", "orden_anterior" };
    if (std::find(std::begin(kQueries), std::end(kQueries), c.query) == std::end(kQueries))
        return fail("esquema", "Consulta '" + c.query + "' no permitida.");
    if (c.floor < 0 || c.floor > 3) return fail("catalogo", "El pabellon solo tiene pisos 1, 2 y 3.");

    switch (c.intent)
    {
    case Intent::Moverse:
        if (c.target.empty()) return fail("incompleta", "¿A donde debe ir?");
        if (c.targetKind == TargetKind::Stair)
            return fail("incompleta", "Una escalera no es un destino; indique un ambiente, una salida o un piso.");
        break;
    case Intent::Seguir:
        if (c.targetKind != TargetKind::Agent || c.target.empty() || c.target == "todos")
            return fail("incompleta", "¿A quien debe seguir?");
        if (std::find(c.agents.begin(), c.agents.end(), c.target) != c.agents.end() && c.agents.size() == 1)
            return fail("precondicion", "Un integrante no puede seguirse a si mismo.");
        break;
    case Intent::Localizar:
        if (c.target.empty() && c.agents.empty()) return fail("incompleta", "¿A quien o que desea localizar?");
        break;
    case Intent::Inspeccionar:
        if (c.target.empty() && c.agents.empty()) return fail("incompleta", "¿Que desea inspeccionar?");
        break;
    case Intent::BloquearRuta:
        if (c.target.empty()) return fail("incompleta", "¿Que ruta desea bloquear? Por ejemplo: la escalera posterior.");
        if (c.targetKind == TargetKind::Agent || c.targetKind == TargetKind::Floor)
            return fail("esquema", "Solo se pueden bloquear escaleras, salidas o accesos a ambientes.");
        break;
    case Intent::SimularEmergencia:
        if (c.scenario != "incendio" && c.scenario != "sismo") return fail("incompleta", "¿Que emergencia simulo: incendio o sismo?");
        if (c.scenario == "incendio" && c.target.empty())
            return fail("incompleta", "¿Donde se inicia el incendio? Indique un ambiente, una salida o una escalera.");
        if (c.targetKind == TargetKind::Agent || c.targetKind == TargetKind::Hazard)
            return fail("esquema", "El incendio se ubica en un ambiente, una salida o una escalera.");
        break;
    case Intent::Evacuar:
        if (!c.target.empty() && c.targetKind != TargetKind::Exit)
            return fail("esquema", "Para evacuar indique una salida o deje que el sistema elija la mas cercana.");
        break;
    default:
        break;
    }
    return { true, "ok", "" };
}
