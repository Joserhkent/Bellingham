// Sincronía labial (requisito 9.4): ≥ 6 visemas distintos, interpolación sin saltos, modo apagado,
// y alineación de la pista de fonemas de espeak-ng con la duración real del audio sintetizado.
#include "core/Platform.h"
#include "voice/TextToSpeech.h"
#include "voice/Visemes.h"

#include <cmath>
#include <iostream>
#include <set>

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { std::cout << "  [FAIL] " << msg << "\n"; ++fails; } else std::cout << "  [OK]   " << msg << "\n"; } while (0)

int main()
{
    grafik::enterProjectRoot();

    // 1. Mapeo fonema -> visema: cubre las 10 categorías
    std::set<int> mapped;
    for (const char* ph : { "a", "e", "i", "o", "u", "m", "b", "p", "f", "t", "s", "n", "l", "r", "k", "g", "x", "tS", "_" })
        mapped.insert(static_cast<int>(visemeForPhoneme(ph)));
    CHECK(mapped.size() >= 6, "fonemas del espanol cubren " + std::to_string(mapped.size()) + " visemas (>= 6)");

    // 2. Pesos de morph distintos por visema (los 7 shape keys se usan)
    std::set<int> usedMorph;
    for (int v = 1; v < static_cast<int>(Viseme::Count); ++v)
    {
        const auto w = morphWeightsFor(static_cast<Viseme>(v));
        for (int k = 0; k < 7; ++k) if (w[k] > 0.3f) usedMorph.insert(k);
    }
    CHECK(usedMorph.size() == 7, "los 7 shape keys del avatar participan");
    const auto rest = morphWeightsFor(Viseme::Rest);
    float restSum = 0.0f;
    for (float x : rest) restSum += x;
    CHECK(restSum < 1e-4f, "visema de reposo = boca cerrada (pesos nulos)");

    // 3. Síntesis real con espeak-ng y pista de fonemas
    TextToSpeech tts;
    if (!tts.init())
    {
        std::cout << "  [SKIP] espeak-ng no disponible: " << tts.lastError() << "\n";
        return fails ? 1 : 0;
    }
    TextToSpeech::Utterance u;
    const bool ok = tts.synthesize("Jean, ve al laboratorio de computo B por la escalera principal.", {}, u);
    CHECK(ok && !u.pcm.empty(), "sintesis de una frase en espanol");
    if (!ok) return 1;
    const double audioMs = 1000.0 * static_cast<double>(u.pcm.size()) / tts.sampleRate();
    CHECK(std::abs(audioMs - u.durationMs) < 5.0, "duracion de la pista = duracion del audio");
    CHECK(!u.phonemes.empty() && u.phonemes.back().startMs <= audioMs, "eventos de fonema dentro del audio");
    bool monotonic = true;
    for (size_t i = 1; i < u.phonemes.size(); ++i) monotonic &= u.phonemes[i].startMs >= u.phonemes[i - 1].startMs;
    CHECK(monotonic, "marcas de tiempo monotonas");

    VisemeTrack track;
    track.setFromPhonemes(u.phonemes, u.durationMs);
    std::set<int> seen;
    float maxJump = 0.0f;
    MorphWeights prev = track.sample(0.0);
    for (double t = 0.0; t <= u.durationMs; t += 1.0)
    {
        seen.insert(static_cast<int>(track.dominantAt(t)));
        const auto w = track.sample(t);
        for (int k = 0; k < 7; ++k) maxJump = std::max(maxJump, std::abs(w[k] - prev[k]));
        prev = w;
    }
    CHECK(seen.size() >= 6, "la frase produce " + std::to_string(seen.size()) + " visemas distintos (>= 6)");
    // Fundido de 45 ms: el cambio máximo en 1 ms no debe superar ~0.1 (sin saltos de un fotograma)
    CHECK(maxJump < 0.1f, "interpolacion suave: salto maximo por ms = " + std::to_string(maxJump));
    const auto end = track.sample(u.durationMs + 200.0);
    float endSum = 0.0f;
    for (float x : end) endSum += x;
    CHECK(endSum < 1e-3f, "la boca vuelve a reposo al terminar");

    // 4. Línea base ingenua (para comparar en la evaluación) y modo apagado
    VisemeTrack naive;
    naive.setNaiveFromText("Jean, ve al laboratorio");
    CHECK(!naive.empty(), "pista ingenua por letra disponible como linea base");
    VisemeTrack off;
    const auto w0 = off.sample(100.0);
    float offSum = 0.0f;
    for (float x : w0) offSum += x;
    CHECK(offSum < 1e-4f, "sin pista (modo apagado) la boca queda en reposo");

    std::cout << (fails ? "\nTEST_VISEMES: HAY FALLOS\n" : "\nTEST_VISEMES: TODAS LAS PRUEBAS PASARON\n");
    return fails ? 1 : 0;
}
