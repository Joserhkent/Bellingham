#pragma once

#include "CommandSchema.h"
#include "VoiceContext.h"

#include <atomic>
#include <string>

// Interpretación con Claude (API de Anthropic) por HTTP con libcurl: no hay SDK oficial para C++.
// La salida se restringe con structured outputs (JSON Schema estricto) y SIEMPRE pasa luego por
// CommandValidator: la IA propone, el motor valida y ejecuta.
// La clave se lee solo de la variable de entorno ANTHROPIC_API_KEY (nunca se guarda en el repositorio).
class LlmInterpreter
{
public:
    struct Config
    {
        std::string model{"claude-opus-5-5"};
        std::string effort{"low"};        // baja latencia: la tarea es extracción, no razonamiento largo
        long timeoutMs{8000};             // al vencer se usa el intérprete de reglas
        int maxTokens{4096};
        // Límites de costo por sesión (sección 3 y 9.5). Al alcanzarlos se usa el intérprete local de reglas.
        // Variables de entorno: GRAFIK_CLAUDE_MAX_LLAMADAS y GRAFIK_CLAUDE_MAX_USD.
        int maxCallsPerSession{150};
        double maxUsdPerSession{2.0};
        // Precios de lista de claude-opus-5-5 en USD por millón de tokens (noviembre de 2026; ver docs/SERVICIOS.md)
        double usdPerMInput{4.0};
        double usdPerMOutput{20.0};
        double usdPerMCacheRead{0.20};
        double usdPerMCacheWrite{5.0};    // escritura de caché de 5 min = 1.25 x entrada
    };

    explicit LlmInterpreter(const VoiceContext& ctx);

    bool available() const { return !m_apiKey.empty() && m_enabled && !budgetExhausted(); }
    bool budgetExhausted() const;
    void setEnabled(bool e) { m_enabled = e; }
    bool enabled() const { return m_enabled; }
    bool hasKey() const { return !m_apiKey.empty(); }

    // Bloqueante (se llama desde el hilo de trabajo del pipeline). 'stateSummary' describe el
    // estado actual de la simulación para resolver referencias como "la salida más cercana".
    Interpretation interpret(const std::string& transcript, const std::string& stateSummary);
    void cancel() { m_cancel = true; }

    Config config;
    int calls() const { return m_calls; }
    int failures() const { return m_failures; }
    std::string lastError() const { return m_lastError; }
    // Tokens facturados en la sesión (campo usage de cada respuesta) y costo estimado con los precios de config
    long long inputTokens() const { return m_inTok; }
    long long outputTokens() const { return m_outTok; }
    double costUsd() const;

private:
    std::string systemPrompt() const;

    const VoiceContext& m_ctx;
    std::string m_apiKey;
    std::atomic<bool> m_enabled{true};
    std::atomic<bool> m_cancel{false};
    std::atomic<int> m_calls{0};
    std::atomic<int> m_failures{0};
    std::atomic<long long> m_inTok{0}, m_outTok{0}, m_cacheReadTok{0}, m_cacheWriteTok{0};
    std::string m_lastError;
};
