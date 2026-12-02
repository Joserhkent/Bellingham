#pragma once

#include <glm/glm.hpp>
#include <string>
#include <vector>

class VoicePipeline;

// Consola multimodal (sección 9 del enunciado), anclada a la derecha bajo la vista cenital:
//  - a quién se le habla (selector de integrante con su color y estado);
//  - turno: pulsar-para-hablar / manos libres, etapa en curso, medidor del detector de voz;
//  - tarjeta del último comando: texto reconocido, intención, parámetros, validación, resultado y latencias (9.2);
//  - respuesta hablada con Repetir y Cancelar (9.3); entrada escrita = interfaz local para comandos críticos (9.5);
//  - pestañas: sincronía labial con/sin (9.3), registro de interacciones (9.2), privacidad y continuidad (9.5).
class VoicePanel
{
public:
    struct Member
    {
        std::string name;
        std::string key;      // identificador del TTS (quien habla)
        glm::vec3 color{1.0f};
        std::string state;
        bool speaking{false};
    };

    // Devuelve el índice del integrante elegido en el selector (-1 si no se cambió)
    int render(VoicePipeline& voice, const std::vector<Member>& members, int activeIndex, bool* open, bool focusPrivacy = false);

private:
    char m_text[256]{};
    bool m_pttHeldByButton{false};
};
