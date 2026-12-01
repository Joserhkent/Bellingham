#include "RuleInterpreter.h"

#include <algorithm>
#include <chrono>
#include <set>
#include <sstream>

namespace
{
    std::vector<std::string> words(const std::string& s)
    {
        std::istringstream ss(s);
        std::vector<std::string> w;
        std::string t;
        while (ss >> t) w.push_back(t);
        return w;
    }

    // Coincidencia por inicio de palabra: "evacu" encaja con "evacuen", "bloque" con "bloquea"
    bool has(const std::string& clause, std::initializer_list<const char*> keys)
    {
        const std::string padded = " " + clause + " ";
        for (const char* k : keys)
            if (padded.find(std::string(" ") + k) != std::string::npos) return true;
        return false;
    }

    const std::set<std::string> kVerbStarts = {
        "cancela", "cancelar", "repite", "repitelo", "compara", "comparar", "bloquea", "bloquear", "desbloquea",
        "cierra", "cierren", "abre", "habilita", "libera", "enciende", "enciendan", "prende", "apaga", "activa",
        "desactiva", "ilumina", "evacua", "evacuen", "evacuar", "salgan", "desalojen", "sigue", "sigan", "seguir",
        "acompana", "detente", "detenganse", "deten", "detener", "quedate", "espera", "esperen", "donde", "ubica",
        "localiza", "encuentra", "dime", "inspecciona", "revisa", "examina", "muestra", "muestrame", "enfoca",
        "mira", "observa", "ve", "vete", "vayan", "vaya", "anda", "dirigete", "dirijanse", "camina", "caminen",
        "muevete", "muevanse", "corre", "corran", "sube", "suban", "baja", "bajen", "regresa", "vuelve", "lleva",
        "entra", "entren", "cuantos", "cuantas", "reporta", "reportame", "informa", "luego", "despues", "entonces",
        "siguete", "manda", "mandale", "envia", "enviale", "sal", "para", "paren", "acercate",
        "simula", "simular", "verifica", "comprueba", "confirma", "busca", "calcula", "explica", "explicame",
        "identifica", "justifica", "chequea",
    };
    // Palabras que pueden preceder al verbo sin ser un nombre ("por favor ve...", "oye, detente")
    const std::set<std::string> kLeadIns = {
        "por", "favor", "porfa", "porfavor", "oye", "hey", "ahora", "ya", "bueno", "ok", "okay", "tu", "usted", "y", "e",
        "a", "que", "se", "no", "senor", "equipo", "todos", "todo", "alguien", "rapido", "urgente", "entonces", "luego",
    };
    const std::set<std::string> kPluralVerbs = {
        "vayan", "dirijanse", "caminen", "muevanse", "corran", "suban", "bajen", "detenganse", "detengan", "quietos",
        "quedense", "paren", "sigan", "esperen", "evacuen", "salgan", "desalojen", "entren", "regresen", "vuelvan",
    };

    // Tolerancia a errores del transcriptor: una palabra desconocida de 5+ letras a distancia de edición pequeña
    // (1, o 2 si tiene 7+ letras) de un verbo/sustantivo clave, con la misma inicial, se corrige a ese término.
    // Ejemplos reales de Whisper: "renisa" -> "revisa", "encuentale" -> "encuentra", "examiar" -> "examina".
    int editDistance(const std::string& a, const std::string& b)
    {
        std::vector<int> prev(b.size() + 1), cur(b.size() + 1);
        for (size_t j = 0; j <= b.size(); ++j) prev[j] = static_cast<int>(j);
        for (size_t i = 1; i <= a.size(); ++i)
        {
            cur[0] = static_cast<int>(i);
            for (size_t j = 1; j <= b.size(); ++j)
                cur[j] = std::min({ prev[j] + 1, cur[j - 1] + 1, prev[j - 1] + (a[i - 1] == b[j - 1] ? 0 : 1) });
            std::swap(prev, cur);
        }
        return prev[b.size()];
    }

