#pragma once

#include <nlohmann/json.hpp>
#include <string>
#include <vector>

// Las 10 intenciones canónicas del enunciado (9.2) + 2 metaintenciones locales de la interfaz.
enum class Intent
{
    Moverse,
    Detenerse,
    Seguir,
    Inspeccionar,
    Localizar,
    Evacuar,
    BloquearRuta,
    ActivarLuces,
    ConsultarEstado,
    CompararRutas,
    SimularEmergencia,   // acción de operador: iniciar un incendio/sismo en un lugar (prueba final del enunciado)
    Repetir,      // metaintención: repetir la última respuesta
    Cancelar,     // metaintención: cancelar el turno / la locución en curso
    Desconocido
};

constexpr int kCanonicalIntentCount = 10;
const char* intentId(Intent i);          // "moverse", "bloquear_ruta"...
const char* intentLabel(Intent i);       // "Moverse", "Bloquear ruta"...
Intent intentFromId(const std::string& id);

// Tipos de entidad que puede referenciar una orden
enum class TargetKind { None, Room, Exit, Stair, Door, Agent, Floor, Hazard };
const char* targetKindId(TargetKind k);
TargetKind targetKindFromId(const std::string& id);

struct Command
{
    Intent intent{Intent::Desconocido};
    std::vector<std::string> agents;       // claves de integrante ("joserh"...) o "todos"; vacío = integrante activo
    TargetKind targetKind{TargetKind::None};
    std::string target;                    // id de ambiente/salida/escalera/puerta/integrante
    TargetKind targetKindB{TargetKind::None};
    std::string targetB;                   // segundo destino (comparar rutas)
    int floor{0};                          // 1..3 cuando se menciona un piso
    bool enable{true};                     // encender/bloquear (true) vs apagar/desbloquear (false)
    std::string lights;                    // "emergencia" | "normal" | "linterna" (activar_luces)
    // Consulta calculada por el motor: "riesgo" (personas en mayor riesgo), "sin_ruta" (quiénes no pueden evacuar),
    // "visibilidad" (iluminación normal vs emergencia y humo), "verificar_salida" (¿está bloqueada?), "explicar"
    std::string query;
    TargetKind originKind{TargetKind::None};   // comparar rutas desde otro punto (destino anterior / integrante seguido)
    std::string origin;
    std::string scenario;                  // simular_emergencia: "incendio" | "sismo"
    // Ids dinámicos que resuelve el motor (segunda barrera): "@mas_alejado" (integrante más lejos de una salida),
    // "@yo" (el propio integrante), "@cercano:LAB" (ambiente de ese tipo más cercano), "@generica" (escalera sin especificar)
    std::string span;                      // fragmento de la transcripción que originó la orden
};

struct Interpretation
{
    std::vector<Command> commands;
    std::string source;                    // "claude" | "reglas"
    std::string model;
    float confidence{0.0f};
    bool needsClarification{false};
    std::string clarification;             // pregunta al usuario cuando la orden es ambigua
    std::string error;                     // fallo de la IA (red, cuota, timeout, rechazo)
    double latencyMs{0.0};
    bool ok() const { return !commands.empty() && !needsClarification; }
};

nlohmann::json toJson(const Command& c);
nlohmann::json toJson(const Interpretation& in);
bool commandFromJson(const nlohmann::json& j, Command& out, std::string* error = nullptr);
std::string describe(const Command& c);    // resumen legible para registro / interfaz

// JSON Schema estricto que se exige a la IA (structured outputs)
nlohmann::json interpretationJsonSchema();
