#include <iostream>
#include <vector>
#include <cassert>
#include <cmath>
#include <iomanip>
#include <glad/gl.h>
#include <GLFW/glfw3.h>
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
    if (!glfwInit())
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

        // Auditoría Escalera Oeste (-30.0 a -34.0 m en X)
        std::cout << "Auditoria Escalera Oeste (Piso 3 a Planta Baja)...\n";
        testPoint("Descanso Piso 3 Oeste", -30.0f, 0.0f, 6.00f);
        // Tramo 1 (y: 6.00 -> 4.50)
        for (int i = 0; i < 8; ++i)
        {
            float px = -30.5f - (i + 0.5f) * 0.375f;
            float py = 6.00f - (i + 1) * 0.1875f;
            testPoint("EscOeste T1 Peldano " + std::to_string(i + 1), px, -1.00f, py);
        }
        testPoint("Descanso Intermedio 1 Oeste", -34.0f, 0.0f, 4.50f);
        // Tramo 2 (y: 4.50 -> 3.00)
        for (int i = 0; i < 8; ++i)
        {
            float px = -33.5f + (i + 0.5f) * 0.375f;
            float py = 4.50f - (i + 1) * 0.1875f;
            testPoint("EscOeste T2 Peldano " + std::to_string(i + 1), px, 1.00f, py);
        }
        testPoint("Descanso Nivel Piso 2 Oeste", -30.0f, 0.0f, 3.00f);
        // Tramo 3 (y: 3.00 -> 1.50)
        for (int i = 0; i < 8; ++i)
        {
            float px = -30.5f - (i + 0.5f) * 0.375f;
            float py = 3.00f - (i + 1) * 0.1875f;
            testPoint("EscOeste T3 Peldano " + std::to_string(i + 1), px, -1.00f, py);
        }
        testPoint("Descanso Intermedio 2 Oeste", -34.0f, 0.0f, 1.50f);
        // Tramo 4 (y: 1.50 -> 0.00)
        for (int i = 0; i < 8; ++i)
        {
            float px = -33.5f + (i + 0.5f) * 0.375f;
            float py = 1.50f - (i + 1) * 0.1875f;
            testPoint("EscOeste T4 Peldano " + std::to_string(i + 1), px, 1.00f, py);
        }
        testPoint("Planta Baja Oeste", -30.0f, 1.00f, 0.00f);

        // Auditoría Escalera Este (+30.0 a +34.0 m en X)
        std::cout << "Auditoria Escalera Este (Piso 3 a Planta Baja)...\n";
        testPoint("Descanso Piso 3 Este", 30.0f, 0.0f, 6.00f);
        // Tramo 1
        for (int i = 0; i < 8; ++i)
        {
            float px = 30.5f + (i + 0.5f) * 0.375f;
            float py = 6.00f - (i + 1) * 0.1875f;
            testPoint("EscEste T1 Peldano " + std::to_string(i + 1), px, -1.00f, py);
        }
        testPoint("Descanso Intermedio 1 Este", 34.0f, 0.0f, 4.50f);
        // Tramo 2
        for (int i = 0; i < 8; ++i)
        {
            float px = 33.5f - (i + 0.5f) * 0.375f;
            float py = 4.50f - (i + 1) * 0.1875f;
            testPoint("EscEste T2 Peldano " + std::to_string(i + 1), px, 1.00f, py);
        }
        testPoint("Descanso Nivel Piso 2 Este", 30.0f, 0.0f, 3.00f);
        // Tramo 3
        for (int i = 0; i < 8; ++i)
        {
            float px = 30.5f + (i + 0.5f) * 0.375f;
            float py = 3.00f - (i + 1) * 0.1875f;
            testPoint("EscEste T3 Peldano " + std::to_string(i + 1), px, -1.00f, py);
        }
        testPoint("Descanso Intermedio 2 Este", 34.0f, 0.0f, 1.50f);
        // Tramo 4
        for (int i = 0; i < 8; ++i)
        {
            float px = 33.5f - (i + 0.5f) * 0.375f;
            float py = 1.50f - (i + 1) * 0.1875f;
            testPoint("EscEste T4 Peldano " + std::to_string(i + 1), px, 1.00f, py);
        }
        testPoint("Planta Baja Este", 30.0f, 1.00f, 0.00f);

        std::cout << "  -> " << totalPointsAudited << " puntos estaticos auditados exitosamente.\n";
        std::cout << "  -> Error maximo en peldaños: " << maxStepError * 1000.0f << " mm (<= 10.0 mm esperado).\n";
        assert(maxStepError <= 0.01f && "Todos los peldaños deben estar dentro de 1 cm.");

        std::cout << "\n--- PARTE 2: Simulacion Headless de Descenso Continuo (Piso 3 -> PB) ---\n";
        // Waypoints de la trayectoria de evacuación por la Escalera Oeste
        std::vector<glm::vec3> waypoints = {
            glm::vec3(-29.2f, 6.00f, 0.00f),  // Puerta pasillo Piso 3
            glm::vec3(-30.2f, 6.00f, 0.00f),  // Entrada al descanso Piso 3
            glm::vec3(-30.5f, 6.00f, -1.00f), // Inicio Tramo 1 (bajada)
            glm::vec3(-33.5f, 4.50f, -1.00f), // Fin Tramo 1
            glm::vec3(-34.0f, 4.50f, 0.00f),  // Descanso 1 giro
            glm::vec3(-33.5f, 4.50f, 1.00f),  // Inicio Tramo 2 (bajada)
            glm::vec3(-30.5f, 3.00f, 1.00f),  // Fin Tramo 2
            glm::vec3(-30.0f, 3.00f, 0.00f),  // Descanso Piso 2
            glm::vec3(-30.5f, 3.00f, -1.00f), // Inicio Tramo 3 (bajada)
            glm::vec3(-33.5f, 1.50f, -1.00f), // Fin Tramo 3
            glm::vec3(-34.0f, 1.50f, 0.00f),  // Descanso 2 giro
            glm::vec3(-33.5f, 1.50f, 1.00f),  // Inicio Tramo 4 (bajada)
            glm::vec3(-30.5f, 0.00f, 1.00f),  // Llegada Planta Baja
            glm::vec3(-29.2f, 0.00f, 0.00f)   // Salida hacia el Hall Principal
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

                    // Si la separación excede 1 cm o si la velocidad vertical indica caída libre
                    if (gap > 0.01f)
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
        std::cout << "  -> Separacion maxima observada pie-peldaño: " << maxFootGap * 1000.0f << " mm (<= 10.0 mm esperado)\n";
        std::cout << "  -> Cota final alcanzada: " << (currentEyePos.y - playerCollision.eyeHeight) << " m (Planta Baja 0.00 m)\n";
        std::cout << "  -> Caida libre accidental detectada: " << (freeFallDetected ? "SI [FALLA]" : "NO [CORRECTO]") << "\n";

        assert(maxFootGap <= 0.01f && "La separacion de los pies a los peldaños debe ser <= 1 cm en todo momento.");
        assert(!freeFallDetected && "No debe haber caida libre accidental durante el descenso de escaleras.");
        assert(std::abs(currentEyePos.y - playerCollision.eyeHeight - 0.0f) < 0.01f && "Debe llegar a Planta Baja (0.0 m).");

        std::cout << "\n--- PARTE 3: Simulacion Headless de Ascenso Continuo (PB -> Piso 3) ---\n";
        std::vector<glm::vec3> ascentWaypoints = {
            glm::vec3(-29.2f, 0.00f, 0.00f),
            glm::vec3(-30.5f, 0.00f, 1.00f),  // Inicio Tramo 4 (subida)
            glm::vec3(-33.5f, 1.50f, 1.00f),  // Llegada Descanso 2
            glm::vec3(-34.0f, 1.50f, 0.00f),  // Giro Descanso 2
            glm::vec3(-33.5f, 1.50f, -1.00f), // Inicio Tramo 3 (subida)
            glm::vec3(-30.5f, 3.00f, -1.00f), // Llegada Descanso Piso 2
            glm::vec3(-30.0f, 3.00f, 0.00f),  // Giro Descanso Piso 2
            glm::vec3(-30.5f, 3.00f, 1.00f),  // Inicio Tramo 2 (subida)
            glm::vec3(-33.5f, 4.50f, 1.00f),  // Llegada Descanso 1
            glm::vec3(-34.0f, 4.50f, 0.00f),  // Giro Descanso 1
            glm::vec3(-33.5f, 4.50f, -1.00f), // Inicio Tramo 1 (subida)
            glm::vec3(-30.5f, 6.00f, -1.00f), // Llegada Piso 3
            glm::vec3(-30.2f, 6.00f, 0.00f),
            glm::vec3(-29.2f, 6.00f, 0.00f)   // Entrada pasillo Piso 3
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
        std::cout << "  -> Cota final alcanzada: " << (currentEyePos.y - playerCollision.eyeHeight) << " m (Piso 3: 6.00 m esperado)\n";

        assert(maxAscentGap <= 0.015f && "La separacion de los pies en ascenso debe ser <= 1.5 cm.");
        assert(std::abs(currentEyePos.y - playerCollision.eyeHeight - 6.0f) < 0.02f && "Debe alcanzar Piso 3 (6.00 m).");

        std::cout << "\n[TEST FASE 4 EXITOSO] Auditoria de escaleras (descenso Y ascenso continuo) APROBADAS 100%.\n";
    }

    glfwDestroyWindow(dummyWindow);
    glfwTerminate();
    return 0;
}