    std::string correctKeywords(const std::string& norm)
    {
        static const std::set<std::string> kNouns = { "linterna", "evacuacion", "escalera", "laboratorio", "emergencia",
                                                      "posterior", "principal", "profesores", "salida", "ruta", "rutas" };
        std::string out;
        for (const auto& w : words(norm))
        {
            std::string best = w;
            if (w.size() >= 5 && !kVerbStarts.count(w) && !kNouns.count(w))
            {
                const int maxD = w.size() >= 7 ? 2 : 1;
                int bestD = maxD + 1;
                bool tie = false;
                for (const auto* vocab : { &kVerbStarts, &kNouns })
                    for (const auto& k : *vocab)
                    {
                        if (k.size() < 5 || k[0] != w[0]) continue;
                        const int d = editDistance(w, k);
                        if (d < bestD) { bestD = d; best = k; tie = false; }
                        else if (d == bestD && k != best) tie = true;
                    }
                if (bestD > maxD || tie) best = w;   // ambiguo o lejano: se deja como se oyó
            }
            out += (out.empty() ? "" : " ") + best;
        }
        return out;
    }
}

std::vector<std::string> RuleInterpreter::splitClauses(const std::string& norm) const
{
    std::set<std::string> agentFirst;
    for (const auto& a : m_ctx.agents)
        for (const auto& al : a.aliases) agentFirst.insert(words(al).front());

    const auto w = words(norm);
    std::vector<std::string> clauses;
    std::string cur;
    bool curHasVerb = false;
    auto flush = [&] {
        if (!cur.empty()) clauses.push_back(cur);
        cur.clear();
        curHasVerb = false;
    };
    for (size_t i = 0; i < w.size(); ++i)
    {
        const std::string& t = w[i];
        const std::string next = i + 1 < w.size() ? w[i + 1] : "";
        const bool connector = (t == "luego" || t == "despues" || t == "entonces" || t == "ademas") && curHasVerb;
        const bool andVerb = (t == "y" || t == "e") && (kVerbStarts.count(next) ||
                              (curHasVerb && agentFirst.count(next)));
        if (connector || andVerb)
        {
            flush();
            if (andVerb && (next == "luego" || next == "despues" || next == "entonces")) ++i;  // "y luego"
            continue;
        }
        if (kVerbStarts.count(t)) curHasVerb = true;
        cur += (cur.empty() ? "" : " ") + t;
    }
    flush();
    return clauses;
}

std::vector<RuleInterpreter::Match> RuleInterpreter::findEntities(const std::string& clause) const
{
    struct Cand { TargetKind kind; std::string id; std::string alias; };
    std::vector<Cand> cands;
    auto collect = [&](const std::vector<EntityRef>& list) {
        for (const auto& e : list)
            for (const auto& a : e.aliases) cands.push_back({ e.kind, e.id, a });
    };
    collect(m_ctx.agents);
    collect(m_ctx.rooms);
    collect(m_ctx.exits);
    collect(m_ctx.stairs);
    collect(m_ctx.hazards);
    std::stable_sort(cands.begin(), cands.end(), [](const Cand& a, const Cand& b) { return a.alias.size() > b.alias.size(); });

    const std::string padded = " " + clause + " ";
    std::vector<Match> out;
    std::vector<std::pair<size_t, size_t>> taken;
    for (const auto& c : cands)
    {
        const std::string needle = " " + c.alias + " ";
        size_t pos = padded.find(needle);
        while (pos != std::string::npos)
        {
            const size_t b = pos + 1, e = pos + 1 + c.alias.size();
            bool overlap = false;
            for (const auto& [tb, te] : taken)
                if (b < te && tb < e)
                {
                    // Misma frase exacta que otra entidad del mismo tipo: se conserva (ambigüedad real)
                    const bool samePhrase = (b == tb && e == te);
                    bool sameKind = false;
                    for (const auto& m : out) if (m.pos == b && m.len == c.alias.size() && m.kind == c.kind) sameKind = true;
                    if (!(samePhrase && sameKind)) overlap = true;
                }
            if (!overlap)
            {
                bool dup = false;
                for (const auto& m : out) if (m.id == c.id && m.kind == c.kind) dup = true;
                if (!dup) out.push_back({ c.kind, c.id, b, c.alias.size() });
                taken.emplace_back(b, e);
            }
            pos = padded.find(needle, pos + 1);
        }
    }
    std::sort(out.begin(), out.end(), [](const Match& a, const Match& b) { return a.pos < b.pos; });
    return out;
}

