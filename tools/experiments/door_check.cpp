// Revisión de todas las puertas: que se abran del todo, que con la puerta abierta una persona cruce el vano y que la
// hoja abierta no se meta en una pared (wall_colliders.json).
// Uso: ./build/door_check
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include "core/Platform.h"
#include "core/PlayerCollision.h"
#include "core/DoorSystem.h"
#include <glm/glm.hpp>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <string>
#include <vector>

int main()
{
    grafik::enterProjectRoot();
    if (!grafik::initGlfw()) return 1;
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    GLFWwindow* win = glfwCreateWindow(64, 64, "puertas", nullptr, nullptr);
    if (!win) return 1;
    glfwMakeContextCurrent(win);
    if (!gladLoadGL(glfwGetProcAddress)) return 1;
    PlayerCollision pc;
    pc.loadColliders("assets/data/wall_colliders.json");
    const auto muros = pc.wallColliders;   // copia: solo muros fijos (sin hojas de puerta)
    DoorSystem ds;
    if (!ds.init("assets/data/doors.json", "assets/data/rooms.json")) { std::cerr << "no se pudo cargar doors.json\n"; return 1; }
    const glm::vec3 lejos(0, -50, 0), fr(0, 0, -1);
    ds.update(0.0f, lejos, fr, pc);
    int fallas = 0;
    std::cout << "Puertas: " << ds.portals.size() << " vanos, " << ds.leaves.size() << " hojas\n";
    for (size_t i = 0; i < ds.portals.size(); ++i)
    {
        auto& p = ds.portals[i];
        const bool bloqueada = p.locked;
        if (bloqueada) ds.setPortalLocked(p.id, false);
        if (p.state == DoorState::CLOSED || p.state == DoorState::CLOSING) ds.togglePortal(static_cast<int>(i));
        for (int f = 0; f < 180; ++f) ds.update(1.0f / 60.0f, lejos, fr, pc);
        const bool abre = p.animProgress > 0.99f;

        // Cruce del vano con la puerta abierta: de 1.2 m antes a 1.2 m después, por el centro del vano
        const glm::vec3 eje = glm::normalize(glm::vec3(p.doorwayAxis.x, 0.0f, p.doorwayAxis.z));
        const glm::vec3 normal(-eje.z, 0.0f, eje.x);
        const float y = 4.0f * static_cast<float>(p.floor - 1);
        // se intenta desde los dos lados (frente a algunas puertas hay muebles: una silla delante de la de la sala)
        float avance = 0.0f;
        for (float lado : { 1.0f, -1.0f })
        {
            const glm::vec3 n = normal * lado;
            glm::vec3 pie = glm::vec3(p.doorwayCenter.x, y, p.doorwayCenter.z) - n * 1.2f;
            const glm::vec3 inicio = pie;
            for (int f = 0; f < 240; ++f) pie = pc.resolveFootMovement(pie, n * (1.3f / 60.0f), nullptr, 1.0f / 60.0f);
            avance = std::max(avance, glm::dot(pie - inicio, n));
        }
        const bool cruza = avance > 1.7f;   // pasa el vano (a 1.2 m) y avanza al menos 0.5 m al otro lado

        // La hoja abierta no debe meterse en una pared: muestreo del borde libre de cada hoja contra los muros
        float peor = 0.0f;
        std::string muro;
        for (size_t li : p.leafIndices)
        {
            const DoorLeaf& L = ds.leaves[li];
            const float ang = L.initialYaw + L.sign * L.currentAngle;
            const glm::vec3 dir(std::cos(ang), 0.0f, -std::sin(ang));
            for (float t = 0.15f; t <= L.width; t += 0.05f)
            {
                const glm::vec3 q = L.hinge + dir * t + glm::vec3(0, 1.0f, 0);
                for (const auto& c : muros)
                {
                    const glm::vec3 a = c.minPoint, b = c.maxPoint;
                    if (q.x <= a.x || q.x >= b.x || q.y <= a.y || q.y >= b.y || q.z <= a.z || q.z >= b.z) continue;
                    const float pen = std::min({ q.x - a.x, b.x - q.x, q.z - a.z, b.z - q.z });
                    if (pen > peor)
                    {
                        peor = pen;
                        muro = "(" + std::to_string(a.x) + "," + std::to_string(a.z) + ")-(" + std::to_string(b.x) + "," + std::to_string(b.z) + ")";
                    }
                }
            }
        }
        const bool hojaLibre = peor < 0.03f;
        const bool ok = abre && cruza && hojaLibre;
        if (!ok) ++fallas;
        std::cout << (ok ? "  [OK]   " : "  [FALLA] ") << p.id << " (piso " << p.floor << ")" << (bloqueada ? " [estaba bloqueada]" : "")
                  << ": abre " << (abre ? "si" : "NO") << ", se cruza " << (cruza ? "si" : "NO") << " (avance " << avance << " m)"
                  << ", hoja " << (hojaLibre ? "libre" : "DENTRO DE " + muro + " " + std::to_string(peor) + " m")
                  << " eje(" << p.doorwayAxis.x << "," << p.doorwayAxis.z << ") centro(" << p.doorwayCenter.x << ","
                  << p.doorwayCenter.z << ") semiancho " << p.halfWidth << "\n";
    }
    std::cout << (fallas ? "PUERTAS CON PROBLEMAS: " + std::to_string(fallas) : std::string("TODAS LAS PUERTAS SE ABREN Y SE CRUZAN")) << "\n";
    return fallas ? 1 : 0;
}
