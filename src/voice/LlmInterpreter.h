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
    };

    explicit LlmInterpreter(const VoiceContext& ctx);

    bool available() const { return !m_apiKey.empty() && m_enabled; }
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

private:
    std::string systemPrompt() const;

    const VoiceContext& m_ctx;
    std::string m_apiKey;
    std::atomic<bool> m_enabled{true};
    std::atomic<bool> m_cancel{false};
    int m_calls{0};
    int m_failures{0};
    std::string m_lastError;
};