Intent RuleInterpreter::detectIntent(const std::string& c, bool& enable, std::string& lights, bool& plural,
                                     std::string& query, std::string& scenario) const
{
    enable = true;
    lights.clear();
    query.clear();
    scenario.clear();
    plural = false;
    for (const auto& w : words(c)) if (kPluralVerbs.count(w)) plural = true;

    // Acciones del operador y consultas calculadas (prueba final y comandos 9.4 del enunciado)
    const bool emergencyWord = has(c, { "incendio", "fuego", "sismo", "terremoto", "temblor" });
    if (emergencyWord && has(c, { "simul", "se ha producido", "se produjo", "se produce", "hay un", "inicia", "provoca",
                                  "declara", "ocurre", "ocurrio", "estalla", "genera", "crea un" }))
    {
        scenario = has(c, { "sismo", "terremoto", "temblor" }) ? "sismo" : "incendio";
        return Intent::SimularEmergencia;
    }
    if (has(c, { "cancela", "anula" }) && has(c, { "orden", "anterior", "lo que", "eso" }))
    {
        query = "orden_anterior";   // anula la orden del integrante (no solo el turno de voz en curso)
        return Intent::Cancelar;
    }
    if (has(c, { "mayor riesgo", "mas riesgo", "en riesgo", "riesgo", "mas vulnerable", "en peligro" }))
    {
        query = "riesgo";
        return Intent::ConsultarEstado;
    }
    if (has(c, { "no pueden evacuar", "no puede evacuar", "no podran evacuar", "no pueden salir", "no podran salir",
                 "sin ruta", "atrapad", "sin salida", "quedan encerrad" }))
    {
        query = "sin_ruta";
        return Intent::ConsultarEstado;
    }
    if (has(c, { "visibilidad", "se ve", "cuanto se ve", "que tan visible" }))
    {
        query = "visibilidad";
        return Intent::ConsultarEstado;
    }
    if (has(c, { "verifica", "comprueba", "confirma", "revisa si", "chequea", "mira si", "fijate si" }) &&
        has(c, { "bloquead", "libre", "disponible", "obstruid", "habilitad", "cerrad", "abierta", "despejad" }))
    {
        query = "verificar_salida";
        return Intent::CompararRutas;
    }
    if (has(c, { "explica", "explicame", "por que elegiste", "por que escogiste", "justifica", "tu decision", "por que" }))
    {
        query = "explicar";
        return Intent::CompararRutas;
    }
    if (has(c, { "ruta alternativa", "rutas alternativas", "busca una ruta", "busca otra ruta", "calcula rutas", "calcula la ruta",
                 "calcula una ruta", "calcula las rutas", "otra ruta", "camino alternativo" }))
        return Intent::CompararRutas;
    if (has(c, { "tu posicion", "posicion actual", "donde estas", "tu ubicacion", "donde te encuentras", "ubicacion actual" }))
    {
        query = "posicion";
        return Intent::Localizar;
    }
    if (has(c, { "de emergencia" }) && !has(c, { "salida", "escalera" }) &&
        has(c, { "activa", "enciende", "prende", "apaga", "desactiva", "pon " }))
    {
        enable = !has(c, { "apaga", "desactiva" });
        lights = "emergencia";
        return Intent::ActivarLuces;
    }

    if (has(c, { "cancela", "olvidalo", "olvida eso", "anula", "no importa" })) return Intent::Cancelar;
    if (has(c, { "repite", "repetir", "otra vez", "que dijiste", "no te escuche", "no escuche" })) return Intent::Repetir;
    if (has(c, { "compar", "cual ruta", "que ruta", "cual es la mejor", "cual es mejor", "cual salida es", "cual conviene",
                 "diferencia entre", "cual es mas corta", "cual es la mas corta", "rutas alternativas" }))
        return Intent::CompararRutas;
    if (has(c, { "bloque", "desbloque", "obstru", "clausur", "inhabilit", "cierra la", "cierra el", "cierren", "cerrar la",
                 "habilita", "libera la", "libera el", "abre la ruta", "abre la escalera", "abre la salida", "reabre" }))
    {
        enable = !has(c, { "desbloque", "habilita", "libera", "abre", "reabre" });
        return Intent::BloquearRuta;
    }
    if (has(c, { "luz", "luces", "ilumin", "linterna", "apagon", "lampara", "alumbrado" }))
    {
        enable = !has(c, { "apaga", "desactiva", "quita", "corta", "apagon" });
        lights = has(c, { "emergencia" }) ? "emergencia" : (has(c, { "linterna" }) ? "linterna" : "normal");
        return Intent::ActivarLuces;
    }
    if (has(c, { "cual es el estado", "estado de", "cuantos", "cuantas", "como va", "como vamos", "reporte", "situacion",
                 "resumen", "progreso", "faltan" }))
        return Intent::ConsultarEstado;
    if (has(c, { "evacu", "desaloj", "abandon", "salgan", "salir del edificio", "sal del edificio", "salga del", "fuera del edificio",
                 "sal por", "salgan por", "salir por", "salga por" }))
        return Intent::Evacuar;
    if (has(c, { "sigue a", "siga a", "sigan a", "seguir a", "siguete", "sigueme", "acompana a", "acompanen a", "ve con", "anda con", "ve detras", "detras de" }))
        return Intent::Seguir;
    if (has(c, { "detente", "detenganse", "detengan", "detener", "deten", "alto", "quieto", "quietos", "quedate", "quedense",
                 "no te muevas", "no se muevan", "frena", "stop", "espera", "esperen", "para ahi", "paren" }))
        return Intent::Detenerse;
    if (has(c, { "donde esta", "donde estan", "donde se encuentra", "donde queda", "ubica", "localiza",
                 "encuentra", "en que piso", "posicion de" }))
        return Intent::Localizar;
    if (has(c, { "estado", "cuantos", "cuantas", "como va", "como vamos", "reporte", "reporta", "situacion", "resumen",
                 "informe", "informa", "que esta pasando", "metricas", "progreso" }))
        return Intent::ConsultarEstado;
    if (has(c, { "inspecciona", "inspeccionar", "revisa", "revisar", "examina", "muestrame", "muestra", "enfoca", "mira",
                 "mirar", "observa", "camara", "vigila", "ver el", "ver la", "ver a" }))
        return Intent::Inspeccionar;
    if (has(c, { "ve a", "ve al", "ve hacia", "ve por", "vete", "vaya", "vayan", "anda", "dirig", "dirij", "camina", "caminen",
                 "muevete", "muevanse", "mover", "corre", "corran", "acercate", "ir a", "ir al", "sube", "suban", "baja",
                 "bajen", "regresa", "vuelve", "lleva", "entra", "entren", "manda", "envia" }))
        return Intent::Moverse;
    return Intent::Desconocido;
}

