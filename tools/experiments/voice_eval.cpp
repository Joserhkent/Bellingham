#include <cstdlib>
// Evaluación de la cadena de voz completa con audio (requisito 9.2):
// audio -> Whisper -> intérprete -> validador -> motor, por hablante y nivel de ruido.
//
// Dos fuentes de audio:
//  1) Grabaciones reales (recomendado, lo que pide el enunciado): data/voz/<hablante>/<n>.wav, donde <n>
//     es el índice (0-based) de la frase en tests/data/voice_corpus.json. Se graban con la consola de voz
//     ("Guardar grabaciones") o con cualquier grabadora a 16 kHz mono.
//  2) Si no hay grabaciones: 3 voces sintéticas de espeak-ng (perfiles de tono/velocidad distintos).
//     ESTO NO SUSTITUYE A HABLANTES HUMANOS: solo sirve para comprobar la cadena y el efecto del ruido.
//
// Estructura de data/voz (ver docs/GUIONES_VOZ.md):
//   <hablante>/<n>.wav        guion fijo (bloque A), con 4 condiciones de ruido añadido
//   <hablante>/L<n>.wav       formulación libre (bloque B, tests/data/voice_libres.json)
//   <hablante>_ruido/<n>.wav  frases del guion grabadas con ruido real (bloque C), sin ruido añadido
//   <hablante>/info.txt       ficha del hablante (micrófono, lugar, fecha), se copia al informe
//
// Uso: voice_eval [--model ruta.bin] [--limit N] [--real data/voz] [--require-real] [--output results]
#include "app/CommandEval.h"
#include "core/Platform.h"
#include "voice/AudioUtil.h"
#include "voice/SpeechToText.h"
#include "voice/TextToSpeech.h"
#include "voice/VoiceContext.h"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>

namespace fs = std::filesystem;

