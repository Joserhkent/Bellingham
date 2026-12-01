#include "SocialChat.h"

#include "../nav/Avatar.h"
#include "../voice/TextToSpeech.h"

#include <algorithm>
#include <cmath>

namespace app
{
namespace
{
    // Guiones cortos de pasillo. {A} = quien empieza, {B} = el otro (nombre de pila). 'who': 0 = A, 1 = B.
    struct Guion { std::vector<std::pair<int, const char*>> lineas; };
    const std::vector<Guion>& guiones()
    {
        static const std::vector<Guion> g = {
            { { { 0, "¡Hola, {B}! ¿Cómo vas con el informe?" }, { 1, "Hola, {A}. Ya casi termino la parte de la simulación." },
                { 0, "Bien. Después revisamos juntos las métricas de evacuación." } } },
            { { { 0, "{B}, ¿ya probaste las nuevas escaleras del modelo?" }, { 1, "Sí, ahora sí se pisa cada peldaño." },
                { 0, "Perfecto, eso le va a gustar al profesor." } } },
            { { { 0, "¡Buenas, {B}!" }, { 1, "¡Buenas, {A}! ¿Vamos al laboratorio del tercer piso?" },
                { 0, "Vamos, pero primero reviso la ruta de evacuación." } } },
            { { { 0, "Oye, {B}, recuerda que somos brigadistas." }, { 1, "Claro, si suena la alarma salimos al final." },
                { 0, "Exacto, primero que salgan todos." } } },
            { { { 0, "¿Qué tal, {B}?" }, { 1, "Todo bien, {A}. Midiendo el aula con la cinta." },
                { 0, "Anota bien las cotas, que deben ser las reales." } } },
        };
        return g;
    }

    std::string pila(const std::string& nombre)
    {
        const auto sp = nombre.find(' ');
        return sp == std::string::npos ? nombre : nombre.substr(0, sp);
    }

    std::string reemplazar(std::string s, const std::string& a, const std::string& b)
    {
        for (const auto& [k, v] : { std::pair<std::string, std::string>{ "{A}", a }, { "{B}", b } })
            for (size_t p = s.find(k); p != std::string::npos; p = s.find(k)) s.replace(p, k.size(), v);
        return s;
    }

    // Duración estimada de una frase en espeak (165 palabras/min ≈ 15 caracteres/s) + pausa de turno
    float duracion(const std::string& s) { return 0.9f + 0.068f * static_cast<float>(s.size()); }

    bool quieto(const SocialMember& m) { return glm::length(glm::vec2(m.velocity.x, m.velocity.z)) < 0.12f; }
    float distPlano(const SocialMember& a, const SocialMember& b)
    {
        if (std::abs(a.position.y - b.position.y) > 1.2f) return 1e9f;
        return glm::distance(glm::vec2(a.position.x, a.position.z), glm::vec2(b.position.x, b.position.z));
    }
}

void SocialChat::stop(std::vector<SocialMember>& team)
{
    (void)team;
    m_a = m_b = -1;
    m_script.clear();
    m_next = 0;
}

void SocialChat::begin(int a, int b, std::vector<SocialMember>& team, TextToSpeech* tts,
                       const std::function<void(const std::string&)>& subtitle)
{
    m_a = a;
    m_b = b;
    const auto& g = guiones()[static_cast<size_t>(m_scriptIndex++) % guiones().size()];
    m_script.clear();
    for (const auto& [who, text] : g.lineas)
        m_script.push_back({ who == 0 ? a : b, reemplazar(text, pila(team[a].name), pila(team[b].name)) });
    m_next = 0;
    m_lineTimer = 0.0f;
    // Saludo con la mano de los dos al empezar
    team[a].avatar->playGesture(AvatarGesture::Wave);
    team[b].avatar->playGesture(AvatarGesture::Wave, 1.4f);
    sayLine(team, tts, subtitle);
}

void SocialChat::sayLine(std::vector<SocialMember>& team, TextToSpeech* tts,
                         const std::function<void(const std::string&)>& subtitle)
{
    if (m_next >= m_script.size()) { stop(team); return; }
    const Line& l = m_script[m_next++];
    if (tts && tts->isReady()) tts->speak(l.text, team[l.who].key);
    if (subtitle) subtitle(pila(team[l.who].name) + ": " + l.text);
    m_lineTimer = duracion(l.text);
    // Desde la segunda frase, quien habla acompaña con las manos (la primera ya lleva el saludo)
    if (m_next > 1) team[l.who].avatar->playGesture(AvatarGesture::Talk, m_lineTimer - 0.4f);
}

bool SocialChat::startWithNearest(int who, std::vector<SocialMember>& team, TextToSpeech* tts,
                                  const std::function<void(const std::string&)>& subtitle)
{
    if (who < 0 || who >= static_cast<int>(team.size())) return false;
    int best = -1;
    float bd = 4.0f;
    for (int j = 0; j < static_cast<int>(team.size()); ++j)
    {
        if (j == who || !team[j].available) continue;
        const float d = distPlano(team[who], team[j]);
        if (d < bd) { bd = d; best = j; }
    }
    if (best < 0) return false;
    if (m_a >= 0) stop(team);
    begin(who, best, team, tts, subtitle);
    return true;
}

void SocialChat::update(float dt, std::vector<SocialMember>& team, TextToSpeech* tts, bool alarm,
                        const std::function<void(const std::string&)>& subtitle)
{
    if (alarm)
    {
        if (m_a >= 0)
        {
            if (tts) tts->cancel();
            stop(team);
        }
        if (!m_alarmAnnounced && !team.empty())
        {
            // Voz de brigada: el primer integrante disponible
            m_alarmAnnounced = true;
            for (auto& m : team)
            {
                if (!m.available) continue;
                const std::string t = "¡Alarma! Mantengan la calma y salgan por la ruta señalizada. Nosotros salimos al final.";
                if (tts && tts->isReady()) tts->speak(t, m.key);
                if (subtitle) subtitle(pila(m.name) + ": " + t);
                m.avatar->playGesture(AvatarGesture::Wave, 1.6f);
                break;
            }
        }
        return;
    }
    m_alarmAnnounced = false;

    // Conversación en curso (iniciada manualmente con [H]): se miran, y si uno se aleja se corta
    if (m_a >= 0)
    {
        SocialMember& A = team[m_a];
        SocialMember& B = team[m_b];
        if (!A.available || !B.available || distPlano(A, B) > 4.0f) { stop(team); return; }
        if (quieto(A)) A.avatar->faceTowards(B.position, 0.5f);
        if (quieto(B)) B.avatar->faceTowards(A.position, 0.5f);
        m_lineTimer -= dt;
        const bool vozLibre = !tts || !tts->isReady() || !tts->isSpeaking();
        if (m_lineTimer <= 0.0f && vozLibre) sayLine(team, tts, subtitle);
    }
}
}
