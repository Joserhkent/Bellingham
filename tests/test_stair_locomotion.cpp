#include <iostream>
#include <vector>
#include <cassert>
#include <cmath>
#include <iomanip>
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include "core/Platform.h"
#include <glm/glm.hpp>
#include "../src/core/Ray.h"
#include "../src/core/Model.h"
#include "../src/core/Entity.h"
#include "../src/core/PlayerCollision.h"

int main()
{
    std::cout << "========================================================\n";
    std::cout << "[TEST FASE 4] Auditoria Headless de Geometria y Locomocion en Escaleras\n";
    std::cout << "========================================================\n";

    // 1. Inicializar GLFW y GLAD en modo headless
    grafik::enterProjectRoot();
    if (!grafik::initGlfw())
    {
        std::cerr << "Error: no se pudo inicializar GLFW.\n";
        return -1;
    }
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* dummyWindow = glfwCreateWindow(640, 480, "Stair Locomotion Test", nullptr, nullptr);
    if (!dummyWindow)
    {
        std::cerr << "Error creando ventana GLFW.\n";
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(dummyWindow);

    if (!gladLoadGL(glfwGetProcAddress))
    {
        std::cerr << "Error inicializando GLAD.\n";
        glfwDestroyWindow(dummyWindow);
        glfwTerminate();
        return -1;
    }

    {
        // 2. Cargar modelo del pabellón y colisionadores
        std::string modelPath = "assets/models/pabellon_informatica_p3.obj";
        FILE* fp = fopen(modelPath.c_str(), "rb");
        if (!fp)
        {
            modelPath = "../" + modelPath;
        }
        else
        {
            fclose(fp);
        }

        std::string collidersPath = "assets/data/wall_colliders.json";
        FILE* fpCol = fopen(collidersPath.c_str(), "rb");
        if (!fpCol)
        {
            collidersPath = "../" + collidersPath;
        }
        else
        {
            fclose(fpCol);
        }

        Model buildingModel(modelPath);
        assert(buildingModel.isLoaded() && "El modelo arquitectonico debe cargar correctamente.");
        Entity buildingEntity(1, "PabellonInformatica", &buildingModel);

        PlayerCollision playerCollision;
        bool colLoaded = playerCollision.loadColliders(collidersPath);
        assert(colLoaded && "Los colisionadores deben cargar correctamente.");

        std::cout << "\n--- PARTE 1: Verificacion de Cotas de Suelo en Cada Peldaño y Descanso ---\n";
        float maxStepError = 0.0f;
        int totalPointsAudited = 0;

        auto testPoint = [&](const std::string& name, float x, float z, float expectedY) {
            Ray downRay(glm::vec3(x, expectedY + 0.40f, z), glm::vec3(0.0f, -1.0f, 0.0f));
            float tHit = 0.0f;
            glm::vec3 hitPoint(0.0f);
            bool hit = buildingEntity.intersectRay(downRay, tHit, hitPoint, true);
            assert(hit && "El rayo vertical debe detectar el peldaño o descanso.");

            float error = std::abs(hitPoint.y - expectedY);
            if (error > maxStepError) maxStepError = error;
            totalPointsAudited++;

            if (error > 0.01f) // tolerancia de 1 cm
            {
                std::cerr << "  [ERROR] " << name << " en (" << x << ", " << z << "): esperado "
                          << expectedY << " m, obtenido " << hitPoint.y << " m (error " << error * 100.0f << " cm)\n";
                assert(false && "La cota del peldaño supera la tolerancia de 1 cm.");
            }
        };

        // Auditoría Escalera Principal Oeste (X: 2.0 a 7.2 m | Z: -18.6 a -14.0 m)
        std::cout << "Auditoria Escalera Principal Oeste (Piso 3 a Planta Baja en Facultad UNT)...\n";
        testPoint("Descanso Piso 3 Oeste", 7.40f, -17.55f, 8.00f);
        // Tramo 2 (Piso 3 -> Descanso Intermedio P2.5: y: 8.00 -> 6.00 m)
        for (int k = 0; k < 12; ++k)
        {
            float px = 7.05f - k * 0.30f;
            float py = 8.00f - k * (1.0f / 6.0f);
            testPoint("EscOeste T2 Peldano " + std::to_string(k + 1), px, -17.55f, py);
        }
        testPoint("Descanso Intermedio P2.5 Oeste", 2.80f, -16.30f, 6.00f);
        // Tramo 1 (Descanso P2.5 -> Piso 2: y: 6.00 -> 4.00 m)
        for (int k = 0; k < 12; ++k)
        {
            float px = 3.75f + k * 0.30f;
            float py = 6.00f - k * (1.0f / 6.0f);
            testPoint("EscOeste T1 Peldano " + std::to_string(k + 1), px, -15.05f, py);
        }
        testPoint("Descanso Nivel Piso 2 Oeste", 7.40f, -15.05f, 4.00f);
        // Tramo 4 (Piso 2 -> Descanso Intermedio P1.5: y: 4.00 -> 2.00 m)
        for (int k = 0; k < 12; ++k)
        {
            float px = 7.05f - k * 0.30f;
            float py = 4.00f - k * (1.0f / 6.0f);
            testPoint("EscOeste T4 Peldano " + std::to_string(k + 1), px, -17.55f, py);
        }
        testPoint("Descanso Intermedio P1.5 Oeste", 2.80f, -16.30f, 2.00f);
        // Tramo 3 (Descanso P1.5 -> Planta Baja: y: 2.00 -> 0.00 m)
        for (int k = 0; k < 12; ++k)
        {
            float px = 3.75f + k * 0.30f;
            float py = 2.00f - k * (1.0f / 6.0f);
            testPoint("EscOeste T3 Peldano " + std::to_string(k + 1), px, -15.05f, py);
        }
        testPoint("Planta Baja Oeste", 7.40f, -15.05f, 0.00f);

        // Auditoría Escalera Posterior Este (X: 76.0 a 81.2 m | Z: -18.6 a -14.0 m)
        std::cout << "Auditoria Escalera Posterior Este (Piso 3 a Planta Baja en Facultad UNT)...\n";
        testPoint("Descanso Piso 3 Este", 81.50f, -17.55f, 8.00f);
        // Tramo 2 (Piso 3 -> Descanso Intermedio P2.5)
        for (int k = 0; k < 12; ++k)
        {
            float px = 81.05f - k * 0.30f;
            float py = 8.00f - k * (1.0f / 6.0f);
            testPoint("EscEste T2 Peldano " + std::to_string(k + 1), px, -17.55f, py);
        }
        testPoint("Descanso Intermedio P2.5 Este", 76.80f, -16.30f, 6.00f);
        // Tramo 1 (Descanso P2.5 -> Piso 2)
        for (int k = 0; k < 12; ++k)
        {
            float px = 77.75f + k * 0.30f;
            float py = 6.00f - k * (1.0f / 6.0f);
            testPoint("EscEste T1 Peldano " + std::to_string(k + 1), px, -15.05f, py);
        }
        testPoint("Descanso Nivel Piso 2 Este", 81.50f, -15.05f, 4.00f);
        // Tramo 4 (Piso 2 -> Descanso Intermedio P1.5)
        for (int k = 0; k < 12; ++k)
        {
            float px = 81.05f - k * 0.30f;
            float py = 4.00f - k * (1.0f / 6.0f);
            testPoint("EscEste T4 Peldano " + std::to_string(k + 1), px, -17.55f, py);
        }
        testPoint("Descanso Intermedio P1.5 Este", 76.80f, -16.30f, 2.00f);
        // Tramo 3 (Descanso P1.5 -> Planta Baja)
        for (int k = 0; k < 12; ++k)
        {
            float px = 77.75f + k * 0.30f;
            float py = 2.00f - k * (1.0f / 6.0f);
            testPoint("EscEste T3 Peldano " + std::to_string(k + 1), px, -15.05f, py);
        }
        testPoint("Planta Baja Este", 81.50f, -15.05f, 0.00f);

        std::cout << "  -> " << totalPointsAudited << " puntos estaticos auditados exitosamente.\n";
        std::cout << "  -> Error maximo en peldaños: " << maxStepError * 1000.0f << " mm (<= 10.0 mm esperado).\n";
        assert(maxStepError <= 0.01f && "Todos los peldaños deben estar dentro de 1 cm.");

        std::cout << "\n--- PARTE 2: Simulacion Headless de Descenso Continuo (Piso 3 -> PB) ---\n";
        // Waypoints de la trayectoria de evacuación por la Escalera Principal Oeste
        std::vector<glm::vec3> waypoints = {
            glm::vec3(18.0f, 8.00f, -11.0f),  // Pasillo Piso 3 frente a Lab C
            glm::vec3(7.80f, 8.00f, -11.0f),  // Pasillo Piso 3 frente a entrada escalera
            glm::vec3(7.80f, 8.00f, -15.05f), // Entrada descanso Piso 3
            glm::vec3(7.80f, 8.00f, -17.55f), // Descanso frente a Tramo 2
            glm::vec3(7.05f, 8.00f, -17.55f), // Inicio Tramo 2 (bajada a P2.5)
            glm::vec3(3.75f, 6.17f, -17.55f), // Fin Tramo 2
            glm::vec3(2.80f, 6.00f, -17.55f), // Descanso P2.5 oeste
            glm::vec3(2.80f, 6.00f, -15.05f), // Descanso P2.5 giro
            glm::vec3(3.75f, 6.00f, -15.05f), // Inicio Tramo 1 (bajada a P2)
            glm::vec3(7.05f, 4.17f, -15.05f), // Fin Tramo 1
            glm::vec3(7.80f, 4.00f, -15.05f), // Llegada Piso 2 descanso
            glm::vec3(7.80f, 4.00f, -17.55f), // Giro en descanso Piso 2 frente a Tramo 4
            glm::vec3(7.05f, 4.00f, -17.55f), // Inicio Tramo 4 (bajada a P1.5)
            glm::vec3(3.75f, 2.17f, -17.55f), // Fin Tramo 4
            glm::vec3(2.80f, 2.00f, -17.55f), // Descanso P1.5 oeste
            glm::vec3(2.80f, 2.00f, -15.05f), // Descanso P1.5 giro
            glm::vec3(3.75f, 2.00f, -15.05f), // Inicio Tramo 3 (bajada a PB)
            glm::vec3(7.05f, 0.17f, -15.05f), // Fin Tramo 3
            glm::vec3(7.80f, 0.00f, -15.05f), // Llegada Planta Baja descanso
            glm::vec3(7.80f, 0.00f, -11.00f), // Pasillo Planta Baja
            glm::vec3(0.00f, 0.00f, -11.00f)  // Salida puerta principal oeste (Planta Baja)
        };

        glm::vec3 currentEyePos = waypoints[0] + glm::vec3(0.0f, playerCollision.eyeHeight, 0.0f);
        float moveSpeed = 1.6f; // 1.6 m/s (velocidad de paso moderado)
        float dt = 0.016f;      // 60 Hz simulación física
        float maxFootGap = 0.0f;
        int simSteps = 0;
        bool freeFallDetected = false;

        for (size_t wp = 1; wp < waypoints.size(); ++wp)
        {
            glm::vec3 target = waypoints[wp];
            while (true)
            {
                glm::vec3 currentFoot = currentEyePos - glm::vec3(0.0f, playerCollision.eyeHeight, 0.0f);
                glm::vec2 diffHoriz(target.x - currentFoot.x, target.z - currentFoot.z);
                float distHoriz = glm::length(diffHoriz);

                if (distHoriz < 0.05f) break; // Waypoint alcanzado

                glm::vec2 dirHoriz = diffHoriz / distHoriz;
                float stepDist = std::min(distHoriz, moveSpeed * dt);
                glm::vec3 deltaMove(dirHoriz.x * stepDist, 0.0f, dirHoriz.y * stepDist);

                // Ejecución del controlador físico del jugador
                currentEyePos = playerCollision.resolveMovement(currentEyePos, deltaMove, &buildingEntity, dt);
                simSteps++;

                // Verificar distancia al suelo físico
                glm::vec3 newFoot = currentEyePos - glm::vec3(0.0f, playerCollision.eyeHeight, 0.0f);
                Ray checkRay(newFoot + glm::vec3(0.0f, 0.40f, 0.0f), glm::vec3(0.0f, -1.0f, 0.0f));
                float tGround = 0.0f;
                glm::vec3 groundHit(0.0f);
                if (buildingEntity.intersectRay(checkRay, tGround, groundHit, true))
                {
                    float gap = std::abs(newFoot.y - groundHit.y);
                    if (gap > maxFootGap) maxFootGap = gap;

                    // Si la separación excede 1.5 cm
                    if (gap > 0.015f)
                    {
                        std::cerr << "  [ALERTA LOCAMOCION] Separacion excesiva de pie: " << gap * 100.0f
                                  << " cm en pos (" << newFoot.x << ", " << newFoot.y << ", " << newFoot.z << ")\n";
                    }
                }

                if (playerCollision.verticalVelocity < -0.1f)
                {
                    freeFallDetected = true;
                }
            }
        }

        std::cout << "  -> Pasos de simulacion completados: " << simSteps << " frames (a 60 FPS = "
                  << simSteps * dt << " s de recorrido continuo)\n";
        std::cout << "  -> Separacion maxima observada pie-peldaño: " << maxFootGap * 1000.0f << " mm (<= 15.0 mm esperado)\n";
        std::cout << "  -> Cota final alcanzada: " << (currentEyePos.y - playerCollision.eyeHeight) << " m (Planta Baja 0.00 m)\n";
        std::cout << "  -> Caida libre accidental detectada: " << (freeFallDetected ? "SI [FALLA]" : "NO [CORRECTO]") << "\n";

        assert(maxFootGap <= 0.015f && "La separacion de los pies a los peldaños debe ser <= 1.5 cm en todo momento.");
        assert(!freeFallDetected && "No debe haber caida libre accidental durante el descenso de escaleras.");
        assert(std::abs(currentEyePos.y - playerCollision.eyeHeight - 0.0f) < 0.05f && "Debe llegar a Planta Baja (0.0 m).");

        std::cout << "\n--- PARTE 3: Simulacion Headless de Ascenso Continuo (PB -> Piso 3) ---\n";
        // Waypoints de ascenso continuo desde la puerta principal oeste hasta Piso 3
        std::vector<glm::vec3> ascentWaypoints = {
            glm::vec3(0.00f, 0.00f, -11.00f),  // Puerta principal oeste (Planta Baja)
            glm::vec3(7.80f, 0.00f, -11.00f),  // Pasillo Planta Baja
            glm::vec3(7.80f, 0.00f, -15.00f),  // Entrada descanso Planta Baja
            glm::vec3(7.05f, 0.17f, -15.05f),  // Inicio Tramo 3 (subida a P1.5)
            glm::vec3(3.75f, 2.00f, -15.05f),  // Fin Tramo 3
            glm::vec3(2.80f, 2.00f, -15.05f),  // Descanso P1.5 giro
            glm::vec3(2.80f, 2.00f, -17.55f),  // Descanso P1.5 oeste
            glm::vec3(3.75f, 2.17f, -17.55f),  // Inicio Tramo 4 (subida a P2)
            glm::vec3(7.05f, 4.00f, -17.55f),  // Fin Tramo 4
            glm::vec3(7.80f, 4.00f, -17.55f),  // Descanso Piso 2 frente a Tramo 4
            glm::vec3(7.80f, 4.00f, -15.05f),  // Descanso Piso 2 frente a Tramo 1
            glm::vec3(7.05f, 4.17f, -15.05f),  // Inicio Tramo 1 (subida a P2.5)
            glm::vec3(3.75f, 6.00f, -15.05f),  // Fin Tramo 1
            glm::vec3(2.80f, 6.00f, -15.05f),  // Descanso P2.5 giro
            glm::vec3(2.80f, 6.00f, -17.55f),  // Descanso P2.5 oeste
            glm::vec3(3.75f, 6.17f, -17.55f),  // Inicio Tramo 2 (subida a P3)
            glm::vec3(7.05f, 8.00f, -17.55f),  // Fin Tramo 2
            glm::vec3(7.80f, 8.00f, -17.55f),  // Descanso Piso 3 frente a Tramo 2
            glm::vec3(7.80f, 8.00f, -15.05f),  // Descanso Piso 3 frente a entrada
            glm::vec3(7.80f, 8.00f, -11.00f),  // Pasillo Piso 3
            glm::vec3(18.0f, 8.00f, -11.00f)   // Frente a Lab C
        };

        currentEyePos = ascentWaypoints[0] + glm::vec3(0.0f, playerCollision.eyeHeight, 0.0f);
        float maxAscentGap = 0.0f;
        int ascentSteps = 0;

        for (size_t wp = 1; wp < ascentWaypoints.size(); ++wp)
        {
            glm::vec3 target = ascentWaypoints[wp];
            while (true)
            {
                glm::vec3 currentFoot = currentEyePos - glm::vec3(0.0f, playerCollision.eyeHeight, 0.0f);
                glm::vec2 diffHoriz(target.x - currentFoot.x, target.z - currentFoot.z);
                float distHoriz = glm::length(diffHoriz);

                if (distHoriz < 0.05f) break;

                glm::vec2 dirHoriz = diffHoriz / distHoriz;
                float stepDist = std::min(distHoriz, moveSpeed * dt);
                glm::vec3 deltaMove(dirHoriz.x * stepDist, 0.0f, dirHoriz.y * stepDist);

                currentEyePos = playerCollision.resolveMovement(currentEyePos, deltaMove, &buildingEntity, dt);
                ascentSteps++;

                glm::vec3 newFoot = currentEyePos - glm::vec3(0.0f, playerCollision.eyeHeight, 0.0f);
                Ray checkRay(newFoot + glm::vec3(0.0f, 0.40f, 0.0f), glm::vec3(0.0f, -1.0f, 0.0f));
                float tGround = 0.0f;
                glm::vec3 groundHit(0.0f);
                if (buildingEntity.intersectRay(checkRay, tGround, groundHit, true))
                {
                    float gap = std::abs(newFoot.y - groundHit.y);
                    if (gap > maxAscentGap) maxAscentGap = gap;
                }
            }
        }

        std::cout << "  -> Pasos de ascenso completados: " << ascentSteps << " frames ("
                  << ascentSteps * dt << " s)\n";
        std::cout << "  -> Separacion maxima observada pie-peldaño (ascenso): " << maxAscentGap * 1000.0f << " mm\n";
        std::cout << "  -> Cota final alcanzada: " << (currentEyePos.y - playerCollision.eyeHeight) << " m (Piso 3: 8.00 m esperado)\n";

        assert(maxAscentGap <= 0.015f && "La separacion de los pies en ascenso debe ser <= 1.5 cm.");
        assert(std::abs(currentEyePos.y - playerCollision.eyeHeight - 8.0f) < 0.05f && "Debe alcanzar Piso 3 (8.00 m).");

        std::cout << "\n[TEST FASE 4 EXITOSO] Auditoria de escaleras (descenso Y ascenso continuo) APROBADAS 100%.\n";
    }

    glfwDestroyWindow(dummyWindow);
    glfwTerminate();
    return 0;
}
