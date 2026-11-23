#pragma once

#include "CommandSchema.h"
#include "VoiceContext.h"

// Intérprete determinista en español, sin red: es el modo offline y el respaldo cuando la IA falla.
// Admite órdenes compuestas ("Joserh ve al lab C y luego inspecciona la sala de profesores").
class RuleInterpreter
{
public:
    explicit RuleInterpreter(const VoiceContext& ctx) : m_ctx(ctx) {}
    Interpretation interpret(const std::string& transcript) const;

private:
    struct Match
    {
        TargetKind kind{TargetKind::None};
        std::string id;
        size_t pos{0};
        size_t len{0};
    };
    std::vector<std::string> splitClauses(const std::string& norm) const;
    std::vector<Match> findEntities(const std::string& clause) const;
    Intent detectIntent(const std::string& clause, bool& enable, std::string& lights, bool& plural,
                        std::string& query, std::string& scenario) const;

    const VoiceContext& m_ctx;
};
