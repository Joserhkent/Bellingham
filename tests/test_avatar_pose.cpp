// Pose de los 5 integrantes con el skinning real del motor (misma matemática que model.vert):
//  1) orientación: al avanzar hacia +X los pies (dedos) apuntan hacia +X;
//  2) sentado: la cadera apoya en el asiento y los zapatos llegan al piso;
//  3) huella corporal al caminar (manos incluidas) ≤ radio de colisión usado por el motor.
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include "core/Platform.h"
#include "core/PlayerCollision.h"
#include "nav/Avatar.h"
#include "sim/CrowdSimulator.h"

#include <cmath>
#include <iostream>

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { std::cout << "  [FAIL] " << msg << "\n"; ++fails; } else std::cout << "  [OK]   " << msg << "\n"; } while (0)

int main()
{
    grafik::enterProjectRoot();
    if (!grafik::initGlfw()) return 1;
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    GLFWwindow* w = glfwCreateWindow(64, 64, "pose", nullptr, nullptr);
    if (!w) { std::cout << "[SKIP] sin contexto GL\n"; return 0; }
    glfwMakeContextCurrent(w);
    gladLoadGL(glfwGetProcAddress);

    const char* names[] = { "Joserh Kent", "Jean Pierre", "Joaquin Charcape", "Alex Velasquez", "Arnold Vasquez" };
    float worstReach = 0.0f, worstSide = 0.0f, worstFwd = 0.0f;
    {
        for (const char* nm : names)
        {
            std::cout << "\n" << nm << "\n";
            Avatar av(nm, glm::vec3(1.0f), 1.3f, 0.0f);
            auto model = av.getModel();
            if (!model) { CHECK(false, "modelo cargado"); continue; }

            // 1) Orientación al caminar hacia +X (lo mismo que hace la app con driveFromAgent)
            for (int f = 0; f < 90; ++f) av.driveFromAgent(glm::vec3(0.0f), glm::vec3(1.3f, 0.0f, 0.0f), false, 1.0f / 60.0f);
            glm::vec3 fl, tl, fr, tr;
            const bool ok = av.boneWorldPosition("foot.L", fl) && av.boneWorldPosition("Toe_L", tl) &&
                            av.boneWorldPosition("foot.R", fr) && av.boneWorldPosition("Toe_R", tr);
            glm::vec3 toe = (tl - fl) + (tr - fr);
            toe.y = 0.0f;
            const float facing = ok ? glm::normalize(toe).x : -2.0f;
            CHECK(facing > 0.8f, "camina mirando hacia donde avanza (cos = " + std::to_string(facing) + ")");

            // 3) Huella al caminar: distancia horizontal máxima de cualquier vértice al eje del cuerpo
            float reach = 0.0f, reachSide = 0.0f, reachFwd = 0.0f;
            for (int f = 0; f < 60; ++f)
            {
                av.driveFromAgent(glm::vec3(0.0f), glm::vec3(1.3f, 0.0f, 0.0f), false, 1.0f / 30.0f);
                for (const auto& mesh : model->meshes)
                    for (size_t i = 0; i < mesh.vertices.size(); i += 7)
                    {
                        const glm::vec3 p = av.skinnedWorldPosition(mesh.vertices[i]);
                        if (p.y < 0.75f) continue;   // tren superior (torso, brazos, manos): lo que roza los muros; la zancada se mide aparte
                        reach = std::max(reach, std::hypot(p.x, p.z));
                        reachSide = std::max(reachSide, std::abs(p.z));
                        reachFwd = std::max(reachFwd, std::abs(p.x));
                    }
            }
            worstReach = std::max(worstReach, reach);
            worstSide = std::max(worstSide, reachSide);
            worstFwd = std::max(worstFwd, reachFwd);
            std::cout << "       tren superior al caminar: radio max " << reach << " m, lateral " << reachSide << " m, adelante/atras " << reachFwd << " m\n";

            // 2) Sentado en una carpeta de piso 3: superficie a 8.47 m, mirando hacia +X
            const float floorY = 8.0f, seatH = 0.47f;
            av.sitOnSeatSurface(glm::vec3(5.0f, floorY + seatH, 3.0f), Avatar::yawForDirection(glm::vec3(1, 0, 0)), seatH);
            for (int f = 0; f < 30; ++f) av.getAnimator().updateAnimation(1.0f / 30.0f);
            glm::vec3 pelvis, knee;
            av.boneWorldPosition("pelvis", pelvis);
            av.boneWorldPosition("shin.L", knee);
            float minY = 1e9f;
            for (const auto& mesh : model->meshes)
                for (size_t i = 0; i < mesh.vertices.size(); i += 3) minY = std::min(minY, av.skinnedWorldPosition(mesh.vertices[i]).y);
            const float hip = pelvis.y - (floorY + seatH);
            CHECK(hip > 0.03f && hip < 0.15f, "cadera sobre el asiento (+" + std::to_string(hip) + " m)");
            CHECK(std::abs(minY - floorY) < 0.07f, "zapatos en el piso (desfase " + std::to_string(minY - floorY) + " m)");
            CHECK(knee.x > pelvis.x + 0.25f, "rodillas hacia el frente del asiento");
            av.standUp();
        }
    }
    PlayerCollision pc;
    // La caja de colisión es un prisma de semiancho r alineado a los ejes: al avanzar por un pasillo cubre
    // el alcance lateral y el frontal por separado.
    std::cout << "\nSemiancho de colision del integrante: " << pc.avatarBodyRadius << " m; tren superior: lateral " << worstSide
              << " m, frontal " << worstFwd << " m (radial " << worstReach << " m)\n";
    CHECK(pc.avatarBodyRadius >= worstSide, "la caja cubre manos y brazos de lado (pasillos, marcos de puerta)");
    CHECK(pc.avatarBodyRadius >= worstFwd, "la caja cubre el braceo hacia adelante (muro de frente)");
    CHECK(2.0f * pc.avatarBodyRadius < 0.85f, "el integrante sigue cabiendo por puertas de 0.9 m");
    Avatar::cleanupStaticBuffers();
    glfwDestroyWindow(w);
    glfwTerminate();
    std::cout << (fails ? "\nTEST_AVATAR_POSE: HAY FALLOS\n" : "\nTEST_AVATAR_POSE: TODAS LAS PRUEBAS PASARON\n");
    return fails ? 1 : 0;
}