Interpretation RuleInterpreter::interpret(const std::string& transcript) const
{
    const auto t0 = std::chrono::steady_clock::now();
    Interpretation out;
    out.source = "reglas";
    out.model = "reglas-es v2";

    // Segmentar primero por la puntuación del transcriptor (comas, puntos) y luego por conectores
    std::vector<std::string> clauseList;
    {
        std::string seg;
        auto flushSeg = [&] {
            const std::string n = correctKeywords(normalizeText(seg));
            for (const auto& cl : splitClauses(n)) clauseList.push_back(cl);
            seg.clear();
        };
        for (char ch : transcript)
        {
            if (ch == ',' || ch == '.' || ch == ';' || ch == ':' || ch == '!' || ch == '?') flushSeg();
            else seg += ch;
        }
        flushSeg();
    }

    std::vector<std::string> inherited;
    std::string pendingVocative;
    float confSum = 0.0f;
    for (const auto& clause : clauseList)
    {
        Command cmd;
        cmd.span = clause;
        bool plural = false;
        std::string scenario;
        cmd.intent = detectIntent(clause, cmd.enable, cmd.lights, plural, cmd.query, scenario);
        cmd.scenario = scenario;
        if (cmd.query == "posicion") cmd.query.clear();   // no es una consulta del motor: localizar al propio integrante
        auto ents = findEntities(clause);

        // Piso mencionado: "piso 2", "segundo piso"
        const auto w = words(clause);
        for (size_t i = 0; i < w.size(); ++i)
        {
            if (w[i] == "piso" || w[i] == "nivel" || w[i] == "planta")
            {
                if (i + 1 < w.size() && w[i + 1].size() == 1 && std::isdigit(static_cast<unsigned char>(w[i + 1][0]))) cmd.floor = w[i + 1][0] - '0';
                else if (i > 0 && w[i - 1].size() == 1 && std::isdigit(static_cast<unsigned char>(w[i - 1][0]))) cmd.floor = w[i - 1][0] - '0';
            }
        }
        if (cmd.floor < 0 || cmd.floor > 3) cmd.floor = 0;

        // Separar integrantes (actores) de destinos
        std::vector<Match> agentsM, targets;
        for (const auto& m : ents) (m.kind == TargetKind::Agent ? agentsM : targets).push_back(m);

        // Ambientes repetidos en pisos 1 y 2: resolver con el piso mencionado o pedir aclaración
        std::vector<Match> rooms;
        for (const auto& m : targets) if (m.kind == TargetKind::Room) rooms.push_back(m);
        if (rooms.size() > 1)
        {
            std::vector<Match> filtered;
            for (const auto& m : rooms)
            {
                const EntityRef* e = m_ctx.find(TargetKind::Room, m.id);
                if (cmd.floor == 0 || (e && e->floor == cmd.floor)) filtered.push_back(m);
            }
            bool samePhrase = filtered.size() > 1;
            for (size_t i = 1; i < filtered.size(); ++i) samePhrase = samePhrase && filtered[i].pos == filtered[0].pos;
            if (samePhrase && cmd.intent != Intent::CompararRutas)
            {
                out.needsClarification = true;
                std::string opts;
                for (size_t i = 0; i < filtered.size(); ++i)
                    opts += (i ? (i + 1 == filtered.size() ? " o " : ", ") : "") + m_ctx.displayName(TargetKind::Room, filtered[i].id);
                out.clarification = "Hay varios ambientes con ese nombre: " + opts + ". ¿Cual de ellos?";
            }
            if (!filtered.empty())
            {
                targets.erase(std::remove_if(targets.begin(), targets.end(), [](const Match& m) { return m.kind == TargetKind::Room; }), targets.end());
                if (samePhrase) targets.push_back(filtered.front());
                else targets.insert(targets.end(), filtered.begin(), filtered.end());
                std::sort(targets.begin(), targets.end(), [](const Match& a, const Match& b) { return a.pos < b.pos; });
            }
        }

        // Cláusula que solo nombra integrantes ("Jean," antes de la orden): fija a quién va dirigida la siguiente
        if (cmd.intent == Intent::Desconocido && targets.empty() && !agentsM.empty() && w.size() <= agentsM.size() * 3)
        {
            inherited.clear();
            for (const auto& m : agentsM) inherited.push_back(m.id);
            continue;
        }
        // "Pedro, ve al laboratorio": vocativo suelto que no es integrante -> se revisa con la cláusula siguiente
        if (cmd.intent == Intent::Desconocido && ents.empty() && w.size() == 1 && w[0].size() >= 3 &&
            !kLeadIns.count(w[0]) && !kVerbStarts.count(w[0]))
        {
            pendingVocative = w[0];
            continue;
        }
        if (!pendingVocative.empty())
        {
            if (cmd.intent != Intent::Desconocido && cmd.intent != Intent::ConsultarEstado && cmd.intent != Intent::CompararRutas &&
                agentsM.empty() && !w.empty() && kVerbStarts.count(w[0]))
            {
                out.needsClarification = true;
                std::string names;
                for (size_t k = 0; k < m_ctx.agents.size(); ++k)
                    if (m_ctx.agents[k].id != "todos") names += (names.empty() ? "" : ", ") + m_ctx.agents[k].display;
                out.clarification = "No reconozco a '" + pendingVocative + "' como integrante del equipo. Los integrantes son: " + names + ".";
            }
            pendingVocative.clear();
        }

        if (cmd.intent == Intent::SimularEmergencia)
        {
            for (const auto& m : targets)
                if (m.kind != TargetKind::Hazard) { cmd.targetKind = m.kind; cmd.target = m.id; break; }
            if (cmd.target.empty() && has(clause, { "escalera" })) { cmd.targetKind = TargetKind::Stair; cmd.target = "@generica"; }
            if (cmd.target.empty() && has(clause, { "salida", "acceso", "entrada", "ingreso" })) { cmd.targetKind = TargetKind::Exit; cmd.target = "@generica"; }
            confSum += 0.9f;
            out.commands.push_back(cmd);
            continue;
        }

        if (cmd.intent == Intent::Localizar && has(clause, { "tu posicion", "posicion actual", "donde estas", "tu ubicacion",
                                                             "donde te encuentras", "ubicacion actual" }) && agentsM.empty())
        {
            cmd.targetKind = TargetKind::Agent;
            cmd.target = "@yo";
            if (!inherited.empty()) cmd.agents = inherited;
            confSum += 0.9f;
            out.commands.push_back(cmd);
            continue;
        }

        if (cmd.intent == Intent::Seguir || cmd.intent == Intent::Localizar)
        {
            // "Jean, sigue a Joserh": el integrante tras la palabra clave es el objetivo
            size_t kwPos = std::string::npos;
            for (const char* k : { "sigue a", "siga a", "sigan a", "seguir a", "acompana a", "acompanen a", "ve con", "anda con", "detras de",
                                   "donde esta", "donde estan", "donde se encuentra", "ubica", "localiza", "encuentra", "posicion de", "en que piso" })
            {
                const size_t p = clause.find(k);
                if (p != std::string::npos) { kwPos = p; break; }
            }
            std::vector<Match> actors, objs;
            for (const auto& m : agentsM) (kwPos != std::string::npos && m.pos > kwPos ? objs : actors).push_back(m);
            if (cmd.intent == Intent::Seguir && !objs.empty())
            {
                cmd.targetKind = TargetKind::Agent;
                cmd.target = objs.front().id;
            }
            if (cmd.intent == Intent::Seguir && objs.empty() && has(clause, { "mas alejado", "mas lejano", "mas lejos", "mas distante" }))
            {
                cmd.targetKind = TargetKind::Agent;
                cmd.target = "@mas_alejado";
            }
            if (cmd.intent == Intent::Localizar)
            {
                if (!objs.empty()) { cmd.targetKind = TargetKind::Agent; cmd.target = objs.front().id; objs.erase(objs.begin()); }
                else if (!actors.empty()) { cmd.targetKind = TargetKind::Agent; cmd.target = actors.front().id; actors.erase(actors.begin()); }
                else if (!targets.empty()) { cmd.targetKind = targets.front().kind; cmd.target = targets.front().id; }
                for (const auto& m : objs) cmd.agents.push_back(m.id);   // "donde estan Jean y Alex"
                for (const auto& m : actors) cmd.agents.push_back(m.id);
            }
            else
            {
                for (const auto& m : actors) cmd.agents.push_back(m.id);
            }
        }
        else
        {
            for (const auto& m : agentsM) cmd.agents.push_back(m.id);
            if (cmd.intent == Intent::Inspeccionar && targets.empty() && !cmd.agents.empty())
            {
                // "inspecciona a Arnold": el integrante es el objeto de la inspección
                cmd.targetKind = TargetKind::Agent;
                cmd.target = cmd.agents.back();
                cmd.agents.pop_back();
            }
            if (!targets.empty())
            {
                cmd.targetKind = targets[0].kind;
                cmd.target = targets[0].id;
            }
            if (targets.size() > 1)
            {
                cmd.targetKindB = targets[1].kind;
                cmd.targetB = targets[1].id;
            }
            if (cmd.target.empty() && cmd.floor > 0 && cmd.intent == Intent::Moverse)
            {
                cmd.targetKind = TargetKind::Floor;
                cmd.target = std::to_string(cmd.floor);
            }
            // "Dirigete al laboratorio" sin letra: el ambiente de ese tipo más cercano (lo resuelve el motor)
            if (cmd.target.empty() && cmd.intent == Intent::Moverse)
            {
                // solo si el tipo va sin calificativo ("al laboratorio", "al aula mas cercana"); "aula de fisica" es ambigua
                const std::string last = w.empty() ? "" : w.back();
                const bool bare = has(clause, { "mas cercan", "mas proxim" }) || last == "laboratorio" || last == "lab" ||
                                  last == "aula" || last == "salon";
                const char* type = !bare ? nullptr : has(clause, { "laboratorio", "lab" }) ? "LAB" : has(clause, { "aula", "salon" }) ? "AULA" : nullptr;
                if (type) { cmd.targetKind = TargetKind::Room; cmd.target = std::string("@cercano:") + type; }
            }
        }

        if (has(clause, { "escalera" }) &&
            (cmd.intent == Intent::Moverse || clause == "a las escalera" || clause == "a las escaleras"))
        {
            if (cmd.floor == 0 && has(clause, { "baja", "baje", "sube", "suba" }))
            {
                out.needsClarification = true;
                out.clarification = "¿A qué piso quieres ir? Por ejemplo: Joserh, baja al segundo piso.";
                continue;
            }
            cmd.intent = Intent::Moverse;
            if (cmd.target.empty())
            {
                cmd.targetKind = TargetKind::Stair;
                cmd.target = "@generica";
            }
        }

        if (cmd.agents.empty() && plural) cmd.agents.push_back("todos");
        if (cmd.agents.empty() && !inherited.empty() && cmd.intent != Intent::ConsultarEstado &&
            cmd.intent != Intent::ActivarLuces && cmd.intent != Intent::BloquearRuta && cmd.intent != Intent::CompararRutas)
            cmd.agents = inherited;
        if (!cmd.agents.empty()) inherited = cmd.agents;

        // "Pedro, ve al laboratorio": palabra antes del verbo que no es integrante ni muletilla -> no se asume el activo
        for (size_t i = 0; i + 1 < w.size(); ++i)
        {
            if (!kVerbStarts.count(w[i + 1])) continue;
            bool onlyLeadIns = true;
            for (size_t k = 0; k < i; ++k) if (!kLeadIns.count(w[k])) onlyLeadIns = false;
            if (!onlyLeadIns) break;   // la palabra no está en posición de vocativo ("apaga las luces principales, activa...")
            const std::string& cand = w[i];
            if (kLeadIns.count(cand) || kVerbStarts.count(cand) || cand.size() < 3) break;
            bool known = false;
            size_t candPos = 1;   // posición en " " + clause + " " (mismo sistema que Match::pos)
            for (size_t k = 0; k < i; ++k) candPos += w[k].size() + 1;
            for (const auto& m : ents) if (candPos >= m.pos && candPos < m.pos + m.len) known = true;
            if (!known && cmd.intent != Intent::ConsultarEstado && cmd.intent != Intent::CompararRutas)
            {
                out.needsClarification = true;
                std::string names;
                for (size_t k = 0; k < m_ctx.agents.size(); ++k)
                    if (m_ctx.agents[k].id != "todos")
                        names += (names.empty() ? "" : ", ") + m_ctx.agents[k].display;
                out.clarification = "No reconozco a '" + cand + "' como integrante del equipo. Los integrantes son: " + names + ".";
            }
            break;
        }

        if (cmd.intent == Intent::BloquearRuta && !cmd.targetB.empty())
        {
            // "bloquea la escalera principal y la posterior": dos órdenes que se validan por separado
            Command second = cmd;
            second.targetKind = cmd.targetKindB;
            second.target = cmd.targetB;
            second.targetKindB = TargetKind::None;
            second.targetB.clear();
            cmd.targetKindB = TargetKind::None;
            cmd.targetB.clear();
            out.commands.push_back(cmd);
            out.commands.push_back(second);
            confSum += 1.8f;
            continue;
        }

        if (cmd.intent == Intent::Desconocido)
        {
            // Cláusula sin verbo reconocible: si solo nombra un destino, se asume "moverse" con baja confianza
            if (!targets.empty() && (targets[0].kind == TargetKind::Room || targets[0].kind == TargetKind::Exit))
            {
                cmd.intent = Intent::Moverse;
                confSum += 0.45f;
            }
            else
            {
                continue;
            }
        }
        else
        {
            confSum += 0.9f;
        }
        out.commands.push_back(cmd);
    }

    // Encadenamiento: una comparación sin origen se calcula desde el destino de la orden anterior
    // ("dirigete al laboratorio, verifica si la salida esta bloqueada") o desde el integrante acompañado.
    for (size_t j = 0; j < out.commands.size(); ++j)
    {
        Command& cmp = out.commands[j];
        if (cmp.intent != Intent::CompararRutas || !cmp.origin.empty()) continue;
        for (size_t k = j; k-- > 0;)
        {
            const Command& prev = out.commands[k];
            if (prev.intent == Intent::Moverse && !prev.target.empty()) { cmp.originKind = prev.targetKind; cmp.origin = prev.target; break; }
            if (prev.intent == Intent::Seguir && !prev.target.empty()) { cmp.originKind = TargetKind::Agent; cmp.origin = prev.target; break; }
            if (prev.intent == Intent::ConsultarEstado && prev.query == "riesgo") { cmp.originKind = TargetKind::Agent; cmp.origin = "@mayor_riesgo"; break; }
            if (prev.intent == Intent::SimularEmergencia) break;
        }
        if (cmp.agents.empty() && j > 0) cmp.agents = out.commands[j - 1].agents;
    }
    // Comparaciones consecutivas ("verifica... y busca una ruta alternativa... explica"): una sola respuesta
    for (size_t j = 1; j < out.commands.size();)
    {
        Command& a = out.commands[j - 1];
        const Command& b = out.commands[j];
        if (a.intent == Intent::CompararRutas && b.intent == Intent::CompararRutas && a.target == b.target)
        {
            if (a.query.empty() || (a.query == "explicar" && b.query == "verificar_salida")) a.query = b.query;
            if (a.origin.empty()) { a.originKind = b.originKind; a.origin = b.origin; }
            a.span += " / " + b.span;
            out.commands.erase(out.commands.begin() + static_cast<long>(j));
            continue;
        }
        ++j;
    }

    if (out.commands.empty())
    {
        out.confidence = 0.0f;
        if (!out.needsClarification)
        {
            out.needsClarification = true;
            out.clarification = "No entendi la orden. Puede decir, por ejemplo: Joserh, ve al laboratorio C.";
        }
    }
    else
    {
        out.confidence = std::min(1.0f, confSum / static_cast<float>(out.commands.size()));
    }
    out.latencyMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    return out;
}
