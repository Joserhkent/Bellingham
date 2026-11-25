// Hoja de visemas: cada integrante (fila) con cada visema a peso 1 (columna). Evidencia de la sección 9.3 y
// control visual de que la cara no se deforma. Uso: ./build/viseme_sheet salida.png
#include "core/Platform.h"
#include "core/Shader.h"
#include "nav/Avatar.h"
#include "sim/CrowdSimulator.h"
#include "app/CommandEval.h"
#include "voice/Visemes.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb/stb_image_write.h>

#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/gtc/matrix_transform.hpp>
#include <iostream>
#include <vector>

int main(int argc, char** argv)
{
    const std::string out = argc > 1 ? argv[1] : "results/visemas.png";
    grafik::enterProjectRoot();
    if (!grafik::initGlfw()) return 1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    const int cell = 230, cols = 9, rows = 5, W = cell * cols, H = cell * rows;
    GLFWwindow* win = glfwCreateWindow(640, 480, "visemas", nullptr, nullptr);
    if (!win) return 1;
    glfwMakeContextCurrent(win);
    if (!gladLoadGL(glfwGetProcAddress)) return 1;
    GLuint fbo, color, depth;
    glGenFramebuffers(1, &fbo); glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glGenRenderbuffers(1, &color); glBindRenderbuffer(GL_RENDERBUFFER, color);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_RGB8, W, H);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, color);
    glGenRenderbuffers(1, &depth); glBindRenderbuffer(GL_RENDERBUFFER, depth);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, W, H);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth);
    glEnable(GL_DEPTH_TEST);
    glClearColor(0.25f, 0.3f, 0.36f, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    {
        Shader sh("shaders/model.vert", "shaders/model.frag");
        // El mapa de sombras necesita una unidad propia aunque esté desactivado
        sh.use(); sh.setInt("shadowMap", 2);
        const auto team = defaultTeam();
        for (int r = 0; r < rows && r < static_cast<int>(team.size()); ++r)
        {
            Avatar av(team[r].name, team[r].color, 1.0f, 0.0f);
            av.transform.Position = glm::vec3(0.0f); av.transform.Rotation = glm::vec3(0.0f);
            auto model = av.getModel();
            glm::vec3 lo(1e9f), hi(-1e9f);
            for (const auto& m : model->meshes)
                if (m.hasMorphTargets) for (const auto& v : m.baseVertices) { lo = glm::min(lo, v.Position); hi = glm::max(hi, v.Position); }
            const glm::vec3 c = (lo + hi) * 0.5f;
            for (int k = 0; k < cols; ++k)
            {
                // 0 reposo, 1..7 visemas, 8 A de tres cuartos
                for (int q = 0; q < 7; ++q) av.setViseme(kMorphNames[q], (k == q + 1 || (k == 8 && q == 0)) ? 1.0f : 0.0f);
                const float s = k == 8 ? 0.36f : 0.06f;
                const glm::vec3 eye = c + glm::vec3(s, 0.02f, -0.52f);
                glViewport(k * cell, (rows - 1 - r) * cell, cell, cell);
                sh.use();
                sh.setMat4("view", glm::lookAt(eye, c - glm::vec3(0, 0.015f, 0), glm::vec3(0, 1, 0)));
                sh.setMat4("projection", glm::perspective(glm::radians(30.0f), 1.0f, 0.05f, 10.0f));
                sh.setVec3("viewPos", eye);
                sh.setInt("u_LightingModel", 1);
                sh.setBool("dirLight.enabled", true);
                sh.setVec3("dirLight.direction", glm::normalize(glm::vec3(-0.4f, -0.5f, 0.8f)));
                sh.setVec3("dirLight.color", glm::vec3(1));
                sh.setFloat("dirLight.ambientIntensity", 0.9f);
                sh.setFloat("dirLight.diffuseIntensity", 0.9f);
                sh.setFloat("dirLight.specularIntensity", 0.1f);
                sh.setBool("u_GammaCorrection", true);
                av.draw(sh);
            }
        }
        std::vector<unsigned char> px(W * H * 3);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, W, H, GL_RGB, GL_UNSIGNED_BYTE, px.data());
        stbi_flip_vertically_on_write(1);
        stbi_write_png(out.c_str(), W, H, 3, px.data(), W * 3);
        std::cout << "[Visemas] " << out << "\n";
        Avatar::cleanupStaticBuffers();
    }
    glfwDestroyWindow(win);
    glfwTerminate();
}
