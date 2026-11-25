#pragma once

#include "CommandSchema.h"

#include <nlohmann/json.hpp>
#include <string>

struct ExecResult
{
    bool ok{false};
    std::string code;              // "ok" o el motivo de rechazo ("ruta", "peligro", "precondicion"...)
    std::string response;          // respuesta en español construida SOLO con datos del motor
    nlohmann::json facts;          // datos usados (para el registro)
};

// Quien ejecuta las órdenes ya validadas. La voz solo conoce esta interfaz; la implementa app/CommandExecutor.
class CommandTarget
{
public:
    virtual ~CommandTarget() = default;
    virtual ExecResult execute(const Command& c, const std::string& activeAgent) = 0;
    virtual std::string stateSummary(const std::string& activeAgent) const = 0;
};
