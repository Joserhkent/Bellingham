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

        // 3. Trazar un rayo desde arriba (techo abierto) apuntando hacia el Cubo de Calibracion
        // El Cubo de Calibracion se encuentra en (6.5, 1.0, -1.0), completamente dentro del AABB del Edificio [-10..10, -0.2..2.5, -7.5..7.5]
        // pero en un area despejada sin techo ni paredes del edificio encima de el.
        AABB cubeWorldAABB = calibrationCube.getWorldAABB();
        glm::vec3 targetPoint = cubeWorldAABB.getCenter();
        glm::vec3 rayOrigin(targetPoint.x, 5.0f, targetPoint.z);
        glm::vec3 rayDir(0.0f, -1.0f, 0.0f);
        Ray ray(rayOrigin, rayDir);

        std::cout << "\nRayo disparado hacia Cubo de Calibracion dentro del AABB del Edificio:\n";
        std::cout << "  Origen: (" << ray.origin.x << ", " << ray.origin.y << ", " << ray.origin.z << ")\n";
        std::cout << "  Direccion: (" << ray.direction.x << ", " << ray.direction.y << ", " << ray.direction.z << ")\n";

        // Prueba 1: Con solo AABB (metodo antiguo defectuoso)
        float tBldgAABB = 0.0f, tCubeAABB = 0.0f;
        glm::vec3 dummyPt;
        bool hitBldgAABB = buildingEntity.intersectRay(ray, tBldgAABB, dummyPt, false);
        bool hitCubeAABB = calibrationCube.intersectRay(ray, tCubeAABB, dummyPt, false);
        std::cout << "\n[Metodo ANTIGUO - Solo AABB]:\n";
        std::cout << "  Edificio AABB hit: " << hitBldgAABB << ", t = " << tBldgAABB << "\n";
        std::cout << "  Cubo AABB hit: " << hitCubeAABB << ", t = " << tCubeAABB << "\n";
        if (hitBldgAABB && hitCubeAABB && tBldgAABB < tCubeAABB)
        {
            std::cout << "  -> FALLO CONFIRMADO EN METODO ANTIGUO: El edificio ganaba falsamente porque tAABB ("
                      << tBldgAABB << ") < tCubo (" << tCubeAABB << ")\n";
        }

        // Prueba 2: Con Möller-Trumbore 2-Fases (metodo NUEVO)
        float tBldgTri = 0.0f, tCubeTri = 0.0f;
        glm::vec3 hitPointBldg(0.0f), hitPointCube(0.0f);
        bool hitBldgTri = buildingEntity.intersectRay(ray, tBldgTri, hitPointBldg, true);
        bool hitCubeTri = calibrationCube.intersectRay(ray, tCubeTri, hitPointCube, true);
        std::cout << "\n[Metodo NUEVO - 2 Fases (AABB + Möller-Trumbore)]:\n";
        std::cout << "  Edificio Triangulo hit: " << hitBldgTri << " (t = " << tBldgTri << ")\n";
        std::cout << "  Cubo Triangulo hit: " << hitCubeTri << " (t = " << tCubeTri << ")\n";

        assert(hitCubeTri && "El cubo debe ser alcanzado geometricamente");
        if (!hitBldgTri || (hitCubeTri && tCubeTri < tBldgTri))
        {
            std::cout << "  -> EXITO TOTAL: El cubo es seleccionado correctamente con precision geometrica!\n";
        }
        else
        {
            assert(false && "El cubo debio ganar la seleccion geometrica");
        }

        // 4. Probar restablecimiento con R (individualidad)
        obstacleEntity.transform.Position += glm::vec3(5.0f, 2.0f, -3.0f);
        calibrationCube.transform.Scale = glm::vec3(0.5f);
        assert(obstacleEntity.transform.Position != obstacleEntity.initialTransform.Position);

        obstacleEntity.resetTransform();
        calibrationCube.resetTransform();

        assert(obstacleEntity.transform.Position == obstacleTransform.Position);
        assert(calibrationCube.transform.Scale == cubeTransform.Scale);
        std::cout << "\n[TEST] Restauracion individual con R: 100% CORRECTA\n";

        std::cout << "\nTODAS LAS PRUEBAS UNITARIAS DE LA ETAPA 4 PASARON EXITOSAMENTE.\n";
    }

    glfwDestroyWindow(dummyWindow);
    glfwTerminate();
    return 0;
}
