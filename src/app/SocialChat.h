#pragma once

// Vida social de los 5 integrantes:
//  - solo se conversa manualmente al acercarse (< 4 m) y presionar [H], por turnos con voz (espeak-ng), labios (visemas)
//    y gestos de las manos;
//  - con la alarma cortan la charla y uno de ellos da la voz de evacuación.
// Las frases salen por TextToSpeech con la clave del integrante, así la sincronía labial existente las anima.
#include <functional>
#include <map>
#include <string>
#include <vector>
#include <glm/glm.hpp>

class Avatar;
class TextToSpeech;

namespace app
{
    struct SocialMember
    {
        Avatar* avatar{nullptr};
        std::string key;      // "joserh", "jean"...
        std::string name;     // nombre completo
        glm::vec3 position{0.0f};
        glm::vec3 velocity{0.0f};
        bool available{true}; // false: evacuado, sentado en transición, etc.
    };

    class SocialChat
    {
    public:
        // subtitle(texto): subtítulo en pantalla ("Jean: ¡Hola, Joserh!")
        void update(float dt, std::vector<SocialMember>& team, TextToSpeech* tts, bool alarm,
                    const std::function<void(const std::string&)>& subtitle);
        // [H]: el integrante 'who' conversa con el más cercano (< 4 m). Devuelve false si no hay nadie cerca.
        bool startWithNearest(int who, std::vector<SocialMember>& team, TextToSpeech* tts,
                              const std::function<void(const std::string&)>& subtitle);
        bool chatting() const { return m_a >= 0; }

    private:
        struct Line { int who; std::string text; };
        void begin(int a, int b, std::vector<SocialMember>& team, TextToSpeech* tts, const std::function<void(const std::string&)>& subtitle);
        void sayLine(std::vector<SocialMember>& team, TextToSpeech* tts, const std::function<void(const std::string&)>& subtitle);
        void stop(std::vector<SocialMember>& team);

        std::vector<Line> m_script;
        size_t m_next{0};
        float m_lineTimer{0.0f};
        int m_a{-1}, m_b{-1};
        int m_scriptIndex{0};
        bool m_alarmAnnounced{false};
    };
}
