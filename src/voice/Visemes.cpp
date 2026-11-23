#include "Visemes.h"

#include <algorithm>
#include <cmath>

const char* const kMorphNames[7] = { "viseme_A", "viseme_E", "viseme_I", "viseme_O", "viseme_U", "viseme_MBP", "viseme_FV" };

const char* visemeName(Viseme v)
{
    switch (v)
    {
    case Viseme::Rest: return "Reposo";
    case Viseme::A: return "A";
    case Viseme::E: return "E";
    case Viseme::I: return "I";
    case Viseme::O: return "O";
    case Viseme::U: return "U";
    case Viseme::MBP: return "MBP";
    case Viseme::FV: return "FV";
    case Viseme::TDSN: return "TDSN";
    case Viseme::KGJ: return "KGJ";
    default: return "?";
    }
}

Viseme visemeForPhoneme(const std::string& ph)
{
    if (ph.empty() || ph == "_" || ph == "_:" || ph == "_!" || ph == "_^_" || ph == "||" || ph == "%") return Viseme::Rest;
    // eSpeak marca acento con ' o , al inicio; el primer carácter alfabético decide
    std::string p;
    for (char c : ph)
        if (c != '\'' && c != ',' && c != ':' && c != '#' && c != '-') p += c;
    if (p.empty()) return Viseme::Rest;
    const char c0 = p[0];

    if (p == "tS" || p == "dZ" || p == "J" || p == "j" || p == "jj") return Viseme::KGJ;
    switch (c0)
    {
    case 'a': case 'A': case '&': case '@': return Viseme::A;
    case 'e': case 'E': return Viseme::E;
    case 'i': case 'I': case 'y': return Viseme::I;
    case 'o': case 'O': return Viseme::O;
    case 'u': case 'U': case 'w': return Viseme::U;
    case 'm': case 'b': case 'p': case 'B': return Viseme::MBP;
    case 'f': case 'v': return Viseme::FV;
    case 't': case 'd': case 's': case 'z': case 'n': case 'l': case 'r': case 'R': case 'T': case 'D': case 'L':
        return Viseme::TDSN;
    case 'k': case 'g': case 'x': case 'G': case 'h': case 'N': case 'c': case 'C': return Viseme::KGJ;
    default: return Viseme::TDSN;
    }
}

MorphWeights morphWeightsFor(Viseme v)
{
    // Orden: A, E, I, O, U, MBP, FV
    switch (v)
    {
    case Viseme::A: return { 1.0f, 0, 0, 0, 0, 0, 0 };
    case Viseme::E: return { 0, 1.0f, 0, 0, 0, 0, 0 };
    case Viseme::I: return { 0, 0, 1.0f, 0, 0, 0, 0 };
    case Viseme::O: return { 0, 0, 0, 1.0f, 0, 0, 0 };
    case Viseme::U: return { 0, 0, 0, 0, 1.0f, 0, 0 };
    case Viseme::MBP: return { 0, 0, 0, 0, 0, 1.0f, 0 };
    case Viseme::FV: return { 0, 0, 0, 0, 0, 0, 1.0f };
    case Viseme::TDSN: return { 0.15f, 0.45f, 0.20f, 0, 0, 0, 0 };   // mandíbula semiabierta, dientes visibles
    case Viseme::KGJ: return { 0.35f, 0.25f, 0, 0, 0, 0, 0 };        // apertura media, labios neutros
    default: return { 0, 0, 0, 0, 0, 0, 0 };
    }
}

void VisemeTrack::setFromPhonemes(const std::vector<PhonemeEvent>& events, double durationMs)
{
    m_events = events;
    for (auto& e : m_events) e.viseme = visemeForPhoneme(e.phoneme);
    std::sort(m_events.begin(), m_events.end(), [](const PhonemeEvent& a, const PhonemeEvent& b) { return a.startMs < b.startMs; });
    m_durationMs = durationMs;
    if (!m_events.empty() && m_events.back().viseme != Viseme::Rest)
        m_events.push_back({ durationMs, "_", Viseme::Rest });
}

void VisemeTrack::setNaiveFromText(const std::string& text, double msPerChar)
{
    m_events.clear();
    double t = 0.0;
    for (unsigned char c : text)
    {
        if (c >= 0x80) continue;  // bytes UTF-8 de continuación
        std::string ph(1, static_cast<char>(std::tolower(c)));
        PhonemeEvent e{ t, ph, std::isalpha(c) ? visemeForPhoneme(ph) : Viseme::Rest };
        m_events.push_back(e);
        t += msPerChar;
    }
    m_events.push_back({ t, "_", Viseme::Rest });
    m_durationMs = t;
}

Viseme VisemeTrack::dominantAt(double tMs) const
{
    if (m_events.empty() || tMs < m_events.front().startMs) return Viseme::Rest;
    auto it = std::upper_bound(m_events.begin(), m_events.end(), tMs,
                               [](double t, const PhonemeEvent& e) { return t < e.startMs; });
    return std::prev(it)->viseme;
}

MorphWeights VisemeTrack::sample(double tMs, double blendMs) const
{
    // Coarticulación: la señal objetivo (visema constante por segmento de fonema) se convoluciona con
    // una ventana de Hann de ancho 'blendMs'. Se integra analíticamente, así que el resultado es continuo
    // y su pendiente está acotada aunque haya fonemas más cortos que la ventana; los labios anticipan
    // el fonema siguiente unos blendMs/2, como en el habla real.
    MorphWeights out{};
    if (m_events.empty()) return out;
    const double W = std::max(1.0, blendMs), h = 0.5 * W;
    if (tMs < m_events.front().startMs - h || tMs > m_durationMs + h) return out;
    const double kPi = 3.14159265358979;
    // Fracción acumulada del núcleo de Hann en x ∈ [-h, h]
    auto F = [&](double x) {
        x = std::clamp(x, -h, h);
        return (x + h) / W + std::sin(2.0 * kPi * x / W) / (2.0 * kPi);
    };
    auto first = std::upper_bound(m_events.begin(), m_events.end(), tMs - h,
                                  [](double t, const PhonemeEvent& e) { return t < e.startMs; });
    size_t i = first == m_events.begin() ? 0 : static_cast<size_t>(std::distance(m_events.begin(), first)) - 1;
    for (; i < m_events.size() && m_events[i].startMs <= tMs + h; ++i)
    {
        const double a = m_events[i].startMs;
        const double b = i + 1 < m_events.size() ? m_events[i + 1].startMs : m_durationMs;
        if (b <= a) continue;
        const float frac = static_cast<float>(F(b - tMs) - F(a - tMs));
        if (frac <= 0.0f) continue;
        const MorphWeights w = morphWeightsFor(m_events[i].viseme);
        for (size_t k = 0; k < out.size(); ++k) out[k] += w[k] * frac;
    }
    return out;
}
