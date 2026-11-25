#include <cstdlib>
// Evaluación de la cadena de voz completa con audio (requisito 9.5):
// audio -> Whisper -> intérprete -> validador -> motor, por hablante y nivel de ruido.
//
// Dos fuentes de audio:
//  1) Grabaciones reales (recomendado, lo que pide el enunciado): data/voz/<hablante>/<n>.wav, donde <n>
//     es el índice (0-based) de la frase en tests/data/voice_corpus.json. Se graban con la consola de voz
//     ("Guardar grabaciones") o con cualquier grabadora a 16 kHz mono.
//  2) Si no hay grabaciones: 3 voces sintéticas de espeak-ng (perfiles de tono/velocidad distintos).
//     ESTO NO SUSTITUYE A HABLANTES HUMANOS: solo sirve para comprobar la cadena y el efecto del ruido.
//
// Uso: voice_eval [--model ruta.bin] [--limit N] [--real data/voz]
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
#include <map>

namespace fs = std::filesystem;

int main(int argc, char** argv)
{
    grafik::enterProjectRoot();
    std::string model = "models/whisper/ggml-small-q5_1.bin", realDir = "data/voz";
    int limit = 0;
    for (int i = 1; i + 1 < argc; ++i)
    {
        const std::string a = argv[i];
        if (a == "--model") model = argv[++i];
        else if (a == "--limit") limit = std::atoi(argv[++i]);
        else if (a == "--real") realDir = argv[++i];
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

    // Hablantes: reales si existen, si no voces sintéticas
    struct Speaker { std::string name; bool real; TextToSpeech::VoiceProfile profile; };
    std::vector<Speaker> speakers;
    if (fs::is_directory(realDir))
        for (const auto& d : fs::directory_iterator(realDir))
            if (d.is_directory()) speakers.push_back({ d.path().filename().string(), true, {} });
    std::sort(speakers.begin(), speakers.end(), [](const Speaker& a, const Speaker& b) { return a.name < b.name; });
    TextToSpeech tts;
    if (speakers.empty())
    {
        if (!tts.init()) { std::cerr << "Sin grabaciones reales ni espeak-ng\n"; return 1; }
        speakers = { { "sintetica_grave", false, { "es-419", 150, 25, 40 } },
                     { "sintetica_media", false, { "es", 170, 50, 55 } },
                     { "sintetica_aguda", false, { "es-419", 190, 75, 70 } } };
        std::cout << "AVISO: no hay grabaciones en " << realDir << "; se usan 3 voces sinteticas (no equivalen a hablantes reales)\n";
    }

    struct Noise { std::string name; float snr; bool babble; };
    std::vector<Noise> noises = { { "limpio", 99.0f, false }, { "blanco_20dB", 20.0f, false },
                                  { "murmullo_10dB", 10.0f, true }, { "murmullo_5dB", 5.0f, true } };
    if (std::getenv("GRAFIK_EVAL_RAPIDO")) { noises.resize(1); if (speakers.size() > 1) speakers.resize(1); }   // diagnóstico

    nlohmann::json report;
    report["modelo"] = stt.modelName();
    report["frases"] = corpus.size();
    EvalStats global;
    for (const auto& spk : speakers)
    {
        for (const auto& nz : noises)
        {
            EvalStats st;
            double sttMsSum = 0.0;
            int n = 0, wer0 = 0;
            for (size_t i = 0; i < corpus.size(); ++i)
            {
                std::vector<float> clean;
                if (spk.real)
                {
                    const std::string path = realDir + "/" + spk.name + "/" + std::to_string(i) + ".wav";
                    if (!fs::exists(path) || !audio::loadWav(path, clean)) continue;
                }
                else
                {
                    TextToSpeech::Utterance u;
                    if (!tts.synthesize(corpus[i].text, spk.profile, u)) continue;
                    clean = audio::resample(audio::int16ToFloat(u.pcm), tts.sampleRate(), 16000);
                }
                const auto noisy = nz.snr >= 90.0f ? clean : audio::addNoise(clean, nz.snr, nz.babble, 1234u + static_cast<uint32_t>(i));
                const auto r = stt.transcribe(noisy);
                const auto o = evaluateTranscript(r.ok ? r.text : "", corpus[i], nav, sim, ctx, "joserh");
                // GRAFIK_EVAL_FALLOS=1: lista cada fallo con su transcripción (para separar errores de STT y de NLU)
                if (std::getenv("GRAFIK_EVAL_FALLOS") && o.predictedIntent != corpus[i].intent)
                    std::cout << "  FALLO [" << corpus[i].intent << " -> " << o.predictedIntent << "] dicho: \"" << corpus[i].text
                              << "\" | oido: \"" << r.text << "\"\n";
                st.add(corpus[i], o, r.processingMs + o.nluMs + o.execMs);
                global.add(corpus[i], o, r.processingMs + o.nluMs + o.execMs);
                sttMsSum += r.processingMs;
                wer0 += normalizeText(r.text) == normalizeText(corpus[i].text);
                ++n;
            }
            if (!n) continue;
            auto j = st.toJson();
            j["stt_ms_medio"] = sttMsSum / n;
            j["transcripcion_exacta"] = static_cast<double>(wer0) / n;
            report["condiciones"][spk.name][nz.name] = j;
            std::cout << spk.name << " / " << nz.name << ": intencion " << st.intentAccuracy() * 100 << "% | exito "
                      << st.successRate() * 100 << "% | rechazo correcto " << st.rejectionRate() * 100 << "% | aceptaciones indebidas "
                      << st.falseAccept << " | STT " << static_cast<int>(sttMsSum / n) << " ms\n";
        }
    }
    report["global"] = global.toJson();
    report["hablantes_reales"] = !speakers.empty() && speakers.front().real;
    fs::create_directories("results");
    std::ofstream("results/voice_eval_audio.json") << report.dump(2);
    std::ofstream("results/voice_eval_confusion.txt") << global.confusionTable();
    std::cout << "\nMatriz de confusion global (filas = esperado):\n" << global.confusionTable()
              << "\nResultados en results/voice_eval_audio.json\n";
    return 0;
}
