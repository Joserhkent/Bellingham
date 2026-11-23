#pragma once

#include <deque>
#include <fstream>
#include <mutex>
#include <string>

// Registro de cada interacción (requisito 9.5): transcripción, intención, parámetros, tiempos y resultado.
// Se escribe a CSV (una fila por orden) en logs/voz/; el panel muestra las últimas entradas.
struct InteractionEntry
{
    std::string timestamp;        // ISO 8601 local
    std::string origin;           // "voz" | "texto"
    std::string transcript;
    float sttConfidence{0.0f};
    float snrDb{0.0f};
    std::string interpreter;      // "claude" | "reglas"
    std::string model;
    std::string intent;
    std::string params;           // JSON compacto de la orden
    std::string validation;       // "ok" o código de rechazo
    bool executed{false};
    std::string response;
    std::string error;            // fallo de STT/IA/TTS (continuidad)
    double sttMs{0.0};
    double nluMs{0.0};
    double execMs{0.0};
    double endOfSpeechToActionMs{-1.0};   // -1 en entradas de texto
};

class InteractionLog
{
public:
    bool open(const std::string& dir);
    // Borra todos los CSV de transcripciones del directorio y el historial en memoria; abre un registro nuevo vacío
    bool eraseAll();
    void add(const InteractionEntry& e);
    std::deque<InteractionEntry> recent() const;
    std::string path() const { return m_path; }
    static std::string nowIso();

private:
    mutable std::mutex m_mutex;
    std::ofstream m_file;
    std::string m_path;
    std::string m_dir;
    std::deque<InteractionEntry> m_recent;
};
