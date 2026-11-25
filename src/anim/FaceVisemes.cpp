#include "FaceVisemes.h"
#include "../core/Model.h"

#include <algorithm>
#include <cmath>
#include <iostream>

namespace
{
    // Amplitudes en metros sobre una cara de tamaño humano
    struct Shape
    {
        const char* name;
        float jaw;       // apertura: baja la mandíbula y el labio inferior
        float wide;      // comisuras hacia fuera (+) o hacia dentro (-)
        float pucker;    // labios hacia delante
        float upper;     // sube el labio superior
        float lower;     // sube el labio inferior (además de la mandíbula)
        float tuck;      // labio inferior hacia dentro (bajo los dientes)
    };
    constexpr Shape kShapes[] = {
        { "viseme_A",   0.0120f,  0.0010f, 0.0000f, 0.0016f, 0.0f,    0.0f },
        { "viseme_E",   0.0070f,  0.0030f, 0.0000f, 0.0012f, 0.0f,    0.0f },
        { "viseme_I",   0.0035f,  0.0045f, 0.0000f, 0.0010f, 0.0f,    0.0f },
        { "viseme_O",   0.0085f, -0.0060f, 0.0035f, 0.0008f, 0.0f,    0.0f },
        { "viseme_U",   0.0045f, -0.0085f, 0.0060f, 0.0005f, 0.0f,    0.0f },
        { "viseme_MBP", 0.0f,    -0.0012f, 0.0012f, -0.0008f, 0.0012f, 0.0f },
        { "viseme_FV",  0.0020f,  0.0008f, 0.0000f, 0.0016f, 0.0024f, 0.0030f },
    };

    struct Mouth
    {
        float cx{0}, cy{0}, zFront{0}, halfW{0.025f}, curve{0};   // línea de labios: y = cy + curve·u²
    };

    float falloff(float d, float from, float to) { return 1.0f - glm::smoothstep(from, to, d); }

    glm::vec3 displacement(const Mouth& m, const Shape& s, const glm::vec3& p)
    {
        const float u = (p.x - m.cx) / m.halfW, au = std::abs(u);
        const float u2 = std::min(u * u, 1.0f);
        const float below = (m.cy + m.curve * u2) - p.y;               // > 0: bajo la línea de los labios
        const float front = falloff(p.z - m.zFront, 0.020f, 0.085f);   // el frente de la cara mira a -Z
        if (front <= 0.0f) return glm::vec3(0.0f);

        // Mandíbula: en la línea de los labios la apertura es un arco nulo en las comisuras; hacia el mentón
        // se ensancha. La transición ocurre dentro del grosor de la línea de la boca, que se estira y deja el hueco.
        const float side = glm::smoothstep(-0.0012f, 0.0020f, below);
        const float arc = std::pow(std::max(0.0f, 1.0f - au * au), 0.6f);
        const float chin = falloff(au, 0.6f, 2.9f);
        const float t = glm::smoothstep(0.002f, 0.024f, below);
        const float neck = falloff(below, 0.050f, 0.085f);
        const float jawW = side * glm::mix(arc, chin, t) * neck;

        // Labios: elipse alrededor de la boca que no llega a la nariz ni al mentón
        const float lip = falloff(std::sqrt((u / 1.9f) * (u / 1.9f) + (below / 0.022f) * (below / 0.022f)), 0.25f, 1.0f);
        const float up = (1.0f - side) * arc;

        glm::vec3 d(0.0f);
        d.y -= s.jaw * jawW;
        d.z += s.jaw * 0.25f * jawW * t;                               // al abrir, el mentón gira un poco hacia atrás
        d.x += s.wide * std::clamp(u, -1.0f, 1.0f) * lip;
        d.z -= s.pucker * lip * (1.0f - 0.5f * std::min(u2, 1.0f));
        d.y += s.upper * up * lip;
        d.y += s.lower * side * arc * lip;
        d.z += s.tuck * side * arc * lip;
        return d * front;
    }

    bool findMouth(const Model& model, Mouth& m)
    {
        std::vector<glm::vec3> lips;
        for (const auto& mesh : model.meshes)
            if (mesh.hasMorphTargets && mesh.materialName.find("LABIO") != std::string::npos)
                for (const auto& v : mesh.vertices) lips.push_back(v.Position);
        if (lips.size() < 20) return false;
        glm::vec3 lo(1e9f), hi(-1e9f);
        for (const auto& p : lips) { lo = glm::min(lo, p); hi = glm::max(hi, p); }
        m.cx = 0.5f * (lo.x + hi.x);
        m.halfW = 0.5f * (hi.x - lo.x);
        m.zFront = lo.z;
        if (m.halfW < 0.008f || m.halfW > 0.06f) return false;
        float cLo = 1e9f, cHi = -1e9f, eSum = 0.0f;
        int eN = 0;
        for (const auto& p : lips)
        {
            const float au = std::abs(p.x - m.cx) / m.halfW;
            if (au < 0.25f) { cLo = std::min(cLo, p.y); cHi = std::max(cHi, p.y); }
            if (au > 0.92f) { eSum += p.y; ++eN; }
        }
        if (cHi < cLo) return false;
        m.cy = 0.5f * (cLo + cHi);
        m.curve = eN ? eSum / eN - m.cy : 0.0f;
        return true;
    }
}

bool FaceVisemes::rebuild(Model& model)
{
    Mouth m;
    if (!findMouth(model, m)) return false;
    for (auto& mesh : model.meshes)
    {
        if (!mesh.hasMorphTargets) continue;
        for (auto& target : mesh.morphTargets)
        {
            const Shape* s = nullptr;
            for (const auto& k : kShapes) if (target.name == k.name) s = &k;
            if (!s) continue;   // parpadeos y sonrisa se conservan
            for (size_t i = 0; i < mesh.vertices.size(); ++i)
            {
                const glm::vec3 p = mesh.vertices[i].Position, n = mesh.vertices[i].Normal;
                const glm::vec3 d = displacement(m, *s, p);
                target.positionDeltas[i] = d;
                // Normal con la inversa traspuesta del jacobiano del campo (diferencias centrales de 1 mm)
                glm::mat3 J(1.0f);
                constexpr float h = 0.0005f;
                for (int a = 0; a < 3; ++a)
                {
                    glm::vec3 e(0.0f);
                    e[a] = h;
                    J[a] += (displacement(m, *s, p + e) - displacement(m, *s, p - e)) / (2.0f * h);
                }
                glm::vec3 dn(0.0f);
                if (std::abs(glm::determinant(J)) > 0.05f)
                {
                    const glm::vec3 nn = glm::transpose(glm::inverse(J)) * n;
                    const float len = glm::length(nn);
                    if (len > 1e-4f) dn = nn / len - n;
                }
                target.normalDeltas[i] = dn;
            }
        }
        mesh.uploadMorphs();
    }
    std::cout << "[Visemas] " << model.filePath << ": boca en y=" << m.cy << " m, ancho " << m.halfW * 2000.0f << " mm\n";
    return true;
}
