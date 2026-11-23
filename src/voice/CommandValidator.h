#pragma once

#include "CommandSchema.h"
#include "VoiceContext.h"

// Primera barrera (estática): esquema, catálogo y permisos. La segunda barrera (rutas, coordenadas,
// peligros y precondiciones del estado actual) la aplica CommandExecutor::check contra el motor.
struct Permissions
{
    bool controlAgents{true};       // moverse, detenerse, seguir
    bool controlEnvironment{true};  // bloquear rutas, luces
    bool orderEvacuation{true};     // evacuar
    bool allowQueries{true};        // localizar, inspeccionar, consultar, comparar
};

struct ValidationResult
{
    bool ok{false};
    std::string code;     // "ok", "esquema", "catalogo", "permiso", "ambigua", "incompleta"
    std::string reason;   // explicación en español para el usuario
};

class CommandValidator
{
public:
    explicit CommandValidator(const VoiceContext& ctx) : m_ctx(ctx) {}
    ValidationResult validate(Command& c, const std::string& activeAgent) const;   // completa valores por omisión
    Permissions permissions;

private:
    const VoiceContext& m_ctx;
};
