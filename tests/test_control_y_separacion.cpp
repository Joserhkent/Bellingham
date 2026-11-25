// Regresión: (1) cada integrante se puede mover con WASD desde su posición inicial (aunque su caja de
// colisión aparezca rozando un muro o una puerta) y (2) en los simulacros ningún agente se encima sobre
// otro: holgura mínima r_i + r_j + margen (enunciado §8: colisiones y evitación de otros agentes).
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <cmath>
#include <iostream>
#include "core/Platform.h"
#include "core/Model.h"
#include "core/Entity.h"
#include "core/PlayerCollision.h"
#include "core/DoorSystem.h"
#include "nav/NavMesh.h"
#include "sim/CrowdSimulator.h"
#include "app/CommandEval.h"

static int g_fail = 0;
#define CHECK(c, msg) do { if (c) std::cout << "  [OK]   " << msg << "\n"; else { std::cout << "  [FAIL] " << msg << "\n"; ++g_fail; } } while (0)

int main()
{
    grafik::enterProjectRoot();
    if (!grafik::initGlfw()) return 1;
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    GLFWwindow* w = glfwCreateWindow(64, 64, "test", nullptr, nullptr);
    if (!w) return 1;
    glfwMakeContextCurrent(w);
    gladLoadGL(glfwGetProcAddress);
    {
        NavMesh nav;
        if (!nav.load("assets/data/navigation_graph.json", "assets/data/rooms.json")) return 1;
        const auto team = defaultTeam();

        std::cout << "1) Control manual (WASD) desde la posicion inicial de cada integrante\n";
        Model bm("assets/models/pabellon_informatica_p3.obj");
        Entity be(1, "Pabellon", &bm);
        PlayerCollision pc;
        pc.loadColliders("assets/data/wall_colliders.json");
        DoorSystem ds;
        ds.init("assets/data/doors.json", "assets/data/rooms.json");
        ds.update(0.0f, glm::vec3(0.0f), glm::vec3(0, 0, -1), pc);
        CrowdSimulator sim;
        sim.init(&nav, team);
        ScenarioParams p = ScenarioParams::defaults(ScenarioType::Normal);
        p.agentCount = 40;
        sim.loadScenario(p);
        pc.playerRadius = pc.avatarBodyRadius;
        for (const auto& t : team)
        {
            const glm::vec3 s = sim.agents()[sim.findAgentByKey(t.key)].position;
            float best = 0.0f;
            for (glm::vec3 d : { glm::vec3(0, 0, -1), glm::vec3(0, 0, 1), glm::vec3(-1, 0, 0), glm::vec3(1, 0, 0) })
            {
                glm::vec3 q = s;
                pc.isGrounded = true;
                pc.verticalVelocity = 0.0f;
                for (int f = 0; f < 60; ++f) q = pc.resolveFootMovement(q, d * (1.3f / 60.0f), &be, 1.0f / 60.0f);
                best = std::max(best, glm::length(glm::vec2(q.x - s.x, q.z - s.z)));
            }
            CHECK(best > 1.0f, t.name + " avanza con WASD (" + std::to_string(best) + " m en 1 s)");
        }
        // Un solape previo no permite atravesar el muro: hacia dentro sigue bloqueado
        if (!pc.wallColliders.empty())
        {
            const ColliderAABB& c = pc.wallColliders.front();
            const glm::vec3 center = (c.minPoint + c.maxPoint) * 0.5f;
            glm::vec3 start(c.maxPoint.x + pc.playerRadius - 0.05f, c.minPoint.y, center.z);   // 5 cm dentro
            const glm::vec3 q = pc.resolveFootMovement(start, glm::vec3(-0.02f, 0, 0), nullptr, 1.0f / 60.0f);
            CHECK(q.x >= start.x - 1e-5f, "desde un solape no se puede hundir mas en el muro");
        }

        std::cout << "2) Puertas: en emergencia las que se abrieron quedan abiertas\n";
        if (!ds.portals.empty())
        {
            for (bool alarma : { true, false })
            {
                DoorSystem d2;
                d2.init("assets/data/doors.json", "assets/data/rooms.json");
                DoorPortal& pt = d2.portals.front();
                const std::vector<glm::vec3> cerca{ pt.centerPos - glm::vec3(0.0f, 1.2f, 0.0f) };
                for (int f = 0; f < 120; ++f) { d2.autoOpenForAgents(cerca, 1.0f / 60.0f, 1.4f, alarma); d2.update(1.0f / 60.0f, glm::vec3(0, -50, 0), glm::vec3(0, 0, -1), pc); }
                for (int f = 0; f < 600; ++f) { d2.autoOpenForAgents({}, 1.0f / 60.0f, 1.4f, alarma); d2.update(1.0f / 60.0f, glm::vec3(0, -50, 0), glm::vec3(0, 0, -1), pc); }
                const bool abierta = pt.state == DoorState::OPEN || pt.state == DoorState::OPENING;
                const std::string msg = alarma ? "con alarma la puerta sigue abierta 10 s despues del ultimo agente"
                                               : "sin alarma la puerta se cierra sola tras el paso";
                CHECK(abierta == alarma, msg);
            }
        }

        std::cout << "3) Simulacros: sin agentes encimados (holgura minima = margen)\n";
        for (auto ty : { ScenarioType::Fire, ScenarioType::Earthquake, ScenarioType::Congestion })
        {
            CrowdSimulator s2;
            s2.init(&nav, team);
            ScenarioParams sp = ScenarioParams::defaults(ty);
            sp.agentCount = 40;
            s2.loadScenario(sp);
            s2.triggerAlarm();
            float worst = 1e9f;
            for (int k = 0; k < static_cast<int>(120.0f / sp.fixedDt); ++k)
            {
                s2.stepOnce();
                const auto& A = s2.agents();
                for (size_t i = 0; i < A.size(); ++i)
                    for (size_t j = i + 1; j < A.size(); ++j)
                    {
                        if (!A[i].isActive() || !A[j].isActive()) continue;
                        const glm::vec3 d = A[i].position - A[j].position;
                        if (std::abs(d.y) > 1.2f) continue;
                        worst = std::min(worst, std::hypot(d.x, d.z) - (A[i].radius + A[j].radius));
                    }
            }
            CHECK(worst > 0.03f, "escenario " + std::to_string(static_cast<int>(ty)) + ": holgura minima entre agentes " +
                                     std::to_string(worst) + " m");
        }
    }
    glfwDestroyWindow(w);
    glfwTerminate();
    std::cout << (g_fail ? "TEST_CONTROL_Y_SEPARACION: HAY FALLOS\n" : "TEST_CONTROL_Y_SEPARACION: TODAS LAS PRUEBAS PASARON\n");
    return g_fail ? 1 : 0;
}
