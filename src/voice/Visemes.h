#pragma once

#include <array>
#include <string>
#include <vector>

// Categorías de visema (≥ 6 exigidas por el enunciado 9.4). Se derivan de los fonemas que
// espeak-ng reporta con su marca de tiempo; no se usan intervalos fijos por carácter.
enum class Viseme : int
{
    Rest = 0,   // silencio / boca cerrada relajada
    A,          // a
    E,          // e
    I,          // i, y
    O,          // o
    U,          // u, w
    MBP,        // bilabiales: m b p (labios cerrados)
    FV,         // labiodental: f (v en español suena b)
    TDSN,       // dentales/alveolares: t d s z n l r
    KGJ,        // velares/palatales: k g x j ch ñ
    Count
};

const char* visemeName(Viseme v);

// Pesos sobre las 7 shape keys de los avatares (viseme_A, E, I, O, U, MBP, FV)
using MorphWeights = std::array<float, 7>;
extern const char* const kMorphNames[7];

struct PhonemeEvent
{
    double startMs{0.0};
    std::string phoneme;   // mnemónico eSpeak (p.ej. "a", "rr", "tS")
    Viseme viseme{Viseme::Rest};
};

Viseme visemeForPhoneme(const std::string& espeakPhoneme);
MorphWeights morphWeightsFor(Viseme v);

enum class LipSyncMode
{
    Off,          // sin sincronía labial (boca en reposo)
    Naive,        // línea base: un visema por letra cada 70 ms (lo que hacía la versión anterior)
    Phoneme       // eventos de fonema de espeak-ng + interpolación (versión evaluada)
};

class VisemeTrack
{
public:
    void clear() { m_events.clear(); m_durationMs = 0.0; }
    void setFromPhonemes(const std::vector<PhonemeEvent>& events, double durationMs);
    void setNaiveFromText(const std::string& text, double msPerChar = 70.0);
    bool empty() const { return m_events.empty(); }
    double durationMs() const { return m_durationMs; }
    const std::vector<PhonemeEvent>& events() const { return m_events; }

    // Muestra los pesos en t (ms desde el inicio del audio). Fundido coseno de 'blendMs'
    // entre visemas consecutivos para evitar saltos.
    MorphWeights sample(double tMs, double blendMs = 45.0) const;
    Viseme dominantAt(double tMs) const;

private:
    std::vector<PhonemeEvent> m_events;
    double m_durationMs{0.0};
};
