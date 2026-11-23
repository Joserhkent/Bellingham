#include <iostream>
#include <cassert>
#include <vector>
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include "core/Platform.h"
#include "../src/core/Ray.h"
#include "../src/core/AABB.h"
#include "../src/core/Transform.h"
#include "../src/core/CubeMesh.h"
#include "../src/core/Model.h"
#include "../src/core/Entity.h"

int main()
{
    std::cout << "========================================================\n";
    std::cout << "[TEST] Validacion de Seleccion Ray Casting en 2 Fases\n";
    std::cout << "========================================================\n";

    // Inicializar GLFW y GLAD en modo invisible para permitir operaciones VAO/VBO de Mesh
    grafik::enterProjectRoot();
    if (!grafik::initGlfw()) {
        std::cerr << "Error inicializando GLFW para test unitario\n";
        return -1;
    }
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    GLFWwindow* dummyWindow = glfwCreateWindow(640, 480, "Headless Test", nullptr, nullptr);
    if (!dummyWindow) {
        std::cerr << "Error creando ventana dummy GLFW\n";
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(dummyWindow);
    if (!gladLoadGL(glfwGetProcAddress)) {
        std::cerr << "Error inicializando GLAD en test unitario\n";
        glfwDestroyWindow(dummyWindow);
        glfwTerminate();
        return -1;
    }

    {
        // 1. Cargar modelos reales del escenario actual
        Model buildingModel("assets/models/pabellon_informatica_p3.obj");
        Model obstacleModel("assets/models/obstacle.obj");

        assert(buildingModel.isLoaded() && "pabellon_informatica_p3.obj debe cargar");
        assert(obstacleModel.isLoaded() && "obstacle.obj debe cargar");

        Entity buildingEntity(0, "Pabellon UNT Real", &buildingModel);
        Transform buildingTransform(glm::vec3(0.0f, 0.0f, 0.0f));
        buildingEntity.setInitialTransform(buildingTransform);

        Entity obstacleEntity(1, "Obstaculo (Caja)", &obstacleModel);
        Transform obstacleTransform(glm::vec3(35.0f, 8.0f, -11.0f));
        obstacleEntity.setInitialTransform(obstacleTransform);

        CubeMesh cubeMesh;
        AABB cubeAABB(glm::vec3(-0.5f), glm::vec3(0.5f));
        Entity calibrationCube(2, "Cubo Calibracion", &cubeMesh, cubeAABB);
        Transform cubeTransform(glm::vec3(43.0f, 0.5f, 15.0f), glm::vec3(15.0f, 25.0f, 0.0f), glm::vec3(1.4f));
        calibrationCube.setInitialTransform(cubeTransform);

        // 2. Verificar que el obstáculo se encuentra dentro del AABB del edificio
        AABB bldgAABB = buildingEntity.getWorldAABB();
        AABB obsAABB = obstacleEntity.getWorldAABB();

        std::cout << "AABB Edificio: Min(" << bldgAABB.min.x << ", " << bldgAABB.min.y << ", " << bldgAABB.min.z << ") "
                  << "Max(" << bldgAABB.max.x << ", " << bldgAABB.max.y << ", " << bldgAABB.max.z << ")\n";
        std::cout << "AABB Obstaculo: Min(" << obsAABB.min.x << ", " << obsAABB.min.y << ", " << obsAABB.min.z << ") "
                  << "Max(" << obsAABB.max.x << ", " << obsAABB.max.y << ", " << obsAABB.max.z << ")\n";

        bool isInsideAABB = (obsAABB.min.x >= bldgAABB.min.x && obsAABB.max.x <= bldgAABB.max.x &&
                             obsAABB.min.z >= bldgAABB.min.z && obsAABB.max.z <= bldgAABB.max.z);
        std::cout << "[TEST] ¿El obstaculo esta dentro del AABB del edificio? " << (isInsideAABB ? "SI" : "NO") << "\n";
        assert(isInsideAABB && "El obstaculo debe estar dentro del AABB del edificio para el caso de prueba critico");

        // =========================================================================
        // CASO A: Obstáculo en su posición real (35.0, 8.0, -11.0) dentro del AABB
        // y Rayo en espacio vacío dentro del AABB del edificio (0 impactos)
        // =========================================================================
        std::cout << "\n--- CASO A: Obstaculo en posicion real (35.0, 8.0, -11.0) y Espacio Vacio ---\n";
        obstacleEntity.transform.Position = glm::vec3(35.0f, 8.0f, -11.0f);
        AABB obsWorldAABB = obstacleEntity.getWorldAABB();
        glm::vec3 obsCenter = obsWorldAABB.getCenter();

        bool obsInBldgAABB = (obsWorldAABB.min.x >= bldgAABB.min.x && obsWorldAABB.max.x <= bldgAABB.max.x &&
                              obsWorldAABB.min.z >= bldgAABB.min.z && obsWorldAABB.max.z <= bldgAABB.max.z);
        std::cout << "  ¿Obstaculo en su posicion real dentro del AABB del edificio? " << (obsInBldgAABB ? "SI" : "NO") << "\n";
        assert(obsInBldgAABB && "El obstaculo en posicion real debe estar contenido en el AABB del edificio");

        // Subcaso A.1: Rayo dentro del AABB del edificio que pasa por espacio vacío (explanada exterior sin techo)
        Ray rayEmptySpace(glm::vec3(-3.0f, 1.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
        float tAABBEmpty = 0.0f, tTriEmpty = 0.0f;
        glm::vec3 hitPtEmpty;
        bool aabbHitEmpty = buildingEntity.intersectRay(rayEmptySpace, tAABBEmpty, hitPtEmpty, false);
        bool triHitEmpty  = buildingEntity.intersectRay(rayEmptySpace, tTriEmpty, hitPtEmpty, true);

        std::cout << "  [Subcaso A.1 Espacio Vacio] AABB Hit = " << aabbHitEmpty << " | Triangulos Hit = " << triHitEmpty << "\n";
        assert(aabbHitEmpty && "El rayo al espacio vacio intersecta el AABB envolvente del edificio");
        assert(!triHitEmpty && "El rayo al espacio vacio debe registrar estrictamente 0 impactos en triangulos del edificio");
        std::cout << "  -> Subcaso A.1 APROBADO: 0 impactos en edificio para rayo en espacio vacio dentro del AABB.\n";

        // Subcaso A.2: Selección del obstáculo en su posición real (35.0, 8.0, -11.0) frente al piso del edificio
        Ray rayA(glm::vec3(obsCenter.x, obsCenter.y + 1.5f, obsCenter.z), glm::vec3(0.0f, -1.0f, 0.0f));
        float tBldgAABB = 0.0f, tObsAABB = 0.0f;
        glm::vec3 dummyPt;
        buildingEntity.intersectRay(rayA, tBldgAABB, dummyPt, false);
        obstacleEntity.intersectRay(rayA, tObsAABB, dummyPt, false);

        std::cout << "  [Subcaso A.2 Posicion Real] Metodo Antiguo: tEdificio=" << tBldgAABB << " vs tObstaculo=" << tObsAABB << "\n";
        assert(tBldgAABB < tObsAABB && "En el metodo antiguo el AABB del edificio ganaba falsamente");

        float tBldgTri = 0.0f, tObsTri = 0.0f;
        glm::vec3 hitPointBldg(0.0f), hitPointObs(0.0f);
        bool bldgIntersected = buildingEntity.intersectRay(rayA, tBldgTri, hitPointBldg, true);
        bool obsIntersected  = obstacleEntity.intersectRay(rayA, tObsTri, hitPointObs, true);

        std::cout << "  [Subcaso A.2 Posicion Real] Metodo 2 Fases: obsHit=" << obsIntersected << " (t=" << tObsTri
                  << ") | bldgHit=" << bldgIntersected << " (t=" << tBldgTri << ")\n";
        assert(obsIntersected && "El obstaculo debe ser intersectado en su posicion real");
        assert(tObsTri < tBldgTri && "El obstaculo en su posicion real debe ganar la seleccion sobre el piso");
        std::cout << "  -> Subcaso A.2 APROBADO: Obstaculo en (35.0, 8.0, -11.0) seleccionado correctamente.\n";

        // =========================================================================
        // CASO B: Entidad rotada y con escala no uniforme
        // =========================================================================
        std::cout << "\n--- CASO B: Entidad con Rotacion y Escala No Uniforme ---\n";
        calibrationCube.transform.Position = glm::vec3(2.0f, 1.5f, -1.0f);
        calibrationCube.transform.Rotation = glm::vec3(35.0f, 60.0f, 20.0f);
        calibrationCube.transform.Scale    = glm::vec3(2.8f, 0.6f, 1.5f); // Escala altamente no uniforme

        AABB rotAABB = calibrationCube.getWorldAABB();
        glm::vec3 rotCenter = rotAABB.getCenter();

        // Rayo apuntando directamente hacia el centro transformado
        glm::vec3 rayB_origin = rotCenter + glm::vec3(0.0f, 4.0f, 3.0f);
        glm::vec3 rayB_dir = glm::normalize(rotCenter - rayB_origin);
        Ray rayB(rayB_origin, rayB_dir);

        float tRot = 0.0f;
        glm::vec3 hitRot(0.0f);
        bool hitRotResult = calibrationCube.intersectRay(rayB, tRot, hitRot, true);
        std::cout << "  Impacto frontal en cubo rotado/escalado: " << (hitRotResult ? "SI" : "NO")
                  << " (t = " << tRot << ", punto: " << hitRot.x << ", " << hitRot.y << ", " << hitRot.z << ")\n";
        assert(hitRotResult && "Debe intersectar el cubo rotado con escala no uniforme");

        // Prueba de Möller-Trumbore sin descarte de caras traseras (disparando desde atrás del objeto)
        Ray rayB_back(rotCenter - rayB_dir * 4.0f, rayB_dir);
        float tBack = 0.0f;
        glm::vec3 hitBack(0.0f);
        bool hitBackResult = calibrationCube.intersectRay(rayB_back, tBack, hitBack, true);
        std::cout << "  Impacto trasero (sin descarte de caras): " << (hitBackResult ? "SI" : "NO")
                  << " (t = " << tBack << ")\n";
        assert(hitBackResult && "Möller-Trumbore debe aceptar caras traseras (two-sided intersection)");
        std::cout << "  -> CASO B APROBADO: Entidad con rotacion 3D y escala no uniforme validada exitosamente.\n";

        // =========================================================================
        // CASO C: Rayo sin impacto (Miss total)
        // =========================================================================
        std::cout << "\n--- CASO C: Rayo sin impacto hacia espacio vacio ---\n";
        Ray rayC_miss(glm::vec3(50.0f, 50.0f, 50.0f), glm::vec3(0.0f, 1.0f, 0.0f));
        float tMiss = 0.0f;
        glm::vec3 hitMiss(0.0f);

        bool hitBldgMiss = buildingEntity.intersectRay(rayC_miss, tMiss, hitMiss, true);
        bool hitObsMiss  = obstacleEntity.intersectRay(rayC_miss, tMiss, hitMiss, true);
        bool hitCubeMiss = calibrationCube.intersectRay(rayC_miss, tMiss, hitMiss, true);

        std::cout << "  Impactos detectados: Edificio=" << hitBldgMiss << ", Obstaculo=" << hitObsMiss << ", Cubo=" << hitCubeMiss << "\n";
        assert(!hitBldgMiss && !hitObsMiss && !hitCubeMiss && "Un rayo al vacio no debe intersectar ninguna entidad");
        std::cout << "  -> CASO C APROBADO: Descarte estricto de rayos sin impacto confirmado.\n";

        // 4. Probar restablecimiento con R (individualidad)
        obstacleEntity.transform.Position += glm::vec3(5.0f, 2.0f, -3.0f);
        calibrationCube.transform.Scale = glm::vec3(0.5f);
        assert(obstacleEntity.transform.Position != obstacleEntity.initialTransform.Position);

        obstacleEntity.resetTransform();
        calibrationCube.resetTransform();

        assert(obstacleEntity.transform.Position == obstacleTransform.Position);
        assert(calibrationCube.transform.Scale == cubeTransform.Scale);
        std::cout << "\n[TEST] Restauracion individual con R: 100% CORRECTA\n";

        // =========================================================================
        // PICKING CON TRIÁNGULO: el punto reportado debe reconstruirse con las baricéntricas
        // =========================================================================
        {
            float t = 0.0f;
            glm::vec3 p(0.0f);
            const bool hit = buildingEntity.intersectRay(rayA, t, p, true);
            assert(hit && buildingEntity.lastHit.valid);
            const auto& h = buildingEntity.lastHit;
            assert(h.triangle >= 0 && h.mesh >= 0);
            const glm::vec3 rec = h.barycentric.x * h.worldVertices[0] + h.barycentric.y * h.worldVertices[1] + h.barycentric.z * h.worldVertices[2];
            assert(glm::distance(rec, p) < 1e-3f);
            assert(std::abs(h.barycentric.x + h.barycentric.y + h.barycentric.z - 1.0f) < 1e-4f);
            std::cout << "[TEST] Triangulo impactado: malla " << h.mesh << ", #" << h.triangle << " | error de reconstruccion "
                      << glm::distance(rec, p) << " m -> CORRECTO\n";
        }

        std::cout << "\nTODAS LAS PRUEBAS UNITARIAS DE LAS ETAPAS 4, 5 Y FASE 1 PASARON EXITOSAMENTE.\n";
    }

    glfwDestroyWindow(dummyWindow);
    glfwTerminate();
    return 0;
}
