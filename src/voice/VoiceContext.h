#pragma once

#include "CommandSchema.h"

#include <string>
#include <vector>

class NavMesh;

// Catálogo de entidades nombrables por voz, construido a partir de los datos reales del motor
// (ambientes y salidas de navigation_graph.json / rooms.json, integrantes del equipo, escaleras).
struct EntityRef
{
    TargetKind kind{TargetKind::None};
    std::string id;
    std::string display;                 // nombre que se pronuncia en las respuestas
    int floor{0};
    std::vector<std::string> aliases;    // formas normalizadas reconocibles
};

struct VoiceContext
{
    std::vector<EntityRef> agents;
    std::vector<EntityRef> rooms;
    std::vector<EntityRef> exits;
    std::vector<EntityRef> stairs;
    std::vector<EntityRef> hazards;      // "incendio", "fuego", "humo"

    void build(const NavMesh& nav, const std::vector<std::pair<std::string, std::string>>& members);
    const EntityRef* find(TargetKind kind, const std::string& id) const;
    std::string displayName(TargetKind kind, const std::string& id) const;
    std::string whisperPrompt() const;           // vocabulario para sesgar a Whisper
    std::string catalogForLlm() const;           // lista de ids válidos para la IA
};

// minúsculas, sin tildes, sin puntuación, espacios simples; números escritos -> dígitos
std::string normalizeText(const std::string& utf8);
