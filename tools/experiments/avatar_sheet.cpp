// Hoja de revisión de avatares: cada integrante (fila) en reposo, caminando (4 fases de lado, de frente y de tres
// cuartos) y en alerta, con la luz direccional por defecto del juego y el mismo Avatar::driveFromAgent que usa la
// simulación (clips + IK de piernas/brazos). Sirve para revisar materiales y animaciones sin abrir la aplicación.
// Uso: ./build/avatar_sheet [salida.png] [--detalle]
//   --detalle: primeros planos de cuello y hombros (frente, nuca, lado) en reposo, caminando y en alerta con la
//              cabeza girada, para revisar costuras entre cabeza, cuerpo y ropa al deformarse.
//   --boca:    cara de frente con el visema A al máximo, con y sin la malla de la cabeza (dientes y lengua).
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb/stb_image_write.h>
#include "app/CommandEval.h"
#include "core/Platform.h"
#include "core/Shader.h"
#include "core/Light.h"
#include "nav/Avatar.h"

int main(int argc, char** argv)
{
    grafik::enterProjectRoot();
    const std::string out = argc > 1 ? argv[1] : "results/avatares.png";
    const bool detalle = argc > 2 && std::string(argv[2]) == "--detalle";
    const bool boca = argc > 2 && std::string(argv[2]) == "--boca";
    if (!grafik::initGlfw()) return 1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    const int cw = 220, ch = 330, cols = 9, rows = 5, W = cw * cols, H = ch * rows;
    GLFWwindow* win = glfwCreateWindow(640, 480, "avatares", nullptr, nullptr);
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
        sh.use(); sh.setInt("shadowMap", 2);
        DirectionalLight sun;   // valores por defecto del juego (main.cpp gira el acimut a 130°)
        sun.direction = glm::normalize(glm::vec3(std::cos(glm::radians(130.0f)), -1.2f, std::sin(glm::radians(130.0f))));
        const glm::vec3 fwd(1, 0, 0), side(0, 0, 1);   // el avatar camina hacia +X
        const float dt = 1.0f / 60.0f, speed = 1.3f;
        // GRAFIK_PENDIENTE=-0.74 (bajar) o 0.74 (subir): las columnas de marcha se recorren como una escalera
        // (contrahuella/huella del pabellón: 0.167 / 0.225)
        const float pendiente = std::getenv("GRAFIK_PENDIENTE") ? std::stof(std::getenv("GRAFIK_PENDIENTE")) : 0.0f;
        const glm::vec3 marcha = (fwd + glm::vec3(0, pendiente, 0)) * (pendiente != 0.0f ? 0.6f : speed);

        // Vista por columna: dirección desde la que mira la cámara (relativa al avatar) y estado
        struct Col { const char* what; glm::vec3 dir; };
        const Col colsGeneral[cols] = {
            { "reposo", fwd }, { "reposo", glm::normalize(fwd + side) },
            { "caminar", side }, { "caminar", side }, { "caminar", side }, { "caminar", side },
            { "caminar", fwd }, { "caminar", glm::normalize(fwd - side) }, { "alerta", fwd },
        };
        const Col colsDetalle[cols] = {
            { "reposo", glm::normalize(fwd + side) }, { "reposo", glm::normalize(-fwd + side) },
            { "caminar", glm::normalize(fwd + side) }, { "caminar", glm::normalize(fwd - side) },
            { "caminar", side }, { "caminar", glm::normalize(-fwd - side) },
            { "alerta", fwd }, { "alerta", glm::normalize(fwd - side) }, { "alerta", glm::normalize(-fwd + side) },
        };
        const Col* colsDef = detalle ? colsDetalle : colsGeneral;
        const auto team = defaultTeam();
        if (boca)
        {
            for (int r = 0; r < rows && r < static_cast<int>(team.size()); ++r)
            {
                Avatar av(team[r].name, team[r].color, speed, 0.0f);
                av.isPlaceholder = false;
                for (int i = 0; i < 60; ++i) av.driveFromAgent(glm::vec3(0), glm::vec3(0), false, dt);
                av.setViseme("viseme_A", 1.0f);
                glm::vec3 head;
                av.boneWorldPosition("head", head);
                auto model = av.getModel();
                for (int k = 0; k < 4; ++k)
                {
                    const bool sinCabeza = k % 2 == 1;
                    for (auto& m : model->meshes) m.hidden = sinCabeza && m.materialName.find("FaceBuilder") != std::string::npos;
                    // av mira a -Z: cámara de frente (k 0,1) y de perfil (k 2,3)
                    const glm::vec3 target = head + glm::vec3(0, -0.02f, -0.06f);
                    const glm::vec3 eye = target + (k < 2 ? glm::vec3(0, 0, -0.45f) : glm::vec3(0.45f, 0, -0.05f));
                    glViewport(k * cw, (rows - 1 - r) * ch, cw, ch);
                    sh.use();
                    sh.setMat4("view", glm::lookAt(eye, target, glm::vec3(0, 1, 0)));
                    sh.setMat4("projection", glm::perspective(glm::radians(30.0f), float(cw) / ch, 0.02f, 5.0f));
                    sh.setVec3("viewPos", eye);
                    sh.setInt("u_LightingModel", 1);
                    sh.setBool("dirLight.enabled", true);
                    sh.setVec3("dirLight.direction", glm::normalize(glm::vec3(0.2f, -0.4f, 1.0f)));
                    sh.setVec3("dirLight.color", glm::vec3(1));
                    sh.setFloat("dirLight.ambientIntensity", 0.6f);
                    sh.setFloat("dirLight.diffuseIntensity", 0.8f);
                    sh.setFloat("dirLight.specularIntensity", 0.3f);
                    sh.setBool("u_GammaCorrection", true);
                    sh.setBool("u_ShadowsEnabled", false);
                    av.draw(sh);
                }
                for (auto& m : model->meshes) m.hidden = false;
            }
        }
        for (int r = 0; !boca && r < rows && r < static_cast<int>(team.size()); ++r)
        {
            Avatar av(team[r].name, team[r].color, speed, 0.0f);
            av.isPlaceholder = false;
            // GRAFIK_OCULTAR=<texto>: oculta las mallas cuyo material contiene ese texto (p. ej. "Cuerpo")
            if (const char* ocultar = std::getenv("GRAFIK_OCULTAR"))
                for (auto& m : av.getModel()->meshes) m.hidden = m.materialName.find(ocultar) != std::string::npos;
            glm::vec3 pos(0.0f);
            // Arranque: caminar 3 s para que la orientación y los blends se estabilicen
            for (int i = 0; i < 180; ++i) { pos += marcha * dt; av.driveFromAgent(pos, marcha, false, dt); }
            for (int k = 0; k < cols; ++k)
            {
                const std::string what = colsDef[k].what;
                if (what == "reposo" && std::getenv("GRAFIK_GESTO"))
                {
                    // GRAFIK_GESTO=saludo|hablar|puerta: cada columna de reposo muestra el gesto a 0.8 s de empezar
                    const std::string g = std::getenv("GRAFIK_GESTO");
                    av.playGesture(g == "saludo" ? AvatarGesture::Wave : g == "hablar" ? AvatarGesture::Talk : AvatarGesture::OpenDoor, 3.0f);
                    for (int i = 0; i < 48; ++i) av.driveFromAgent(pos, glm::vec3(0), false, dt);
                }
                else if (what == "reposo")
                    for (int i = 0; i < (k == 0 ? 120 : 20); ++i) av.driveFromAgent(pos, glm::vec3(0), false, dt);
                else if (what == "alerta")
                    for (int i = 0; i < (detalle ? 45 : 60); ++i) av.driveFromAgent(pos, glm::vec3(0), true, dt);
                else
                {
                    // Fases de la zancada: 0.25 s entre columnas de lado; antes de la primera, retomar la marcha
                    const int steps = (k == 2) ? 90 : 15;
                    for (int i = 0; i < steps; ++i) { pos += marcha * dt; av.driveFromAgent(pos, marcha, false, dt); }
                }
                glm::vec3 neck;
                const bool hasNeck = detalle && av.boneWorldPosition("neck", neck);
                const glm::vec3 target = hasNeck ? neck + glm::vec3(0, -0.08f, 0) : av.transform.Position + glm::vec3(0, 0.88f, 0);
                const glm::vec3 eye = target + colsDef[k].dir * (detalle ? 1.1f : 3.4f) + glm::vec3(0, detalle ? 0.05f : 0.15f, 0);
                glViewport(k * cw, (rows - 1 - r) * ch, cw, ch);
                sh.use();
                sh.setMat4("view", glm::lookAt(eye, target, glm::vec3(0, 1, 0)));
                sh.setMat4("projection", glm::perspective(glm::radians(34.0f), float(cw) / ch, 0.05f, 20.0f));
                sh.setVec3("viewPos", eye);
                sh.setInt("u_LightingModel", 1);
                sh.setBool("dirLight.enabled", true);
                sh.setVec3("dirLight.direction", sun.direction);
                sh.setVec3("dirLight.color", sun.color);
                sh.setFloat("dirLight.ambientIntensity", sun.ambientIntensity);
                sh.setFloat("dirLight.diffuseIntensity", sun.diffuseIntensity);
                sh.setFloat("dirLight.specularIntensity", sun.specularIntensity);
                sh.setBool("u_GammaCorrection", true);
                sh.setBool("u_ShadowsEnabled", false);
                av.draw(sh);
            }
        }
        std::vector<unsigned char> px(W * H * 3);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, W, H, GL_RGB, GL_UNSIGNED_BYTE, px.data());
        stbi_flip_vertically_on_write(1);
        stbi_write_png(out.c_str(), W, H, 3, px.data(), W * 3);
        std::cout << "[Avatares] " << out << "\n";
    }
    glfwDestroyWindow(win);
    glfwTerminate();
    return 0;
}
