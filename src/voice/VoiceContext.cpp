#include "VoiceContext.h"
#include "../nav/NavMesh.h"

#include <algorithm>
#include <cctype>
#include <set>
#include <sstream>

std::string normalizeText(const std::string& s)
{
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i)
    {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c == 0xC3 && i + 1 < s.size())
        {
            const unsigned char d = static_cast<unsigned char>(s[++i]);
            switch (d)
            {
            case 0xA1: case 0x81: out += 'a'; break;   // á Á
            case 0xA9: case 0x89: out += 'e'; break;   // é É
            case 0xAD: case 0x8D: out += 'i'; break;   // í Í
            case 0xB3: case 0x93: out += 'o'; break;   // ó Ó
            case 0xBA: case 0x9A: case 0xBC: case 0x9C: out += 'u'; break;  // ú Ú ü Ü
            case 0xB1: case 0x91: out += 'n'; break;   // ñ Ñ
            default: out += ' '; break;
            }
            continue;
        }
        if (c == 0xC2 && i + 1 < s.size()) { ++i; out += ' '; continue; }   // ¿ ¡ « »
        if (c >= 0x80) { out += ' '; continue; }
        if (std::isalnum(c)) out += static_cast<char>(std::tolower(c));
        else out += ' ';
    }
    // Palabras numéricas -> dígitos
    static const std::pair<const char*, const char*> kNums[] = {
        { "uno", "1" }, { "una", "1" }, { "primer", "1" }, { "primero", "1" }, { "primera", "1" },
        { "dos", "2" }, { "segundo", "2" }, { "segunda", "2" },
        { "tres", "3" }, { "tercer", "3" }, { "tercero", "3" }, { "tercera", "3" },
        { "cuatro", "4" }, { "cuarto", "4" }, { "cinco", "5" }, { "quinto", "5" }, { "seis", "6" }, { "sexto", "6" },
    };
    std::istringstream ss(out);
    std::string w, res;
    while (ss >> w)
    {
        for (const auto& [word, digit] : kNums)
            if (w == word) { w = digit; break; }
        if (!res.empty()) res += ' ';
        res += w;
    }
    return res;
}

namespace
{
    void addUnique(std::vector<std::string>& v, const std::string& a)
    {
        const std::string n = normalizeText(a);
        if (!n.empty() && std::find(v.begin(), v.end(), n) == v.end()) v.push_back(n);
    }

    std::string titleCase(const std::string& upper)
    {
        std::string out;
        bool start = true;
        for (char c : upper)
        {
            out += start ? c : static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            start = (c == ' ' || c == '/');
        }
        return out;
    }
}

