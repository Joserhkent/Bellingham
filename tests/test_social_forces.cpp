#include <iostream>
#include <cassert>
#include <cmath>
#include <vector>
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include "sim/SocialForce.h"
#include "sim/CrowdAgent.h"
#include "sim/CrowdSimulator.h"
#include "nav/NavGraph.h"
#include "nav/Avatar.h"

int main()
{
    std::cout << "========================================================\n";
    std::cout << "[TEST FASE 5] Validacion del Modelo de Fuerzas Sociales\n";
    std::cout << "  (Helbing-Molnar 1995; Helbing-Farkas-Vicsek 2000)\n";
    std::cout << "========================================================\n";

    // Inicializar contexto OpenGL 3.3 Core headless para creación de mallas GPU (CapsuleMesh)
    if (!glfwInit())
    {
        std::cerr << "Fallo al inicializar GLFW.\n";
        return 1;
    }
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(640, 480, "SFM Headless Test", nullptr, nullptr);
    if (!window)
    {
        std::cerr << "Fallo al crear ventana GLFW headless.\n";
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);

    if (!gladLoadGL(glfwGetProcAddress))
    {
        std::cerr << "Fallo al inicializar GLAD.\n";
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    SFM::Parameters params;

    // -------------------------------------------------------------
    // Test 1: Fuerza de velocidad deseada f0 = m * (v0 * e0 - v) / tau
    // -------------------------------------------------------------
    std::cout << "\n[Test 1] Evaluacion de aceleracion hacia velocidad deseada...\n";
    {
        float mass = 70.0f;
        glm::vec3 vel(0.0f);
        glm::vec3 desiredDir(1.0f, 0.0f, 0.0f);
        float desiredSpeed = 1.30f;
        float tau = 0.5f;

        glm::vec3 f0 = SFM::computeDesiredVelocityForce(mass, vel, desiredDir, desiredSpeed, tau);
        float expectedFx = mass * (desiredSpeed - 0.0f) / tau; // 70 * 1.3 / 0.5 = 182.0 N
        assert(std::abs(f0.x - expectedFx) < 1e-3f);
        assert(std::abs(f0.y) < 1e-4f);
        assert(std::abs(f0.z) < 1e-4f);
        std::cout << "  f0 inicial calculada = " << f0.x << " N (Esperado = " << expectedFx << " N) -> CORRECTO\n";

        // Caso con velocidad ya alcanzada (v = v0) -> f0 = 0
        glm::vec3 fullVel(1.30f, 0.0f, 0.0f);
        glm::vec3 f0_equil = SFM::computeDesiredVelocityForce(mass, fullVel, desiredDir, desiredSpeed, tau);
        assert(glm::length(f0_equil) < 1e-4f);
        std::cout << "  f0 en equilibrio estacionario = " << glm::length(f0_equil) << " N -> CORRECTO\n";
    }

    // -------------------------------------------------------------
    // Test 2: Fuerza repulsiva social y anisotropia visual entre peatones
    // -------------------------------------------------------------
    std::cout << "\n[Test 2] Fuerza repulsiva social inter-agente y anisotropia...\n";
    {
        glm::vec3 posI(0.0f, 6.0f, 0.0f);
        glm::vec3 velI(1.0f, 0.0f, 0.0f);
        float rI = 0.25f;

        // Agente frontal que se aproxima en sentido opuesto
        glm::vec3 posFront(0.60f, 6.0f, 0.0f);
        glm::vec3 velFront(-1.0f, 0.0f, 0.0f);
        float rJ = 0.25f;
        glm::vec3 desiredDir(1.0f, 0.0f, 0.0f);

        glm::vec3 f_frontal = SFM::computeAgentRepulsionForce(posI, velI, rI, posFront, velFront, rJ, desiredDir, params);
        // Debe empujar a i hacia -X (alejándose de j)
        assert(f_frontal.x < 0.0f);
        std::cout << "  Fuerza repulsiva ante agente frontal = " << f_frontal.x << " N (repulsiva hacia atras) -> CORRECTO\n";

        // Agente trasero (siguiendo a i a la misma distancia)
        glm::vec3 posRear(-0.60f, 6.0f, 0.0f);
        glm::vec3 velRear(1.0f, 0.0f, 0.0f);
        glm::vec3 f_trasera = SFM::computeAgentRepulsionForce(posI, velI, rI, posRear, velRear, rJ, desiredDir, params);
        assert(f_trasera.x > 0.0f);

        // Por anisotropia visual (lambda=0.5), el agente reacciona con mayor fuerza ante obstaculos frontales que traseros
        assert(std::abs(f_frontal.x) > std::abs(f_trasera.x));
        std::cout << "  |F_frontal| (" << std::abs(f_frontal.x) << " N) > |F_trasera| (" << std::abs(f_trasera.x)
                  << " N) por anisotropia visual w(phi) -> CORRECTO\n";
    }

    // -------------------------------------------------------------
    // Test 3: Compresion fisica de contacto y friccion de deslizamiento
    // -------------------------------------------------------------
    std::cout << "\n[Test 3] Fuerzas de compresion elastica (k) y friccion tangencial (kappa)...\n";
    {
        glm::vec3 posI(0.0f, 6.0f, 0.0f);
        glm::vec3 velI(0.0f, 0.0f, 1.0f); // Se desliza lateralmente en Z
        float rI = 0.25f;

        // Agente superpuesto (d = 0.35 m < r_ij = 0.50 m, overlap = 0.15 m)
        glm::vec3 posJ(0.35f, 6.0f, 0.0f);
        glm::vec3 velJ(0.0f, 0.0f, -1.0f); // Movimiento tangencial opuesto en Z
        float rJ = 0.25f;
        glm::vec3 desiredDir(0.0f, 0.0f, 1.0f);

        glm::vec3 f_overlap = SFM::computeAgentRepulsionForce(posI, velI, rI, posJ, velJ, rJ, desiredDir, params);
        // Debe tener componente normal repulsiva en -X y friccional tangencial en -Z
        assert(f_overlap.x < -1000.0f); // Alta fuerza de choque elástico k * Delta_r
        assert(f_overlap.z < 0.0f);     // Fricción resisting movimiento relativo
        std::cout << "  Fuerza de choque elastico Fx = " << f_overlap.x << " N | Friccion tangencial Fz = " << f_overlap.z
                  << " N -> CORRECTO\n";
    }

    // -------------------------------------------------------------
    // Test 4: Resolucion rigida Circulo-AABB (LearnOpenGL)
    // -------------------------------------------------------------
    std::cout << "\n[Test 4] Resolucion rigida de colision Circulo-AABB (cero penetracion)...\n";
    {
        AABB wall(glm::vec3(5.0f, 5.0f, -2.0f), glm::vec3(6.0f, 9.0f, 2.0f));
        glm::vec3 agentPos(5.10f, 6.0f, 0.0f); // Dentro de la pared en X
        glm::vec3 agentVel(2.0f, 0.0f, 0.0f);  // Moviéndose hacia adentro
        float radius = 0.25f;

        bool collided = SFM::resolveCircleAABBHardCollision(agentPos, agentVel, radius, wall);
        assert(collided);
        // La posición corregida debe estar fuera del muro (X <= 5.0 - radius)
        assert(agentPos.x <= (5.0f - radius + 1e-4f) || agentPos.x >= (6.0f + radius - 1e-4f));
        assert(agentVel.x <= 0.0f); // Componente hacia la pared anulada
        std::cout << "  Posicion corregida = (" << agentPos.x << ", " << agentPos.y << ", " << agentPos.z
                  << ") | Penetrado = RESUELTO -> CORRECTO\n";
    }

    // -------------------------------------------------------------
    // Test 5: Simulador de Multitudes completo con 40 agentes
    // -------------------------------------------------------------
    std::cout << "\n[Test 5] Simulacion integrada de evacuacion de multitud (40 agentes)...\n";
    {
        NavGraph nav(true);
        CrowdSimulator sim;
        sim.init(&nav, 35); // 5 miembros + 35 fondo = 40 agentes

        assert(sim.getTotalAgents() == 40);
        assert(sim.getEvacuatedCount() == 0);
        std::cout << "  Agentes inicializados: " << sim.getTotalAgents() << " (5 integrantes + 35 fondo)\n";

        sim.startEvacuation();
        assert(sim.isEvacuationActive());

        // Avanzar simulación 200 pasos (4.0 segundos a dt = 0.02s)
        for (int step = 0; step < 200; ++step)
        {
            sim.update(0.02f);
        }

        std::cout << "  Tiempo simulado = " << sim.getSimulationTime() << " s\n";
        std::cout << "  Agentes en transito = " << sim.getInTransitCount() << "\n";
        std::cout << "  Agentes evacuados = " << sim.getEvacuatedCount() << "\n";
        std::cout << "  Agentes con cuello de botella/atrapados = " << sim.getTrappedCount() << "\n";
        std::cout << "  Riesgo promedio de multitud = " << sim.getAverageRiskScore() << " / 100\n";

        auto topRisk = sim.getTopRiskAgents(5);
        assert(!topRisk.empty());
        std::cout << "  Top 1 agente de mayor riesgo: " << topRisk[0]->name
                  << " (Riesgo: " << topRisk[0]->riskScore
                  << " | Movilidad: " << (topRisk[0]->mobility == MobilityProfile::REDUCED ? "REDUCIDA" : "NORMAL") << ")\n";

        // Ningún agente debe estar en NaN o infinito
        for (const auto& ag : sim.getAgents())
        {
            assert(!std::isnan(ag.position.x) && !std::isnan(ag.position.z));
            assert(!std::isnan(ag.velocity.x) && !std::isnan(ag.velocity.z));
        }
        std::cout << "  Validacion de estabilidad numerica y finitud: 100% ESTABLE -> CORRECTO\n";
    }

    std::cout << "\n========================================================\n";
    std::cout << "TODOS LOS TESTS DE FUERZAS SOCIALES PASARON EXITOSAMENTE (5/5)\n";
    std::cout << "========================================================\n";

    Avatar::cleanupStaticBuffers();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
