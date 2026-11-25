#include "InteractionLog.h"

#include <chrono>
#include <ctime>
#include <filesystem>
#include <iomanip>
#include <sstream>

namespace
{
    std::string csv(const std::string& s)
    {
        std::string o = "\"";
        for (char c : s)
        {
            if (c == '"') o += "\"\"";
            else if (c == '\n' || c == '\r') o += ' ';
            else o += c;
        }
        return o + "\"";
    }
}

std::string InteractionLog::nowIso()
{
    const auto now = std::chrono::system_clock::now();
    const std::time_t t = std::chrono::system_clock::to_time_t(now);
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count() % 1000;
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    std::ostringstream ss;
    ss << std::put_time(&tm, "%Y-%m-%dT%H:%M:%S") << '.' << std::setw(3) << std::setfill('0') << ms;
    return ss.str();
}

bool InteractionLog::open(const std::string& dir)
{
    std::lock_guard<std::mutex> lk(m_mutex);
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    m_dir = dir;
    std::string stamp = nowIso().substr(0, 19);
    for (char& c : stamp) if (c == ':') c = '-';
    m_path = dir + "/interacciones_" + stamp + ".csv";
    m_file.open(m_path);
    if (!m_file) return false;
    m_file << "timestamp,origen,transcripcion,conf_stt,snr_db,interprete,modelo,intencion,parametros,validacion,"
              "ejecutada,respuesta,error,stt_ms,nlu_ms,exec_ms,fin_habla_a_accion_ms\n";
    m_file.flush();
    return true;
}

bool InteractionLog::eraseAll()
{
    std::string dir;
    {
        std::lock_guard<std::mutex> lk(m_mutex);
        if (m_file.is_open()) m_file.close();
        m_recent.clear();
        dir = m_dir;
        std::error_code ec;
        if (!dir.empty())
            for (const auto& f : std::filesystem::directory_iterator(dir, ec))
                if (f.path().extension() == ".csv" && f.path().filename().string().rfind("interacciones_", 0) == 0)
                    std::filesystem::remove(f.path(), ec);
    }
    return dir.empty() ? false : open(dir);
}

void InteractionLog::add(const InteractionEntry& e)
{
    std::lock_guard<std::mutex> lk(m_mutex);
    m_recent.push_back(e);
    while (m_recent.size() > 200) m_recent.pop_front();
    if (!m_file) return;
    m_file << csv(e.timestamp) << ',' << csv(e.origin) << ',' << csv(e.transcript) << ',' << e.sttConfidence << ',' << e.snrDb << ','
           << csv(e.interpreter) << ',' << csv(e.model) << ',' << csv(e.intent) << ',' << csv(e.params) << ',' << csv(e.validation) << ','
           << (e.executed ? 1 : 0) << ',' << csv(e.response) << ',' << csv(e.error) << ',' << e.sttMs << ',' << e.nluMs << ','
           << e.execMs << ',' << e.endOfSpeechToActionMs << '\n';
    m_file.flush();
}

std::deque<InteractionEntry> InteractionLog::recent() const
{
    std::lock_guard<std::mutex> lk(m_mutex);
    return m_recent;
}