int main(int argc, char** argv)
{
    grafik::enterProjectRoot();
    std::string model = "models/whisper/ggml-small-q5_1.bin", realDir = "data/voz";
    fs::path output = "results";
    int limit = 0;
    bool requireReal = false;
    for (int i = 1; i < argc; ++i)
    {
        const std::string a = argv[i];
        if (a == "--require-real") { requireReal = true; continue; }
        if (i + 1 >= argc || (a != "--model" && a != "--limit" && a != "--real" && a != "--output"))
        {
            std::cerr << "Argumento desconocido o incompleto: " << a << "\n";
            return 1;
        }
        const std::string value = argv[++i];
        if (a == "--model") model = value;
        else if (a == "--limit") limit = std::atoi(value.c_str());
        else if (a == "--real") realDir = value;
        else output = value;
    }
    if (!fs::exists(model)) model = "models/whisper/ggml-base-q5_1.bin";

    NavMesh nav;
    if (!nav.load("assets/data/navigation_graph.json", "assets/data/rooms.json")) return 1;
    const auto team = defaultTeam();
    CrowdSimulator sim;
    sim.init(&nav, team);
    VoiceContext ctx;
    ctx.build(nav, teamNames(team));
    auto corpus = loadCorpus("tests/data/voice_corpus.json");
    if (limit > 0 && static_cast<int>(corpus.size()) > limit) corpus.resize(limit);

    SpeechToText stt;
    if (!stt.load(model))
    {
        std::cerr << "No se pudo cargar Whisper (" << model << "): " << stt.lastError() << "\n";
        return 1;
    }
    stt.setPrompt(ctx.whisperPrompt());

    // Formulación libre (docs/GUIONES_VOZ.md, bloque B): el hablante dice la consigna con sus propias palabras.
    // Mide generalización: estas frases no existen en el corpus con el que se ajustó el intérprete.
    const auto libres = loadCorpus("tests/data/voice_libres.json");

    // Hablantes: reales si existen, si no voces sintéticas.
    // Una carpeta <hablante>_ruido contiene frases del guion grabadas en un ambiente ruidoso real (bloque C):
    // se evalúan tal cual, sin añadir ruido sintético.
    struct Speaker { std::string name; bool real; bool realNoise; TextToSpeech::VoiceProfile profile; };
    std::vector<Speaker> speakers;
    auto endsWith = [](const std::string& a, const std::string& b) { return a.size() >= b.size() && a.compare(a.size() - b.size(), b.size(), b) == 0; };
    if (fs::is_directory(realDir))
        for (const auto& d : fs::directory_iterator(realDir))
            if (d.is_directory())
            {
                const std::string n = d.path().filename().string();
                speakers.push_back({ n, true, endsWith(n, "_ruido"), {} });
            }
    std::sort(speakers.begin(), speakers.end(), [](const Speaker& a, const Speaker& b) { return a.name < b.name; });
    TextToSpeech tts;
    if (speakers.empty())
    {
        if (requireReal)
        {
            std::cerr << "No se encontraron carpetas de hablantes en " << realDir << "\n";
            return 1;
        }
        if (!tts.init()) { std::cerr << "Sin grabaciones reales ni espeak-ng\n"; return 1; }
        speakers = { { "sintetica_grave", false, false, { "es-419", 150, 25, 40 } },
                     { "sintetica_media", false, false, { "es", 170, 50, 55 } },
                     { "sintetica_aguda", false, false, { "es-419", 190, 75, 70 } } };
        std::cout << "AVISO: no hay grabaciones en " << realDir << "; se usan 3 voces sinteticas (no equivalen a hablantes reales)\n";
    }

    struct Noise { std::string name; float snr; bool babble; };
    std::vector<Noise> noises = { { "limpio", 99.0f, false }, { "blanco_20dB", 20.0f, false },
                                  { "murmullo_10dB", 10.0f, true }, { "murmullo_5dB", 5.0f, true } };
    const std::vector<Noise> realNoiseOnly = { { "ruido_real", 99.0f, false } };
    if (std::getenv("GRAFIK_EVAL_RAPIDO")) { noises.resize(1); if (speakers.size() > 1) speakers.resize(1); }   // diagnóstico

    nlohmann::json report;
    report["modelo"] = stt.modelName();
    report["frases"] = corpus.size();
    report["frases_libres"] = libres.size();
    EvalStats global, globalLibres;

    // Evalúa un conjunto de frases de un hablante en una condición de ruido.
    // 'prefix' es el prefijo del archivo ("" para el guion fijo: 5.wav; "L" para las libres: L5.wav).
    auto runSet = [&](const Speaker& spk, const Noise& nz, const std::vector<CorpusItem>& items, const std::string& prefix,
                      bool exactText, EvalStats& agg) -> nlohmann::json {
        EvalStats st;
        double sttMsSum = 0.0;
        int n = 0, wer0 = 0;
        for (size_t i = 0; i < items.size(); ++i)
        {
            std::vector<float> clean;
            if (spk.real)
            {
                const std::string path = realDir + "/" + spk.name + "/" + prefix + std::to_string(i) + ".wav";
                if (!fs::exists(path) || !audio::loadWav(path, clean)) continue;
            }
            else
            {
                TextToSpeech::Utterance u;
                if (!tts.synthesize(items[i].text, spk.profile, u)) continue;
                clean = audio::resample(audio::int16ToFloat(u.pcm), tts.sampleRate(), 16000);
            }
            const auto noisy = nz.snr >= 90.0f ? clean : audio::addNoise(clean, nz.snr, nz.babble, 1234u + static_cast<uint32_t>(i));
            const auto r = stt.transcribe(noisy);
            const auto o = evaluateTranscript(r.ok ? r.text : "", items[i], nav, sim, ctx, "joserh");
            // GRAFIK_EVAL_FALLOS=1: lista cada fallo con su transcripción (para separar errores de STT y de NLU)
            if (std::getenv("GRAFIK_EVAL_FALLOS") && o.predictedIntent != items[i].intent)
                std::cout << "  FALLO " << spk.name << "/" << prefix << i << " [" << items[i].intent << " -> " << o.predictedIntent
                          << "] oido: \"" << r.text << "\"\n";
            st.add(items[i], o, r.processingMs + o.nluMs + o.execMs);
            agg.add(items[i], o, r.processingMs + o.nluMs + o.execMs);
            sttMsSum += r.processingMs;
            if (exactText) wer0 += normalizeText(r.text) == normalizeText(items[i].text);
            ++n;
        }
        if (!n) return nullptr;
        auto j = st.toJson();
        j["n"] = n;
        j["stt_ms_medio"] = sttMsSum / n;
        if (exactText) j["transcripcion_exacta"] = static_cast<double>(wer0) / n;
        std::cout << spk.name << " / " << (prefix.empty() ? "guion" : "libre") << " / " << nz.name << " (n=" << n << "): intencion "
                  << st.intentAccuracy() * 100 << "% | exito " << st.successRate() * 100 << "% | rechazo correcto "
                  << st.rejectionRate() * 100 << "% | aceptaciones indebidas " << st.falseAccept << " | STT "
                  << static_cast<int>(sttMsSum / n) << " ms\n";
        return j;
    };

    // Cada integrante graba su variante del corpus (sin nombrarse a sí mismo): tests/data/voz_hablantes/<base>.json
    auto itemsFor = [&](const Speaker& spk, bool libre) {
        if (!spk.real) return libre ? libres : corpus;
        std::string base = spk.name;
        if (endsWith(base, "_ruido")) base.resize(base.size() - 6);
        const std::string path = "tests/data/voz_hablantes/" + base + (libre ? "_libres" : "") + ".json";
        if (fs::exists(path)) return loadCorpus(path);
        return libre ? libres : corpus;   // voluntarios: frases base
    };

    for (const auto& spk : speakers)
    {
        auto mine = itemsFor(spk, false);
        if (limit > 0 && static_cast<int>(mine.size()) > limit) mine.resize(limit);
        const auto mineLibres = itemsFor(spk, true);
        if (spk.real)
        {
            std::ifstream info(realDir + "/" + spk.name + "/info.txt");
            if (info) report["hablantes_info"][spk.name] = std::string(std::istreambuf_iterator<char>(info), {});
        }
        for (const auto& nz : spk.realNoise ? realNoiseOnly : noises)
        {
            const auto j = runSet(spk, nz, mine, "", true, global);
            if (!j.is_null()) report["condiciones"][spk.name][nz.name] = j;
        }
        // Las frases libres solo existen grabadas por personas; se evalúan como se grabaron (sin ruido añadido)
        if (spk.real && !mineLibres.empty())
        {
            const auto j = runSet(spk, spk.realNoise ? realNoiseOnly[0] : noises[0], mineLibres, "L", false, globalLibres);
            if (!j.is_null()) report["libres"][spk.name] = j;
        }
    }
    report["global"] = global.toJson();
    if (globalLibres.total) report["global_libres"] = globalLibres.toJson();
    unsigned realSpeakers = 0;
    for (const auto& spk : speakers)
        if (spk.real && !spk.realNoise && report.contains("condiciones") &&
            report["condiciones"].contains(spk.name)) ++realSpeakers;
    report["hablantes_reales"] = realSpeakers > 0;
    report["hablantes_reales_con_wav"] = realSpeakers;
    if (requireReal && realSpeakers < 3)
    {
        std::cerr << "El protocolo requiere 3 hablantes con WAV válidos. Encontrados: " << realSpeakers << "\n";
        return 1;
    }
    fs::create_directories(output);
    std::ofstream(output / "voice_eval_audio.json") << report.dump(2);
    {
        std::ofstream conf(output / "voice_eval_confusion.txt");
        conf << "Guion fijo (filas = esperado):\n" << global.confusionTable();
        if (globalLibres.total) conf << "\nFormulacion libre (filas = esperado):\n" << globalLibres.confusionTable();
    }
    std::cout << "\nMatriz de confusion global (filas = esperado):\n" << global.confusionTable()
              << "\nResultados en " << (output / "voice_eval_audio.json") << "\n";
    return 0;
}
