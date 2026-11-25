// Órdenes compuestas del enunciado (sección 9.4) y ejemplo de la prueba final integradora:
// cada frase debe descomponerse en la secuencia correcta de órdenes y ejecutarse completa contra el motor.
#include "app/CommandEval.h"
#include "core/Platform.h"
#include "voice/RuleInterpreter.h"
#include "app/CommandExecutor.h"
#include "voice/VoicePipeline.h"

#include <chrono>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

namespace
{
    int g_fail = 0;
    void check(bool ok, const std::string& what)
    {
        std::cout << (ok ? "  [OK]   " : "  [FAIL] ") << what << "\n";
        if (!ok) g_fail++;
    }
}

int main()
{
    grafik::enterProjectRoot();
    NavMesh nav;
    if (!nav.load("assets/data/navigation_graph.json", "assets/data/rooms.json")) return 1;
    const auto team = defaultTeam();
    CrowdSimulator sim;
    sim.init(&nav, team);
    VoiceContext ctx;
    ctx.build(nav, teamNames(team));
    RuleInterpreter rules(ctx);

    struct Case
    {
        std::string text;
        std::vector<std::string> intents;        // secuencia esperada
        std::vector<std::string> mustContain;    // fragmentos de la respuesta (datos del motor)
    };
    const std::vector<Case> cases = {
        { "Dirígete al laboratorio, verifica si la salida está bloqueada y busca una ruta alternativa",
          { "moverse", "comparar_rutas" }, { "va hacia", "esta libre", "Recomiendo" } },
        { "Simula un incendio cerca de la escalera y dime cuántos agentes no pueden evacuar",
          { "simular_emergencia", "consultar_estado" }, { "Incendio iniciado", "sin ruta" } },
        { "Acompaña al avatar más alejado de la salida y explica por qué elegiste esa ruta",
          { "seguir", "comparar_rutas" }, { "mas alejada", "Motivo" } },
        { "Apaga las luces principales, activa las de emergencia y compara la visibilidad",
          { "activar_luces", "activar_luces", "consultar_estado" }, { "apagada", "emergencia encendidas", "metros" } },
        { "Detente, cancela la orden anterior y dime tu posición actual",
          { "detenerse", "cancelar", "localizar" }, { "se detiene", "esta en" } },
        { "Se ha producido un incendio en el acceso principal. Identifica a las personas en mayor riesgo, "
          "calcula rutas alternativas y explícame tu decisión",
          { "simular_emergencia", "consultar_estado", "comparar_rutas" }, { "Salida principal", "mayor riesgo", "Motivo" } },
    };

    for (const auto& c : cases)
    {
        std::cout << "\n> " << c.text << "\n";
        const Interpretation in = rules.interpret(c.text);
        std::string seq;
        bool seqOk = in.commands.size() == c.intents.size() && !in.needsClarification;
        for (size_t i = 0; i < in.commands.size(); ++i)
        {
            seq += (i ? " + " : "") + std::string(intentId(in.commands[i].intent));
            if (i < c.intents.size() && c.intents[i] != intentId(in.commands[i].intent)) seqOk = false;
        }
        check(seqOk, "secuencia: " + seq + (in.needsClarification ? " (pide aclaracion: " + in.clarification + ")" : ""));

        CorpusItem item;
        item.text = c.text;
        const EvalOutcome o = evaluateTranscript(c.text, item, nav, sim, ctx, "joserh");
        check(o.executed, "ejecutada completa (" + o.code + ")");
        for (const auto& frag : c.mustContain)
            check(o.response.find(frag) != std::string::npos, "respuesta contiene '" + frag + "'");
        std::cout << "  " << o.response << "\n";
    }

    // Un nombre ajeno al equipo sigue rechazándose, pero una palabra común antes de un verbo no
    {
        const Interpretation p = rules.interpret("Pedro, ve al laboratorio C");
        check(p.needsClarification, "'Pedro' no es integrante: pide aclaracion");
        const Interpretation q = rules.interpret("Apaga las luces principales, activa las de emergencia");
        check(!q.needsClarification, "'principales' no se toma como nombre");
    }

    // Cancelar (Esc) mientras se interpreta: la orden no debe ejecutarse después (9.1)
    {
        LightingControl lights;
        InspectRequest inspect;
        CommandExecutor exec(nav, sim, ctx, lights, inspect);
        VoicePipeline voice(ctx, exec);   // sin init(): no abre micrófono, Whisper ni TTS
        voice.settings.offline = true;
        auto pump = [&]() {
            for (int i = 0; i < 100; ++i) { voice.update("joserh"); std::this_thread::sleep_for(std::chrono::milliseconds(5)); }
        };
        voice.submitText("Apaga las luces principales");
        voice.update("joserh");
        voice.cancel();
        pump();
        check(!lights.blackout && voice.lastResponse().empty(), "orden cancelada durante la interpretacion: no se ejecuta");
        voice.submitText("Apaga las luces principales");
        pump();
        check(lights.blackout, "tras cancelar, la orden siguiente si se ejecuta");
    }

    std::cout << (g_fail ? "\nFALLAS: " + std::to_string(g_fail) : std::string("\nTodas las ordenes compuestas pasan")) << "\n";
    return g_fail ? 1 : 0;
}
