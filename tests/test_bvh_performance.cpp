#include <iostream>
#include <vector>
#include <cassert>
#include <chrono>
#include <cmath>
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include "../src/core/Ray.h"
#include "../src/core/Model.h"

int main()
{
    std::cout << "========================================================\n";
    std::cout << "[TEST FASE 3] Aceleracion Espacial BVH (Bounding Volume Hierarchy)\n";
    std::cout << "========================================================\n";

    // 1. Inicializar contexto OpenGL headless para creación de buffers VAO/VBO
    if (!glfwInit())
    {
        std::cerr << "Error crítico: no se pudo inicializar GLFW.\n";
        return -1;
    }
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* dummyWindow = glfwCreateWindow(640, 480, "BVH Headless Test", nullptr, nullptr);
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
        // 2. Cargar el modelo 3D del Pabellón de Informática (Piso 3)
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

        Model model(modelPath);

        assert(model.isLoaded() && "El modelo del pabellon de informatica debe cargar correctamente.");
        assert(!model.meshes.empty() && "Debe tener al menos una malla.");

        const auto& mesh = model.meshes[0];
        assert(mesh.bvh.isBuilt && "El BVH debe haberse construido automaticamente en setupMesh.");
        assert(!mesh.bvh.nodes.empty() && "El arbol BVH debe contener nodos.");

        size_t numTriangles = mesh.indices.empty() ? (mesh.vertices.size() / 3) : (mesh.indices.size() / 3);
        std::cout << "Modelo Cargado: " << modelPath << "\n";
        std::cout << "  Triángulos totales en malla: " << numTriangles << "\n";
        std::cout << "  Nodos en árbol BVH: " << mesh.bvh.nodes.size() << "\n";
        std::cout << "  Nodo raíz AABB: Min(" << mesh.bvh.nodes[0].bounds.min.x << ", "
                  << mesh.bvh.nodes[0].bounds.min.y << ", " << mesh.bvh.nodes[0].bounds.min.z << ") "
                  << "Max(" << mesh.bvh.nodes[0].bounds.max.x << ", "
                  << mesh.bvh.nodes[0].bounds.max.y << ", " << mesh.bvh.nodes[0].bounds.max.z << ")\n";

        // 3. Generar conjunto de rayos de prueba (rayos verticales, oblicuos y de miss)
        std::vector<Ray> testRays;

        // Rejilla de rayos verticales cubriendo el pabellón (-30 a +30 en X, -10 a +10 en Z)
        for (float x = -28.0f; x <= 28.0f; x += 3.5f)
        {
            for (float z = -9.0f; z <= 9.0f; z += 2.0f)
            {
                testRays.emplace_back(glm::vec3(x, 5.0f, z), glm::vec3(0.0f, -1.0f, 0.0f));
            }
        }

        // Rayos horizontales y diagonales a través de pasillos y vanos
        for (float z = -1.0f; z <= 1.0f; z += 0.5f)
        {
            testRays.emplace_back(glm::vec3(-35.0f, 1.0f, z), glm::vec3(1.0f, 0.0f, 0.0f));
            testRays.emplace_back(glm::vec3(35.0f, 1.0f, z), glm::vec3(-1.0f, 0.0f, 0.0f));
        }

        // Rayos de fallo asegurado (fuera del edificio)
        testRays.emplace_back(glm::vec3(0.0f, 50.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
        testRays.emplace_back(glm::vec3(-80.0f, 10.0f, -80.0f), glm::vec3(-1.0f, 0.0f, 0.0f));

        std::cout << "\nEjecutando " << testRays.size() << " pruebas comparativas (Lineal vs BVH)...\n";

        glm::mat4 modelMat = glm::mat4(1.0f);
        size_t hitsCount = 0;
        size_t missesCount = 0;

        size_t totalLinearTriTests = 0;
        size_t totalBvhAABBTests = 0;
        size_t totalBvhTriTests = 0;

        auto startLinear = std::chrono::high_resolution_clock::now();
        for (const auto& ray : testRays)
        {
            float tLin = 0.0f;
            glm::vec3 hitPtLin(0.0f);
            Vertex vertLin;
            // Forzar búsqueda lineal O(N)
            model.setUseBVH(false);
            bool hitLin = model.intersectRayTriangles(ray, modelMat, tLin, hitPtLin, &vertLin);
            totalLinearTriTests += model.getLastTriTests();

            // Búsqueda acelerada BVH O(log N)
            float tBvh = 0.0f;
            glm::vec3 hitPtBvh(0.0f);
            Vertex vertBvh;
            model.setUseBVH(true);
            bool hitBvh = model.intersectRayTriangles(ray, modelMat, tBvh, hitPtBvh, &vertBvh);
            totalBvhAABBTests += model.getLastAABBTests();
            totalBvhTriTests += model.getLastTriTests();

            // Verificación estricta de equivalencia matemática (Ground Truth)
            assert(hitLin == hitBvh && "BVH y Lineal deben concordar exactamente en si hubo o no impacto.");

            if (hitLin)
            {
                hitsCount++;
                assert(std::abs(tLin - tBvh) < 1e-4f && "La distancia t debe ser idéntica entre BVH y Lineal.");
                assert(glm::distance(hitPtLin, hitPtBvh) < 1e-4f && "El punto de impacto debe ser idéntico.");
                assert(glm::distance(vertLin.Position, vertBvh.Position) < 1e-4f && "El vértice más cercano debe coincidir.");
            }
            else
            {
                missesCount++;
            }
        }
        auto endComparison = std::chrono::high_resolution_clock::now();
        double elapsedMs = std::chrono::duration<double, std::milli>(endComparison - startLinear).count();

        std::cout << "\n--- RESULTADOS OBSERVADOS DE LA AUDITORÍA ESPACIAL ---\n";
        std::cout << "  Impactos verificados: " << hitsCount << " | Rayos sin impacto: " << missesCount << "\n";
        std::cout << "  Total Pruebas de Triángulos en Búsqueda Lineal O(N): " << totalLinearTriTests << "\n";
        std::cout << "  Total Pruebas en BVH O(log N): " << (totalBvhAABBTests + totalBvhTriTests)
                  << " (AABB: " << totalBvhAABBTests << " + Triángulos: " << totalBvhTriTests << ")\n";

        double testReduction = (1.0 - (double)(totalBvhAABBTests + totalBvhTriTests) / (double)totalLinearTriTests) * 100.0;
        double triOnlyReduction = (1.0 - (double)totalBvhTriTests / (double)totalLinearTriTests) * 100.0;
        double speedupTests = (double)totalLinearTriTests / (double)(totalBvhAABBTests + totalBvhTriTests);

        std::cout << "  Reducción neta de pruebas de intersección: " << testReduction << " %\n";
        std::cout << "  Reducción de pruebas de triángulos Möller-Trumbore: " << triOnlyReduction << " %\n";
        std::cout << "  Aceleración Algorítmica Observada (Factor Speedup): " << speedupTests << "x\n";
        std::cout << "  Tiempo total de ejecución de test: " << elapsedMs << " ms\n";

        assert(speedupTests > 5.0 && "BVH debe proporcionar al menos 5x de reducción de pruebas algorítmicas.");
        std::cout << "\n[TEST FASE 3 EXITOSO] Equivalencia geométrica al 100% y aceleración BVH verificada.\n";
    }

    glfwDestroyWindow(dummyWindow);
    glfwTerminate();
    return 0;
}
