#include "VoicePanel.h"
#include "../voice/VoicePipeline.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <nlohmann/json.hpp>

namespace
{
const ImVec4 kOk(0.35f, 0.85f, 0.45f, 1.0f);
const ImVec4 kWarn(1.0f, 0.70f, 0.30f, 1.0f);
const ImVec4 kBad(1.0f, 0.40f, 0.35f, 1.0f);
const ImVec4 kDim(0.62f, 0.66f, 0.72f, 1.0f);
const ImVec4 kAccent(0.55f, 0.88f, 1.0f, 1.0f);

ImVec4 toImVec(const glm::vec3& c, float a = 1.0f) { return ImVec4(c.r, c.g, c.b, a); }

// Indicador de componente: punto de color + nombre; el detalle va en el tooltip
void statusChip(const char* label, const std::string& detail)
{
    std::string d = detail;
    std::transform(d.begin(), d.end(), d.begin(), [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    ImVec4 col = kOk;
    if (d.find("error") != std::string::npos || d.find("no disponible") != std::string::npos || d.find("fall") != std::string::npos)
        col = kBad;
    else if (d.find("sin ") != std::string::npos || d.find("local") != std::string::npos || d.find("respaldo") != std::string::npos ||
             d.find("sin conexion") != std::string::npos || d.find("desactiv") != std::string::npos)
        col = kWarn;
    // punto de estado dibujado (la fuente de ImGui no trae el glifo ●)
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float r = ImGui::GetTextLineHeight() * 0.28f;
    ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(p.x + r, p.y + ImGui::GetTextLineHeight() * 0.5f), r, ImGui::GetColorU32(col));
    ImGui::Dummy(ImVec2(r * 2.0f, ImGui::GetTextLineHeight()));
    ImGui::SameLine(0, 4);
    ImGui::TextUnformatted(label);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", detail.c_str());
}

std::string scalar(const nlohmann::json& v)
{
    if (v.is_string()) return v.get<std::string>();
    if (v.is_boolean()) return v.get<bool>() ? "si" : "no";
    if (v.is_number_integer()) return std::to_string(v.get<long long>());
    if (v.is_number()) { char b[32]; snprintf(b, sizeof b, "%.1f", v.get<double>()); return b; }
    if (v.is_array())
    {
        std::string out;
        for (const auto& x : v) out += (out.empty() ? "" : ", ") + scalar(x);
        return out;
    }
    if (v.is_object())
    {
        std::string out;
        // "clave: valor" sin datos internos (coordenadas, costo bruto de A*): lo que el usuario puede leer
        for (auto it = v.begin(); it != v.end(); ++it)
        {
            const std::string& k = it.key();
            if (k == "posicion" || k == "costo_astar" || k == "sigma_m-1" || k == "detalle" || k == "modelo") continue;
            const std::string t = scalar(it.value());
            if (t.empty()) continue;
            std::string key = k;
            std::replace(key.begin(), key.end(), '_', ' ');
            out += (out.empty() ? "" : ", ") + (it.value().is_string() && key != "ubicacion" ? t : key + " " + t);
        }
        return out;
    }
    return std::string();
}

// "params" del registro = JSON de la orden validada + " | hechos=" JSON con lo que calculó el motor.
// Se muestran solo los campos con contenido (sin vacíos, "ninguno", piso 0 ni el fragmento de texto).
void splitParams(const std::string& raw, std::string& order, std::string& facts)
{
    order.clear();
    facts.clear();
    const auto cut = raw.find(" | hechos=");
    const std::string a = raw.substr(0, cut);
    const auto j = nlohmann::json::parse(a, nullptr, false);
    if (j.is_object())
    {
        for (auto it = j.begin(); it != j.end(); ++it)
        {
            const std::string& k = it.key();
            if (k == "fragmento" || k == "intencion" || k == "activar") continue;
            const std::string v = scalar(it.value());
            if (v.empty() || v == "ninguno" || v == "0" || v == "no") continue;
            std::string key = k;
            std::replace(key.begin(), key.end(), '_', ' ');
            order += (order.empty() ? "" : " | ") + key + ": " + v;
        }
    }
    else order = a;
    if (cut != std::string::npos)
    {
        const auto f = nlohmann::json::parse(raw.substr(cut + 10), nullptr, false);
        if (f.is_array()) for (const auto& x : f) facts += (facts.empty() ? "" : "; ") + scalar(x);
        else if (f.is_object()) facts = scalar(f);
        else facts = raw.substr(cut + 10);
    }
}

void keyValue(const char* key, const char* fmt, ...)
{
    ImGui::TextColored(kDim, "%s", key);
    ImGui::SameLine(110);
    va_list args;
    va_start(args, fmt);
    ImGui::TextWrappedV(fmt, args);
    va_end(args);
}
}

int VoicePanel::render(VoicePipeline& voice, const std::vector<Member>& members, int activeIndex, bool* open, bool focusPrivacy)
{
    int requested = -1;
    const ImGuiIO& io = ImGui::GetIO();
    // Anclada bajo la vista cenital (que ocupa el tercio superior derecho) y sobre la barra de atajos
    const float width = std::min(450.0f, io.DisplaySize.x * 0.36f);
    const float top = io.DisplaySize.y / 3.0f + 34.0f;
    const float height = std::max(220.0f, io.DisplaySize.y - top - 58.0f);
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x - width - 16.0f, top), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(width, height), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.90f);
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings;
    if (!ImGui::Begin("Consola de voz  [F3]", open, flags))
    {
        ImGui::End();
        return requested;
    }
    auto& s = voice.settings;
    auto& cap = voice.capture();

    // ---- 1. A quién se le habla --------------------------------------------------------------
    ImGui::TextColored(kDim, "Hablar con");
    for (size_t i = 0; i < members.size(); ++i)
    {
        const Member& m = members[i];
        const bool active = static_cast<int>(i) == activeIndex;
        const std::string first = m.name.substr(0, m.name.find(' '));
        ImGui::PushID(static_cast<int>(i));
        ImGui::PushStyleColor(ImGuiCol_Button, active ? toImVec(m.color * 0.75f) : ImVec4(0.16f, 0.18f, 0.22f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, toImVec(m.color * 0.9f));
        ImGui::PushStyleColor(ImGuiCol_Text, active ? ImVec4(0.05f, 0.05f, 0.07f, 1.0f) : toImVec(glm::mix(m.color, glm::vec3(1.0f), 0.35f)));
        const std::string label = m.speaking ? first + " (habla)" : first;
        if (ImGui::Button(label.c_str(), ImVec2((ImGui::GetContentRegionAvail().x - 4.0f * (members.size() - 1 - i)) / (members.size() - i), 0)))
            requested = static_cast<int>(i);
        ImGui::PopStyleColor(3);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s (%s)\nTecla %d. Tambien puede nombrarlo en la orden: \"%s, ve al laboratorio A\"",
                                                      m.name.c_str(), m.state.c_str(), 5 + static_cast<int>(i), first.c_str());
        ImGui::PopID();
        if (i + 1 < members.size()) ImGui::SameLine(0, 4);
    }
    if (activeIndex >= 0 && activeIndex < static_cast<int>(members.size()))
        ImGui::TextColored(kDim, "Las ordenes sin nombre van a %s (%s).", members[activeIndex].name.c_str(), members[activeIndex].state.c_str());

    if (focusPrivacy)
    {
        ImGui::SeparatorText("Privacidad");
        ImGui::TextWrapped("Para el micrófono real, autoriza la captura desde la pestaña Privacidad.");
        bool consent = s.consent;
        if (ImGui::Checkbox("Autorizo el uso del micrófono", &consent)) voice.setConsent(consent);
    }

    // ---- 2. Turno de habla --------------------------------------------------------------------
    ImGui::Spacing();
    statusChip("STT", voice.sttStatus());
    ImGui::SameLine(0, 14);
    statusChip(s.offline ? "IA (local)" : "IA", voice.llmStatus());
    ImGui::SameLine(0, 14);
    statusChip("TTS", voice.ttsStatus());
    ImGui::SameLine(0, 14);
    statusChip("Microfono", s.consent ? (voice.statusLine().empty() ? std::string("listo") : voice.statusLine())
                                       : std::string("sin consentimiento: active la casilla en Privacidad"));

    const auto stage = voice.stage();
    const bool ptt = cap.mode() == AudioCapture::Mode::PushToTalk;
    const char* stageText = "Mantener para hablar  (o tecla Z)";
    ImVec4 stageCol(0.20f, 0.36f, 0.58f, 1.0f);
    switch (stage)
    {
    case VoicePipeline::Stage::Listening: stageText = "Escuchando...  suelte para enviar"; stageCol = ImVec4(0.15f, 0.55f, 0.28f, 1); break;
    case VoicePipeline::Stage::Transcribing: stageText = "Transcribiendo (Whisper)..."; stageCol = ImVec4(0.55f, 0.45f, 0.12f, 1); break;
    case VoicePipeline::Stage::Interpreting: stageText = "Interpretando y validando..."; stageCol = ImVec4(0.55f, 0.45f, 0.12f, 1); break;
    case VoicePipeline::Stage::Speaking: stageText = "Respondiendo...  (hable para interrumpir)"; stageCol = ImVec4(0.18f, 0.45f, 0.62f, 1); break;
    default: if (!ptt) stageText = "Manos libres: hable cuando quiera"; break;
    }
    if (!s.consent && !voice.interpretingDemoAudio()) stageText = "Microfono desactivado (ver Privacidad)";
    ImGui::PushStyleColor(ImGuiCol_Button, stageCol);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(stageCol.x * 1.2f, stageCol.y * 1.2f, stageCol.z * 1.2f, 1));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.15f, 0.62f, 0.30f, 1));
    ImGui::BeginDisabled(!s.consent || !ptt);
    ImGui::Button(stageText, ImVec2(-1, 34));
    const bool held = ImGui::IsItemActive();
    ImGui::EndDisabled();
    ImGui::PopStyleColor(3);
    if (ptt && held != m_pttHeldByButton)
    {
        voice.pushToTalk(held);
        m_pttHeldByButton = held;
    }

    // Medidor: nivel RMS frente al umbral adaptativo (escala logarítmica de -60 a 0 dB)
    const float level = cap.level(), thr = cap.threshold();
    auto toBar = [](float rms) { return std::clamp((20.0f * std::log10(std::max(rms, 1e-5f)) + 60.0f) / 60.0f, 0.0f, 1.0f); };
    const bool speaking = cap.state() == AudioCapture::State::Speaking;
    const ImVec2 barPos = ImGui::GetCursorScreenPos();
    ImGui::PushStyleColor(ImGuiCol_PlotHistogram, speaking ? kOk : ImVec4(0.35f, 0.5f, 0.7f, 1));
    ImGui::ProgressBar(toBar(level), ImVec2(-1, 6), "");
    ImGui::PopStyleColor();
    const float thrX = barPos.x + toBar(thr) * ImGui::GetItemRectSize().x;
    ImGui::GetWindowDrawList()->AddLine(ImVec2(thrX, barPos.y - 2), ImVec2(thrX, barPos.y + 8), IM_COL32(255, 200, 80, 255), 2.0f);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("nivel %.0f dB | umbral (linea) %.0f dB | ruido %.0f dB | etapa: %s | descartados cortos: %d",
                          20 * std::log10(std::max(level, 1e-5f)), 20 * std::log10(std::max(thr, 1e-5f)),
                          20 * std::log10(std::max(cap.noiseFloor(), 1e-5f)), voice.stageName(), cap.discardedShort());

    // Entrada escrita: misma interpretación y validación; sirve como interfaz local si falla el micrófono o la red
    ImGui::SetNextItemWidth(-64);
    const bool enter = ImGui::InputTextWithHint("##orden", "o escriba: Jean, ve al laboratorio A", m_text, sizeof(m_text),
                                                ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::SameLine();
    if ((ImGui::Button("Enviar", ImVec2(-1, 0)) || enter) && m_text[0])
    {
        voice.submitText(m_text);
        m_text[0] = 0;
        ImGui::SetKeyboardFocusHere(-1);
    }

    // ---- 3. Último comando (9.2: texto reconocido, intención, parámetros, tiempos y resultado) -----
    ImGui::SeparatorText("Ultimo comando");
    const auto entries = voice.log().recent();
    if (entries.empty() && voice.lastTranscript().empty())
    {
        ImGui::TextColored(kDim, "Pruebe: \"Detente y dime tu posicion actual\" o \"Simula un incendio cerca de la escalera\".");
    }
    else
    {
        if (!entries.empty())
        {
            const auto& e = entries.back();
            const char* origin = e.origin == "voz" ? "Usted dijo" :
                                 (e.origin == "audio_demo" ? "Audio de prueba" : "Usted escribio");
            keyValue(origin, "\"%s\"", e.transcript.c_str());
            if (e.origin == "voz") keyValue("Confianza STT", "%.0f %%  (SNR %.0f dB)", e.sttConfidence * 100.0f, e.snrDb);
            keyValue("Intencion", "%s   via %s", e.intent.empty() ? "-" : e.intent.c_str(), e.interpreter.c_str());
            std::string order, facts;
            splitParams(e.params, order, facts);
            if (!order.empty()) keyValue("Parametros", "%s", order.c_str());
            if (!facts.empty()) keyValue("Datos motor", "%s", facts.c_str());
            ImGui::TextColored(kDim, "Resultado");
            ImGui::SameLine(110);
            if (e.executed) ImGui::TextColored(kOk, "ejecutada en el motor");
            else ImGui::TextColored(e.validation == "ok" ? kWarn : kBad, "no ejecutada: %s", e.validation.c_str());
            if (!e.error.empty()) keyValue("Aviso", "%s", e.error.c_str());
            if (e.endOfSpeechToActionMs >= 0)
                keyValue("Latencia", "%.0f ms fin de habla -> accion  (STT %.0f, IA %.0f, motor %.0f)", e.endOfSpeechToActionMs, e.sttMs, e.nluMs, e.execMs);
            else
                keyValue("Latencia", "IA %.0f ms, motor %.0f ms", e.nluMs, e.execMs);
        }
        else
        {
            keyValue("Usted", "\"%s\"", voice.lastTranscript().c_str());
        }
        if (!voice.lastResponse().empty())
        {
            ImGui::Spacing();
            ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.10f, 0.16f, 0.22f, 1.0f));
            ImGui::BeginChild("respuesta", ImVec2(-1, ImGui::GetTextLineHeightWithSpacing() * 3.4f), ImGuiChildFlags_Borders);
            const std::string key = voice.speakingAgent();
            std::string who;
            for (const auto& m : members) if (!key.empty() && m.key == key) who = m.name.substr(0, m.name.find(' '));
            if (who.empty()) ImGui::TextColored(kAccent, "Respuesta:");
            else ImGui::TextColored(kAccent, "%s responde (hablando):", who.c_str());
            ImGui::TextWrapped("%s", voice.lastResponse().c_str());
            ImGui::EndChild();
            ImGui::PopStyleColor();
        }
    }
    const float half = (ImGui::GetContentRegionAvail().x - 6.0f) * 0.5f;
    if (ImGui::Button("Repetir respuesta (R)", ImVec2(half, 0))) voice.repeat();
    ImGui::SameLine(0, 6);
    if (ImGui::Button("Cancelar (Esc)", ImVec2(-1, 0))) voice.cancel();

    // ---- 4. Pestañas ----------------------------------------------------------------------------
    ImGui::Spacing();
    if (ImGui::BeginTabBar("voztabs"))
    {
        if (ImGui::BeginTabItem("Labios"))
        {
            int ls = static_cast<int>(s.lipSync);
            ImGui::RadioButton("Sin sincronia", &ls, 0);
            ImGui::SameLine();
            ImGui::RadioButton("Basica", &ls, 1);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Un visema cada 70 ms por letra: referencia para comparar");
            ImGui::SameLine();
            ImGui::RadioButton("Visemas del sintetizador", &ls, 2);
            s.lipSync = static_cast<LipSyncMode>(ls);
            float off = static_cast<float>(s.lipSyncOffsetMs);
            ImGui::SetNextItemWidth(-110);
            if (ImGui::SliderFloat("Desfase extra", &off, -200.0f, 200.0f, "%.0f ms")) s.lipSyncOffsetMs = off;
            ImGui::TextColored(kDim, "Desfase efectivo %.0f ms (salida de audio %.0f ms). Visema: %s",
                               voice.effectiveLipSyncOffsetMs(), voice.tts().outputLatencyMs(), visemeName(voice.currentViseme()));
            ImGui::TextWrapped("Para comparar: pida \"Repetir respuesta\" con cada modo y observe la boca del integrante.");
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Registro"))
        {
            ImGui::TextColored(kDim, "%s", voice.log().path().c_str());
            if (ImGui::BeginTable("log", 5, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY |
                                                 ImGuiTableFlags_Resizable, ImVec2(0, std::max(120.0f, ImGui::GetContentRegionAvail().y - 4.0f))))
            {
                ImGui::TableSetupScrollFreeze(0, 1);
                ImGui::TableSetupColumn("Hora", ImGuiTableColumnFlags_WidthFixed, 58);
                ImGui::TableSetupColumn("Transcripcion");
                ImGui::TableSetupColumn("Intencion", ImGuiTableColumnFlags_WidthFixed, 84);
                ImGui::TableSetupColumn("Resultado", ImGuiTableColumnFlags_WidthFixed, 74);
                ImGui::TableSetupColumn("ms", ImGuiTableColumnFlags_WidthFixed, 44);
                ImGui::TableHeadersRow();
                for (auto it = entries.rbegin(); it != entries.rend(); ++it)
                {
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0); ImGui::TextUnformatted(it->timestamp.size() > 19 ? it->timestamp.substr(11, 8).c_str() : it->timestamp.c_str());
                    ImGui::TableSetColumnIndex(1); ImGui::TextWrapped("%s", it->transcript.c_str());
                    if (ImGui::IsItemHovered() && !it->response.empty()) ImGui::SetTooltip("%s\n%s", it->response.c_str(), it->params.c_str());
                    ImGui::TableSetColumnIndex(2); ImGui::TextUnformatted(it->intent.c_str());
                    ImGui::TableSetColumnIndex(3);
                    if (it->executed) ImGui::TextColored(kOk, "ejecutada");
                    else ImGui::TextColored(kWarn, "%s", it->validation.c_str());
                    ImGui::TableSetColumnIndex(4);
                    if (it->endOfSpeechToActionMs >= 0) ImGui::Text("%.0f", it->endOfSpeechToActionMs);
                    else ImGui::TextColored(kDim, "texto");
                }
                ImGui::EndTable();
            }
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Ajustes"))
        {
            int mode = ptt ? 0 : 1;
            if (ImGui::RadioButton("Pulsar para hablar (Z)", &mode, 0)) cap.setMode(AudioCapture::Mode::PushToTalk);
            ImGui::SameLine();
            if (ImGui::RadioButton("Manos libres (VAD)", &mode, 1)) cap.setMode(AudioCapture::Mode::HandsFree);
            ImGui::Checkbox("Hablar encima interrumpe la respuesta", &s.bargeIn);
            ImGui::Checkbox("Modo sin conexion (interprete local)", &s.offline);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Si la IA o la red fallan se usa igualmente el interprete local:\nla simulacion y el render nunca se detienen.");
            ImGui::TextColored(kDim, "STT: %s", voice.sttStatus().c_str());
            ImGui::TextColored(kDim, "IA:  %s", voice.llmStatus().c_str());
            ImGui::TextColored(kDim, "TTS: %s", voice.ttsStatus().c_str());
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(s.consent ? "Privacidad" : "Privacidad (!)", nullptr,
                                focusPrivacy ? ImGuiTabItemFlags_SetSelected : 0))
        {
            bool consent = s.consent;
            if (ImGui::Checkbox("Autorizo usar el microfono", &consent)) voice.setConsent(consent);
            ImGui::BeginDisabled(!consent);
            ImGui::Checkbox("Guardar grabaciones de cada turno", &s.saveRecordings);
            ImGui::EndDisabled();
            if (!consent) s.saveRecordings = false;
            if (ImGui::Button("Borrar grabaciones", ImVec2(half, 0))) voice.deleteRecordings();
            ImGui::SameLine(0, 6);
            if (ImGui::Button("Borrar todo (audio + transcripciones)", ImVec2(-1, 0))) voice.deleteAllVoiceData();
            ImGui::TextWrapped("El audio se transcribe en este equipo con Whisper. Solo el texto se envia a la IA (Claude) "
                               "cuando el modo en linea esta activo. Detalle de servicios, costos y retencion en docs/VOZ.md.");
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
    ImGui::End();
    return requested;
}
