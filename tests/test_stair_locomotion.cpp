// Comprueba los peldaños y la locomoción manual en la escalera oeste relevada.
#include "core/Entity.h"
#include "core/Model.h"
#include "core/Platform.h"
#include "core/PlayerCollision.h"

#include <GLFW/glfw3.h>
#include <glad/gl.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>

namespace
{
    bool audit(const Entity& building)
    {
        constexpr float riser = 1.0f / 6.0f;
        constexpr float tread = 0.225f;
        constexpr float startZ = -14.9f;
        constexpr float west = 1.375f;
        constexpr float east = 3.875f;
        constexpr float landingZ = -18.05f;
        float worst = 0.0f;
        unsigned sampled = 0;
        const auto checkSurface = [&](glm::vec3 sample) {
            float distance = 0.0f;
            glm::vec3 hit(0.0f);
            if (!building.intersectRay(Ray(sample + glm::vec3(0, 0.20f, 0), glm::vec3(0, -1, 0)),
                                       distance, hit, true))
                return false;
            const float error = std::abs(hit.y - sample.y);
            worst = std::max(worst, error);
            ++sampled;
            if (error > 0.01f)
                std::cerr << "Superficie esperada en (" << sample.x << ", " << sample.y << ", " << sample.z
                          << "), altura detectada " << hit.y << "\n";
            return error <= 0.01f;
        };

        bool geometryOk = true;
        for (const float base : { 0.0f, 4.0f })
        {
            for (int i = 0; i < 12; ++i)
            {
                const float z = startZ - (static_cast<float>(i) + 0.5f) * tread;
                geometryOk = checkSurface({ east, base + (i + 1) * riser, z }) && geometryOk;
                geometryOk = checkSurface({ west, base + 4.0f - i * riser, z }) && geometryOk;
            }
            geometryOk = checkSurface({ 2.625f, base + 2.0f, landingZ }) && geometryOk;
        }
        std::cout << sampled << " cotas auditadas. Error maximo: " << worst * 1000.0f << " mm\n";
        if (!geometryOk) return false;

        PlayerCollision player;
        if (!player.loadColliders("assets/data/wall_colliders.json")) return false;
        constexpr float dt = 1.0f / 60.0f;
        constexpr float stride = 1.3f * dt;
        for (const float base : { 0.0f, 4.0f })
        {
            std::array<glm::vec3, 4> route{{
                { east, base, -14.45f },
                { east, base + 2.0f, landingZ },
                { west, base + 2.0f, landingZ },
                { west, base + 4.0f, -14.45f }
            }};
            for (int direction = 0; direction < 2; ++direction)
            {
                glm::vec3 feet = route.front();
                player.verticalVelocity = 0.0f;
                player.isGrounded = true;
                for (size_t i = 1; i < route.size(); ++i)
                {
                    bool reached = false;
                    for (int frame = 0; frame < 600; ++frame)
                    {
                        glm::vec3 delta = route[i] - feet;
                        delta.y = 0.0f;
                        const float remaining = glm::length(delta);
                        if (remaining < 0.025f) { reached = true; break; }
                        feet = player.resolveFootMovement(feet, delta * (std::min(stride, remaining) / remaining),
                                                          &building, dt);
                    }
                    if (!reached || std::abs(feet.y - route[i].y) > 0.08f)
                    {
                        std::cerr << "Tramo manual incompleto. Esperado (" << route[i].x << ", " << route[i].y
                                  << ", " << route[i].z << "), obtenido (" << feet.x << ", " << feet.y
                                  << ", " << feet.z << ")\n";
                        return false;
                    }
                }
                std::reverse(route.begin(), route.end());
            }
        }
        std::cout << "Ascenso y descenso manual verificados para ambos niveles.\n";
        return true;
    }
}

int main()
{
    grafik::enterProjectRoot();
    if (!grafik::initGlfw()) return 1;
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    GLFWwindow* window = glfwCreateWindow(64, 64, "Escalera del pabellon", nullptr, nullptr);
    if (!window) { glfwTerminate(); return 1; }
    glfwMakeContextCurrent(window);

    bool passed = false;
    if (gladLoadGL(glfwGetProcAddress))
    {
        Model model("assets/models/pabellon_informatica_p3.obj");
        if (model.isLoaded())
        {
            const Entity building(1, "Pabellon", &model);
            passed = audit(building);
        }
    }
    glfwDestroyWindow(window);
    glfwTerminate();
    return passed ? 0 : 1;
}
