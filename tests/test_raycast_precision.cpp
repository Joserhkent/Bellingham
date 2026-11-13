#include <iostream>
#include <cassert>
#include <vector>
#include <glad/gl.h>
#include <GLFW/glfw3.h>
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
    if (!glfwInit()) {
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
        // 1. Cargar modelos reales
        Model buildingModel("assets/models/building.obj");
        Model obstacleModel("assets/models/obstacle.obj");

        assert(buildingModel.isLoaded() && "building.obj debe cargar");
        assert(obstacleModel.isLoaded() && "obstacle.obj debe cargar");

        Entity buildingEntity(0, "Edificio Real", &buildingModel);
        Transform buildingTransform(glm::vec3(0.0f, 0.0f, 0.0f));
        buildingEntity.setInitialTransform(buildingTransform);

        Entity obstacleEntity(1, "Obstaculo (Caja)", &obstacleModel);
        Transform obstacleTransform(glm::vec3(-1.0f, 0.0f, 3.5f));
        obstacleEntity.setInitialTransform(obstacleTransform);

        CubeMesh cubeMesh;
        AABB cubeAABB(glm::vec3(-0.5f), glm::vec3(0.5f));
        Entity calibrationCube(2, "Cubo Calibracion", &cubeMesh, cubeAABB);
        Transform cubeTransform(glm::vec3(6.5f, 1.0f, -1.0f), glm::vec3(15.0f, 25.0f, 0.0f), glm::vec3(1.4f));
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
        // CASO A: Obstáculo dentro del AABB del edificio (Selección en 2 Fases)
        // =========================================================================
        std::cout << "\n--- CASO A: Obstaculo dentro del AABB del edificio ---\n";
        // Ubicar obstáculo en una zona abierta dentro del volumen envolvente del edificio (Sala 2)
        obstacleEntity.transform.Position = glm::vec3(6.0f, 0.0f, -2.0f);
        AABB obsWorldAABB = obstacleEntity.getWorldAABB();
        glm::vec3 obsCenter = obsWorldAABB.getCenter();

        bool obsInBldgAABB = (obsWorldAABB.min.x >= bldgAABB.min.x && obsWorldAABB.max.x <= bldgAABB.max.x &&
                              obsWorldAABB.min.z >= bldgAABB.min.z && obsWorldAABB.max.z <= bldgAABB.max.z);
        std::cout << "  ¿Obstaculo dentro del AABB del edificio? " << (obsInBldgAABB ? "SI" : "NO") << "\n";
        assert(obsInBldgAABB && "El obstaculo debe estar contenido en el AABB del edificio");

        Ray rayA(glm::vec3(obsCenter.x, 5.0f, obsCenter.z), glm::vec3(0.0f, -1.0f, 0.0f));
        float tBldgAABB = 0.0f, tObsAABB = 0.0f;
        glm::vec3 dummyPt;
        buildingEntity.intersectRay(rayA, tBldgAABB, dummyPt, false);
        obstacleEntity.intersectRay(rayA, tObsAABB, dummyPt, false);

        std::cout << "  [Metodo Antiguo AABB] tEdificio = " << tBldgAABB << " | tObstaculo = " << tObsAABB << "\n";
        assert(tBldgAABB < tObsAABB && "En el metodo antiguo el edificio ganaba falsamente");

        float tBldgTri = 0.0f, tObsTri = 0.0f;
        glm::vec3 hitPointBldg(0.0f), hitPointObs(0.0f);
        bool bldgIntersected = buildingEntity.intersectRay(rayA, tBldgTri, hitPointBldg, true);
        bool obsIntersected  = obstacleEntity.intersectRay(rayA, tObsTri, hitPointObs, true);

        std::cout << "  [Metodo Nuevo 2 Fases] obsIntersected = " << obsIntersected << " (t=" << tObsTri << ") | bldgIntersected = " << bldgIntersected << " (t=" << tBldgTri << ")\n";
        assert(obsIntersected && "El obstaculo debe ser intersectado por sus triangulos");
        assert(tObsTri < tBldgTri && "El obstaculo debe ganar la seleccion sobre el piso del edificio");
        std::cout << "  -> CASO A APROBADO: El obstaculo gana correctamente por precision geometrica real.\n";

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

        std::cout << "\nTODAS LAS PRUEBAS UNITARIAS DE LA ETAPA 4 Y 5 PASARON EXITOSAMENTE (3/3 CASOS).\n";
    }

    glfwDestroyWindow(dummyWindow);
    glfwTerminate();
    return 0;
}
