#include "CommandSchema.h"

#include <sstream>

using json = nlohmann::json;

namespace
{
    struct IntentInfo { Intent intent; const char* id; const char* label; };
    const IntentInfo kIntents[] = {
        { Intent::Moverse, "moverse", "Moverse" },
        { Intent::Detenerse, "detenerse", "Detenerse" },
        { Intent::Seguir, "seguir", "Seguir" },
        { Intent::Inspeccionar, "inspeccionar", "Inspeccionar" },
        { Intent::Localizar, "localizar", "Localizar" },
        { Intent::Evacuar, "evacuar", "Evacuar" },
        { Intent::BloquearRuta, "bloquear_ruta", "Bloquear ruta" },
        { Intent::ActivarLuces, "activar_luces", "Activar luces" },
        { Intent::ConsultarEstado, "consultar_estado", "Consultar estado" },
        { Intent::CompararRutas, "comparar_rutas", "Comparar rutas" },
        { Intent::SimularEmergencia, "simular_emergencia", "Simular emergencia" },
        { Intent::Repetir, "repetir", "Repetir" },
        { Intent::Cancelar, "cancelar", "Cancelar" },
        { Intent::Desconocido, "desconocido", "Desconocido" },
    };
    const char* kKinds[] = { "ninguno", "ambiente", "salida", "escalera", "puerta", "integrante", "piso", "peligro" };
}

const char* intentId(Intent i)
{
    for (const auto& k : kIntents) if (k.intent == i) return k.id;
    return "desconocido";
}

const char* intentLabel(Intent i)
{
    for (const auto& k : kIntents) if (k.intent == i) return k.label;
    return "Desconocido";
}

Intent intentFromId(const std::string& id)
{
    for (const auto& k : kIntents) if (id == k.id) return k.intent;
    return Intent::Desconocido;
}

const char* targetKindId(TargetKind k) { return kKinds[static_cast<int>(k)]; }

TargetKind targetKindFromId(const std::string& id)
{
    for (int i = 0; i < 8; ++i) if (id == kKinds[i]) return static_cast<TargetKind>(i);
    return TargetKind::None;
}

json toJson(const Command& c)
{
    return json{
        { "intencion", intentId(c.intent) },
        { "integrantes", c.agents },
        { "tipo_destino", targetKindId(c.targetKind) },
        { "destino", c.target },
        { "tipo_destino_b", targetKindId(c.targetKindB) },
        { "destino_b", c.targetB },
        { "piso", c.floor },
        { "activar", c.enable },
        { "luces", c.lights },
        { "consulta", c.query },
        { "tipo_origen", targetKindId(c.originKind) },
        { "origen", c.origin },
        { "escenario", c.scenario },
        { "fragmento", c.span },
    };
}

json toJson(const Interpretation& in)
{
    json cmds = json::array();
    for (const auto& c : in.commands) cmds.push_back(toJson(c));
    return json{
        { "ordenes", cmds },
        { "fuente", in.source },
        { "modelo", in.model },
        { "confianza", in.confidence },
        { "requiere_aclaracion", in.needsClarification },
        { "aclaracion", in.clarification },
        { "error", in.error },
        { "latencia_ms", in.latencyMs },
    };
}

bool commandFromJson(const json& j, Command& out, std::string* error)
{
    try
    {
        out = Command{};
        out.intent = intentFromId(j.at("intencion").get<std::string>());
        if (j.contains("integrantes"))
            for (const auto& a : j["integrantes"]) out.agents.push_back(a.get<std::string>());
        out.targetKind = targetKindFromId(j.value("tipo_destino", "ninguno"));
        out.target = j.value("destino", "");
        out.targetKindB = targetKindFromId(j.value("tipo_destino_b", "ninguno"));
        out.targetB = j.value("destino_b", "");
        out.floor = j.value("piso", 0);
        out.enable = j.value("activar", true);
        out.lights = j.value("luces", "");
        out.query = j.value("consulta", "");
        out.originKind = targetKindFromId(j.value("tipo_origen", "ninguno"));
        out.origin = j.value("origen", "");
        out.scenario = j.value("escenario", "");
        out.span = j.value("fragmento", "");
        return true;
    }
    catch (const std::exception& e)
    {
        if (error) *error = std::string("orden con formato invalido: ") + e.what();
        return false;
    }
}

std::string describe(const Command& c)
{
    std::ostringstream ss;
    ss << intentId(c.intent) << "(";
    if (!c.agents.empty())
    {
        ss << "integrantes=";
        for (size_t i = 0; i < c.agents.size(); ++i) ss << (i ? "+" : "") << c.agents[i];
    }
    if (!c.target.empty()) ss << " " << targetKindId(c.targetKind) << "=" << c.target;
    if (!c.targetB.empty()) ss << " vs " << targetKindId(c.targetKindB) << "=" << c.targetB;
    if (c.floor > 0) ss << " piso=" << c.floor;
    if (c.intent == Intent::ActivarLuces) ss << " luces=" << (c.lights.empty() ? "normal" : c.lights) << (c.enable ? " on" : " off");
    if (c.intent == Intent::BloquearRuta) ss << (c.enable ? " bloquear" : " desbloquear");
    if (!c.query.empty()) ss << " consulta=" << c.query;
    if (!c.origin.empty()) ss << " desde " << targetKindId(c.originKind) << "=" << c.origin;
    if (!c.scenario.empty()) ss << " escenario=" << c.scenario;
    ss << ")";
    return ss.str();
}

json interpretationJsonSchema()
{
    json intents = json::array();
    for (const auto& k : kIntents) intents.push_back(k.id);
    json kinds = json::array();
    for (const char* k : kKinds) kinds.push_back(k);

    json command = {
        { "type", "object" },
        { "properties", {
            { "intencion", { { "type", "string" }, { "enum", intents } } },
            { "integrantes", { { "type", "array" }, { "items", { { "type", "string" } } } } },
            { "tipo_destino", { { "type", "string" }, { "enum", kinds } } },
            { "destino", { { "type", "string" } } },
            { "tipo_destino_b", { { "type", "string" }, { "enum", kinds } } },
            { "destino_b", { { "type", "string" } } },
            { "piso", { { "type", "integer" } } },
            { "activar", { { "type", "boolean" } } },
            { "luces", { { "type", "string" }, { "enum", { "", "emergencia", "normal", "linterna" } } } },
            { "consulta", { { "type", "string" }, { "enum", { "", "riesgo", "sin_ruta", "visibilidad", "verificar_salida", "explicar", "orden_anterior" } } } },
            { "tipo_origen", { { "type", "string" }, { "enum", kinds } } },
            { "origen", { { "type", "string" } } },
            { "escenario", { { "type", "string" }, { "enum", { "", "incendio", "sismo" } } } },
            { "fragmento", { { "type", "string" } } },
        } },
        { "required", { "intencion", "integrantes", "tipo_destino", "destino", "tipo_destino_b", "destino_b",
                        "piso", "activar", "luces", "consulta", "tipo_origen", "origen", "escenario", "fragmento" } },
        { "additionalProperties", false },
    };
    return {
        { "type", "object" },
        { "properties", {
            { "ordenes", { { "type", "array" }, { "items", command } } },
            { "confianza", { { "type", "number" } } },
            { "requiere_aclaracion", { { "type", "boolean" } } },
            { "aclaracion", { { "type", "string" } } },
        } },
        { "required", { "ordenes", "confianza", "requiere_aclaracion", "aclaracion" } },
        { "additionalProperties", false },
    };
}
