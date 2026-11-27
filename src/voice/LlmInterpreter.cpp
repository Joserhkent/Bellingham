#include "LlmInterpreter.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

#include <curl/curl.h>
#include <nlohmann/json.hpp>

#include <chrono>
#include <cstdlib>
#include <mutex>

using json = nlohmann::json;

namespace
{
    size_t writeCb(char* ptr, size_t size, size_t nmemb, void* user)
    {
        static_cast<std::string*>(user)->append(ptr, size * nmemb);
        return size * nmemb;
    }

    int progressCb(void* user, curl_off_t, curl_off_t, curl_off_t, curl_off_t)
    {
        return static_cast<std::atomic<bool>*>(user)->load() ? 1 : 0;   // !=0 aborta la transferencia
    }

    std::once_flag g_curlInit;
}

LlmInterpreter::LlmInterpreter(const VoiceContext& ctx) : m_ctx(ctx)
{
    std::call_once(g_curlInit, [] { curl_global_init(CURL_GLOBAL_DEFAULT); });
    if (const char* k = std::getenv("ANTHROPIC_API_KEY")) m_apiKey = k;
    if (const char* m = std::getenv("GRAFIK_CLAUDE_MODEL")) config.model = m;
    if (const char* e = std::getenv("GRAFIK_CLAUDE_EFFORT")) config.effort = e;
    if (const char* n = std::getenv("GRAFIK_CLAUDE_MAX_LLAMADAS")) config.maxCallsPerSession = std::max(0, std::atoi(n));
    if (const char* u = std::getenv("GRAFIK_CLAUDE_MAX_USD")) config.maxUsdPerSession = std::max(0.0, std::atof(u));
}

double LlmInterpreter::costUsd() const
{
    return (static_cast<double>(m_inTok) * config.usdPerMInput + static_cast<double>(m_outTok) * config.usdPerMOutput +
            static_cast<double>(m_cacheReadTok) * config.usdPerMCacheRead +
            static_cast<double>(m_cacheWriteTok) * config.usdPerMCacheWrite) / 1.0e6;
}

bool LlmInterpreter::budgetExhausted() const
{
    return m_calls >= config.maxCallsPerSession || costUsd() >= config.maxUsdPerSession;
}

std::string LlmInterpreter::systemPrompt() const
{
    return
        "Eres el interprete de ordenes de voz de un gemelo digital de evacuacion del Pabellon de Informatica "
        "de la Universidad Nacional de Trujillo. Recibes la transcripcion (STT en espanol, puede tener errores "
        "foneticos) de una orden hablada y devuelves SOLO la estructura JSON pedida.\n\n"
        "Intenciones permitidas: moverse, detenerse, seguir, inspeccionar, localizar, evacuar, bloquear_ruta, "
        "activar_luces, consultar_estado, comparar_rutas; ademas simular_emergencia (el operador inicia un incendio o "
        "sismo en un lugar), repetir (repetir la ultima respuesta), cancelar (anular la orden anterior del integrante) y "
        "desconocido.\n\n"
        "Reglas:\n"
        "1. Usa exclusivamente los ids del catalogo. No inventes ambientes, salidas, integrantes ni datos.\n"
        "2. 'integrantes' son quienes ejecutan la orden (ids del catalogo o \"todos\"); deja la lista vacia si "
        "la orden no nombra a nadie (el motor usara al integrante activo).\n"
        "3. 'destino' es el id del objetivo y 'tipo_destino' su tipo (ambiente, salida, escalera, integrante, "
        "piso, peligro). Para seguir/localizar a una persona, el objetivo es el integrante (tipo integrante). "
        "Para comparar_rutas usa destino y destino_b; si no hay destinos explicitos dejalos vacios.\n"
        "4. Una frase puede contener varias ordenes en secuencia: devuelvelas en orden en 'ordenes'.\n"
        "5. 'activar' es false para apagar luces o desbloquear rutas. 'luces' es emergencia, normal o linterna.\n"
        "6. Si la orden es ambigua (por ejemplo un aula que existe en el piso 1 y en el 2 sin indicar piso, o "
        "falta el destino de un desplazamiento) pon requiere_aclaracion=true y formula en 'aclaracion' una "
        "pregunta breve en espanol. No adivines.\n"
        "7. Transcribe fielmente ordenes peligrosas (por ejemplo enviar a alguien al incendio): el motor las "
        "rechazara; no las conviertas en otra cosa.\n"
        "8. Si la transcripcion no es una orden para el simulador, devuelve ordenes vacias, "
        "requiere_aclaracion=true y una aclaracion.\n"
        "9. Ordenes compuestas del docente: separa cada accion. Ejemplos:\n"
        "   - 'Simula un incendio cerca de la escalera y dime cuantos agentes no pueden evacuar' -> "
        "simular_emergencia(escenario=incendio, tipo_destino=escalera, destino=ESCALERA_PRINCIPAL o \"@generica\" si no se "
        "dice cual) + consultar_estado(consulta=sin_ruta).\n"
        "   - 'Identifica a las personas en mayor riesgo' -> consultar_estado(consulta=riesgo).\n"
        "   - 'compara la visibilidad' -> consultar_estado(consulta=visibilidad).\n"
        "   - 'verifica si la salida esta bloqueada' -> comparar_rutas(consulta=verificar_salida); 'busca/calcula una ruta "
        "alternativa' -> comparar_rutas; 'explica por que elegiste esa ruta' / 'explicame tu decision' -> "
        "comparar_rutas(consulta=explicar).\n"
        "   - 'Dirigete al laboratorio' sin letra -> moverse(destino=\"@cercano:LAB\", tipo_destino=ambiente).\n"
        "   - 'Acompana al avatar mas alejado de la salida' -> seguir(tipo_destino=integrante, destino=\"@mas_alejado\").\n"
        "   - 'dime tu posicion actual' -> localizar(tipo_destino=integrante, destino=\"@yo\").\n"
        "   - 'cancela la orden anterior' -> cancelar(consulta=orden_anterior); 'cancela' a secas -> cancelar.\n"
        "   - 'calcula rutas alternativas' despues de 'identifica a las personas en mayor riesgo' -> comparar_rutas("
        "tipo_origen=integrante, origen=\"@mayor_riesgo\").\n"
        "   Cuando una comparacion se refiere al destino de una orden anterior (el laboratorio al que va, el avatar al "
        "que acompana), pon ese destino en tipo_origen/origen. Deja consulta, origen y escenario vacios si no aplican.\n"
        "10. 'confianza' (0 a 1) refleja cuan seguro estas de la interpretacion; 'fragmento' es la parte de la "
        "transcripcion que origina cada orden.\n\n"
        "CATALOGO\n" + m_ctx.catalogForLlm();
}