void VoiceContext::build(const NavMesh& nav, const std::vector<std::pair<std::string, std::string>>& members)
{
    agents.clear(); rooms.clear(); exits.clear(); stairs.clear(); hazards.clear();

    // Integrantes: alias de nombre, apellido y variantes frecuentes de Whisper
    const std::vector<std::pair<std::string, std::vector<std::string>>> extra = {
        { "joserh", { "joserh", "joser", "yoser", "josser", "jose", "joseph", "kent", "lider", "jefe" } },
        { "jean", { "jean pierre", "jean", "pierre", "yan pier", "jan pier", "llan" } },
        { "joaquin", { "joaquin", "charcape", "joaco" } },
        { "alex", { "alex", "alexis", "velasquez", "alex velasquez" } },
        { "arnold", { "arnold", "arnol", "vasquez", "arnold vasquez" } },
    };
    for (const auto& [key, name] : members)
    {
        EntityRef e{ TargetKind::Agent, key, name, 0, {} };
        addUnique(e.aliases, name);
        for (const auto& [k, al] : extra)
            if (k == key) for (const auto& a : al) addUnique(e.aliases, a);
        agents.push_back(e);
    }
    EntityRef all{ TargetKind::Agent, "todos", "todo el equipo", 0, {} };
    for (const char* a : { "todos", "todas", "todo el equipo", "el equipo", "ustedes", "todo el mundo", "todos ustedes" })
        addUnique(all.aliases, a);
    agents.push_back(all);

    // Ambientes: alias derivados del nombre real de rooms.json
    for (const auto& r : nav.rooms())
    {
        EntityRef e{ TargetKind::Room, r.id, titleCase(r.name), r.floor, {} };
        std::string name = normalizeText(r.name);
        std::vector<std::string> parts;
        std::stringstream ps(r.name);
        std::string part;
        while (std::getline(ps, part, '/')) parts.push_back(normalizeText(part));
        addUnique(e.aliases, name);
        for (const auto& p : parts) if (p != "fisica" && p != "modular") addUnique(e.aliases, p);
        auto replaceAll = [](std::string s, const std::string& a, const std::string& b) {
            size_t pos = 0;
            while ((pos = s.find(a, pos)) != std::string::npos) { s.replace(pos, a.size(), b); pos += b.size(); }
            return s;
        };
        const auto snapshot = e.aliases;
        for (const auto& a : snapshot)
        {
            addUnique(e.aliases, replaceAll(a, "lab ", "laboratorio "));
            addUnique(e.aliases, replaceAll(a, "info ", "informatica "));
            if (a.rfind("info ", 0) == 0) addUnique(e.aliases, "aula de informatica " + a.substr(5));
            addUnique(e.aliases, replaceAll(a, "aula info ", "info "));
            addUnique(e.aliases, replaceAll(replaceAll(a, "aula info ", "aula de informatica "), "info ", "informatica "));
            if (a.rfind("aula ", 0) == 0 && name.find("fisica") != std::string::npos)
            {
                addUnique(e.aliases, replaceAll(a, "aula ", "fisica "));
                addUnique(e.aliases, replaceAll(a, "aula ", "aula de fisica "));
            }
        }
        if (r.id == "P3_SALA_REUNIONES_PROFESORES") { addUnique(e.aliases, "sala de docentes"); addUnique(e.aliases, "profesores"); }
        if (r.id == "P3_SECRETARIA") { addUnique(e.aliases, "departamento"); addUnique(e.aliases, "departamento academico"); }
        if (r.id == "P3_DIRECCION_ESCUELA") addUnique(e.aliases, "direccion");
        if (r.id == "P1_LAB_D_ELECTRONICA") { addUnique(e.aliases, "electronica"); addUnique(e.aliases, "laboratorio de electronica"); }
        if (r.id == "P3_SALA_REUNIONES_PROFESORES") addUnique(e.aliases, "sala de profesores");
        rooms.push_back(e);
    }

    for (const auto& x : nav.exits())
    {
        EntityRef e{ TargetKind::Exit, x.id, x.name, nav.nodeFloor(x.nodeId), {} };
        if (x.id == "EXIT_P1_PRINCIPAL")
            for (const char* a : { "salida principal", "puerta principal", "entrada principal", "acceso principal", "ingreso principal", "puerta de ingreso", "salida oeste", "fachada principal", "frente" }) addUnique(e.aliases, a);
        if (x.id == "EXIT_P1_POSTERIOR")
            for (const char* a : { "salida posterior", "salida trasera", "puerta trasera", "salida de atras", "salida este", "parte de atras", "posterior" }) addUnique(e.aliases, a);
        if (x.id == "EXIT_P1_HALL_DERECHO")
            for (const char* a : { "hall derecho", "salida derecha", "salida del hall derecho", "salida sur" }) addUnique(e.aliases, a);
        if (x.id == "EXIT_P1_HALL_IZQUIERDO")
            for (const char* a : { "hall izquierdo", "salida izquierda", "salida del hall izquierdo", "salida norte" }) addUnique(e.aliases, a);
        if (x.id == "EXIT_P2_PUENTE")
            for (const char* a : { "puente", "puente aereo", "pasarela" }) addUnique(e.aliases, a);
        exits.push_back(e);
    }

    EntityRef s0{ TargetKind::Stair, "ESCALERA_PRINCIPAL", "escalera principal (oeste)", 0, {} };
    for (const char* a : { "escalera principal", "escaleras principales", "escalera oeste", "escalera delantera", "escalera del frente" }) addUnique(s0.aliases, a);
    EntityRef s1{ TargetKind::Stair, "ESCALERA_POSTERIOR", "escalera posterior (este)", 0, {} };
    for (const char* a : { "escalera posterior", "escaleras posteriores", "escalera trasera", "escalera este", "escalera de atras", "escalera de servicio" }) addUnique(s1.aliases, a);
    stairs = { s0, s1 };

    EntityRef fire{ TargetKind::Hazard, "INCENDIO", "zona del incendio", 0, {} };
    for (const char* a : { "incendio", "fuego", "llamas", "humo", "zona del incendio", "derrumbe", "escombros" }) addUnique(fire.aliases, a);
    hazards = { fire };
}

const EntityRef* VoiceContext::find(TargetKind kind, const std::string& id) const
{
    const std::vector<EntityRef>* list = nullptr;
    switch (kind)
    {
    case TargetKind::Agent: list = &agents; break;
    case TargetKind::Room: list = &rooms; break;
    case TargetKind::Exit: list = &exits; break;
    case TargetKind::Stair: list = &stairs; break;
    case TargetKind::Hazard: list = &hazards; break;
    default: return nullptr;
    }
    for (const auto& e : *list) if (e.id == id) return &e;
    return nullptr;
}

std::string VoiceContext::displayName(TargetKind kind, const std::string& id) const
{
    if (const EntityRef* e = find(kind, id))
    {
        if (kind == TargetKind::Room && e->floor > 0) return e->display + " (piso " + std::to_string(e->floor) + ")";
        return e->display;
    }
    if (kind == TargetKind::Floor) return "piso " + id;
    return id;
}

std::string VoiceContext::whisperPrompt() const
{
    // Frase natural corta: los prompts largos con listas inducen a Whisper a "rellenar" nombres
    return "Órdenes al equipo: Joserh, Jean Pierre, Joaquín, Alex y Arnold. Ve al laboratorio C, "
           "evacúen por la salida principal, bloquea la escalera posterior, enciende las luces de emergencia.";
}

std::string VoiceContext::catalogForLlm() const
{
    std::ostringstream ss;
    ss << "INTEGRANTES (id: nombre):\n";
    for (const auto& a : agents) ss << "- " << a.id << ": " << a.display << "\n";
    ss << "AMBIENTES (id: nombre, piso):\n";
    for (const auto& r : rooms) ss << "- " << r.id << ": " << r.display << ", piso " << r.floor << "\n";
    ss << "SALIDAS (id: nombre):\n";
    for (const auto& e : exits) ss << "- " << e.id << ": " << e.display << "\n";
    ss << "ESCALERAS (id: nombre):\n";
    for (const auto& s : stairs) ss << "- " << s.id << ": " << s.display << "\n";
    ss << "PELIGROS (id): INCENDIO\n";
    return ss.str();
}