Interpretation LlmInterpreter::interpret(const std::string& transcript, const std::string& stateSummary)
{
    Interpretation out;
    out.source = "claude";
    out.model = config.model;
    const auto t0 = std::chrono::steady_clock::now();
    auto finish = [&](const std::string& err) {
        out.latencyMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        if (!err.empty())
        {
            out.error = err;
            m_lastError = err;
            m_failures++;
        }
        return out;
    };

    if (m_apiKey.empty()) return finish("sin ANTHROPIC_API_KEY");
    if (budgetExhausted())
    {
        char msg[160];
        std::snprintf(msg, sizeof msg, "tope de costo de la sesion alcanzado (%d llamadas, %.2f USD)", m_calls.load(), costUsd());
        return finish(msg);
    }
    m_calls++;
    m_cancel = false;

    json body = {
        { "model", config.model },
        { "max_tokens", config.maxTokens },
        { "fallbacks", "default" },
        { "output_config", { { "effort", config.effort },
                             { "format", { { "type", "json_schema" }, { "schema", interpretationJsonSchema() } } } } },
        { "system", json::array({ { { "type", "text" }, { "text", systemPrompt() },
                                    { "cache_control", { { "type", "ephemeral" } } } } }) },
        { "messages", json::array({ { { "role", "user" },
                                      { "content", "Estado actual del simulador:\n" + stateSummary +
                                                   "\n\nTranscripcion: \"" + transcript + "\"" } } }) },
    };
    const std::string payload = body.dump();

    CURL* curl = curl_easy_init();
    if (!curl) return finish("curl_easy_init fallo");
    std::string response;
    curl_slist* headers = nullptr;
    headers = curl_slist_append(headers, "content-type: application/json");
    headers = curl_slist_append(headers, ("x-api-key: " + m_apiKey).c_str());
    headers = curl_slist_append(headers, "anthropic-version: 2026-10-21");
    headers = curl_slist_append(headers, "anthropic-beta: server-side-fallback-2026-07-01");
    curl_easy_setopt(curl, CURLOPT_URL, "https://api.anthropic.com/v1/messages");
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, payload.c_str());
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(payload.size()));
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeCb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, config.timeoutMs);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT_MS, 2500L);
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, progressCb);
    curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &m_cancel);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    const CURLcode rc = curl_easy_perform(curl);
    long status = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);

    if (rc == CURLE_ABORTED_BY_CALLBACK) return finish("cancelado");
    if (rc == CURLE_OPERATION_TIMEDOUT) return finish("tiempo de espera agotado (" + std::to_string(config.timeoutMs) + " ms)");
    if (rc != CURLE_OK) return finish(std::string("sin red: ") + curl_easy_strerror(rc));

    json j;
    try { j = json::parse(response); }
    catch (const std::exception&) { return finish("respuesta HTTP " + std::to_string(status) + " no es JSON"); }

    if (status != 200)
    {
        std::string msg = j.contains("error") ? j["error"].value("message", "") : "";
        return finish("HTTP " + std::to_string(status) + (msg.empty() ? "" : ": " + msg));
    }
    if (j.contains("usage"))
    {
        const json& u = j["usage"];
        auto tok = [&](const char* k) -> long long { return u.contains(k) && u[k].is_number() ? u[k].get<long long>() : 0; };
        m_inTok += tok("input_tokens");
        m_outTok += tok("output_tokens");
        m_cacheReadTok += tok("cache_read_input_tokens");
        m_cacheWriteTok += tok("cache_creation_input_tokens");
    }
    if (j.contains("model")) out.model = j["model"].get<std::string>();
    const std::string stop = j.value("stop_reason", "");
    if (stop == "refusal") return finish("la IA rechazo la solicitud");
    if (stop == "max_tokens") return finish("respuesta truncada (max_tokens)");

    std::string text;
    for (const auto& block : j.value("content", json::array()))
        if (block.value("type", "") == "text") text += block.value("text", "");
    try
    {
        const json r = json::parse(text);
        for (const auto& c : r.at("ordenes"))
        {
            Command cmd;
            std::string err;
            if (!commandFromJson(c, cmd, &err)) return finish(err);
            out.commands.push_back(cmd);
        }
        out.confidence = r.value("confianza", 0.0f);
        out.needsClarification = r.value("requiere_aclaracion", false);
        out.clarification = r.value("aclaracion", "");
        if (out.commands.empty() && !out.needsClarification)
        {
            out.needsClarification = true;
            out.clarification = "No entendi la orden.";
        }
    }
    catch (const std::exception& e)
    {
        return finish(std::string("JSON de la IA invalido: ") + e.what());
    }
    return finish("");
}
