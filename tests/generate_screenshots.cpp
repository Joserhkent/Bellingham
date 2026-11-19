#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <iostream>
#include <vector>
#include <sys/stat.h>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb/stb_image_write.h>

#include "../src/core/Shader.h"
#include "../src/core/Camera.h"
#include "../src/core/Transform.h"
#include "../src/core/CubeMesh.h"
#include "../src/core/Model.h"
#include "../src/core/Entity.h"
#include "../src/core/Light.h"
#include "../src/core/Material.h"
#include "../src/core/ShadowMap.h"
#include "../src/core/TextureGenerator.h"
#include "../src/nav/NavGraph.h"
#include "../src/nav/Avatar.h"

static void savePNG(const std::string& path, int width, int height)
{
    std::vector<unsigned char> pixels(width * height * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());

    std::vector<unsigned char> flipped(width * height * 3);
    for (int y = 0; y < height; ++y)
    {
        memcpy(&flipped[y * width * 3], &pixels[(height - 1 - y) * width * 3], width * 3);
    }
    stbi_write_png(path.c_str(), width, height, 3, flipped.data(), width * 3);
    std::cout << "[Captura REAL] Imagen generada: " << path << std::endl;
}

int main()
{
    mkdir("screenshots", 0777);

    if (!glfwInit())
    {
        std::cerr << "Error inicializando GLFW para capturas\n";
        return -1;
    }

    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    const int W = 1280;
    const int H = 720;
    GLFWwindow* window = glfwCreateWindow(W, H, "Captura Screenshots", nullptr, nullptr);
    if (!window)
    {
        glfwTerminate();
        return -1;
    }

    glfwMakeContextCurrent(window);
    if (!gladLoadGL(glfwGetProcAddress))
    {
        glfwDestroyWindow(window);
        glfwTerminate();
        return -1;
    }

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);

    {
        Shader modelShader("shaders/model.vert", "shaders/model.frag");
        Shader lineShader("shaders/line.vert", "shaders/line.frag");
        Shader shadowDepthShader("shaders/shadow_depth.vert", "shaders/shadow_depth.frag");

        ShadowMap shadowMap(2048, 2048);
        shadowMap.init();

        unsigned int floorTex = TextureGenerator::createCheckerboard(512, 512, 32);
        unsigned int hazardTex = TextureGenerator::createHazardStripes(512, 512, 40);
        unsigned int specGridTex = TextureGenerator::createSpecularGrid(512, 512, 32);

        CubeMesh cubeMesh;
        AABB cubeAABB(glm::vec3(-0.5f), glm::vec3(0.5f));
        Model buildingModel("assets/models/building.obj");
        Model obstacleModel("assets/models/obstacle.obj");

        Entity building(0, "Edificio", &buildingModel);
        building.tintColor = glm::vec3(0.92f, 0.94f, 0.98f);
        building.material.ambient = glm::vec3(0.20f);
        building.material.diffuse = glm::vec3(0.85f);
        building.material.specular = glm::vec3(0.35f);
        building.material.shininess = 32.0f;

        Entity obstacle(1, "Obstaculo", &obstacleModel);
        obstacle.setInitialTransform(Transform(glm::vec3(-1.0f, 0.0f, 3.5f)));
        obstacle.tintColor = glm::vec3(0.95f, 0.50f, 0.20f);
        obstacle.material.ambient = glm::vec3(0.25f);
        obstacle.material.diffuse = glm::vec3(0.90f);
        obstacle.material.specular = glm::vec3(0.60f);
        obstacle.material.shininess = 64.0f;
        obstacle.material.diffuseMap = hazardTex;
        obstacle.material.hasDiffuseMap = true;

        Entity cube(2, "Cubo Calibracion", &cubeMesh, cubeAABB);
        cube.setInitialTransform(Transform(glm::vec3(6.5f, 1.0f, -1.0f), glm::vec3(15.0f, 25.0f, 0.0f), glm::vec3(1.4f)));
        cube.tintColor = glm::vec3(1.0f);
        cube.material.ambient = glm::vec3(0.30f);
        cube.material.diffuse = glm::vec3(0.80f);
        cube.material.specular = glm::vec3(1.0f);
        cube.material.shininess = 128.0f;
        cube.material.diffuseMap = floorTex;
        cube.material.hasDiffuseMap = true;
        cube.material.specularMap = specGridTex;
        cube.material.hasSpecularMap = true;

        NavGraph navGraph;
        navGraph.updateDynamicObstacle(obstacle.getWorldAABB(), 0.35f, 2.0f);
        std::vector<int> activePath = navGraph.findPathAStar(0, 7);

        std::vector<Avatar> teamAvatars = {
            Avatar("Joserh Kent (Líder)", glm::vec3(0.10f, 0.85f, 0.70f), 3.2f, 0.4f, 0, 7, "Salida de Emergencia Este"),
            Avatar("Jean Pierre", glm::vec3(0.95f, 0.55f, 0.15f), 2.9f, 0.9f, 0, 7, "Salida de Emergencia Este"),
            Avatar("Joaquin Charcape", glm::vec3(0.85f, 0.30f, 0.85f), 2.7f, 1.4f, 2, 0, "Salida Principal Oeste"),
            Avatar("Alex Velasquez", glm::vec3(0.35f, 0.90f, 0.20f), 3.0f, 1.8f, 6, 0, "Salida Principal Oeste"),
            Avatar("Arnold Vasquez", glm::vec3(0.95f, 0.85f, 0.20f), 2.6f, 2.2f, 1, 7, "Salida de Emergencia Este")
        };

        for (size_t i = 0; i < teamAvatars.size(); ++i)
        {
            std::vector<int> p = navGraph.findPathAStar(teamAvatars[i].startNodeId, teamAvatars[i].goalNodeId);
            teamAvatars[i].setPath(navGraph.getPathWaypoints(p));
            teamAvatars[i].transform.Position.x += (static_cast<float>(i % 3) - 1.0f) * 0.25f;
            teamAvatars[i].transform.Position.z += (i % 2 == 0 ? 0.2f : -0.2f);
        }

        Camera cam(glm::vec3(0.0f, 6.0f, 15.0f), glm::vec3(0.0f, 1.0f, 0.0f), -90.0f, -20.0f);
        float aspect = static_cast<float>(W) / static_cast<float>(H);

        DirectionalLight dirLight;
        PointLight pointLight;
        SpotLight spotLight;
        EmergencyLighting emergency;

        auto renderScene = [&](LightingModel lm, bool emActive, int selectedIndex)
        {
            glm::mat4 view = cam.getViewMatrix();
            glm::mat4 proj = cam.getProjectionMatrix(aspect);
            glm::mat4 lsm = shadowMap.computeLightSpaceMatrix(dirLight.direction, glm::vec3(0.0f), 18.0f);

            // Pase de sombras
            if (shadowMap.enabled)
            {
                shadowMap.bindForWriting();
                shadowDepthShader.use();
                shadowDepthShader.setMat4("lightSpaceMatrix", lsm);
                building.draw(shadowDepthShader);
                obstacle.draw(shadowDepthShader);
                cube.draw(shadowDepthShader);
                for (const auto& av : teamAvatars) av.draw(shadowDepthShader);
                shadowMap.unbindWriting(W, H);
            }

            // Pase de color
            glViewport(0, 0, W, H);
            glClearColor(0.08f, 0.10f, 0.14f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

            modelShader.use();
            modelShader.setMat4("view", view);
            modelShader.setMat4("projection", proj);
            modelShader.setVec3("viewPos", cam.Position);
            modelShader.setMat4("lightSpaceMatrix", lsm);
            modelShader.setInt("u_LightingModel", (lm == LightingModel::PHONG) ? 0 : 1);
            modelShader.setBool("u_ShadowsEnabled", shadowMap.enabled);
            modelShader.setFloat("u_ShadowBias", shadowMap.bias);
            modelShader.setBool("u_EmergencyActive", emActive);
            modelShader.setVec3("u_EmergencyColor", emergency.color);
            modelShader.setFloat("u_EmergencyStrobeFreq", emergency.strobeFrequency);
            modelShader.setFloat("u_EmergencyIntensity", emergency.intensity);
            modelShader.setFloat("u_Time", 1.25f);

            modelShader.setVec3("dirLight.direction", dirLight.direction);
            modelShader.setVec3("dirLight.color", dirLight.color);
            modelShader.setFloat("dirLight.ambientIntensity", dirLight.ambientIntensity);
            modelShader.setFloat("dirLight.diffuseIntensity", dirLight.diffuseIntensity);
            modelShader.setFloat("dirLight.specularIntensity", dirLight.specularIntensity);
            modelShader.setBool("dirLight.enabled", dirLight.enabled);

            modelShader.setVec3("pointLight.position", pointLight.position);
            modelShader.setVec3("pointLight.color", pointLight.color);
            modelShader.setFloat("pointLight.constant", pointLight.constant);
            modelShader.setFloat("pointLight.linear", pointLight.linear);
            modelShader.setFloat("pointLight.quadratic", pointLight.quadratic);
            modelShader.setFloat("pointLight.ambientIntensity", pointLight.ambientIntensity);
            modelShader.setFloat("pointLight.diffuseIntensity", pointLight.diffuseIntensity);
            modelShader.setFloat("pointLight.specularIntensity", pointLight.specularIntensity);
            modelShader.setBool("pointLight.enabled", pointLight.enabled);

            modelShader.setVec3("spotLight.position", spotLight.position);
            modelShader.setVec3("spotLight.direction", spotLight.direction);
            modelShader.setVec3("spotLight.color", spotLight.color);
            modelShader.setFloat("spotLight.cutOff", spotLight.cutOff);
            modelShader.setFloat("spotLight.outerCutOff", spotLight.outerCutOff);
            modelShader.setFloat("spotLight.constant", spotLight.constant);
            modelShader.setFloat("spotLight.linear", spotLight.linear);
            modelShader.setFloat("spotLight.quadratic", spotLight.quadratic);
            modelShader.setFloat("spotLight.ambientIntensity", spotLight.ambientIntensity);
            modelShader.setFloat("spotLight.diffuseIntensity", spotLight.diffuseIntensity);
            modelShader.setFloat("spotLight.specularIntensity", spotLight.specularIntensity);
            modelShader.setBool("spotLight.enabled", spotLight.enabled);

            shadowMap.bindForReading(GL_TEXTURE2);
            modelShader.setInt("shadowMap", 2);

            building.isSelected = (selectedIndex == 0);
            obstacle.isSelected = (selectedIndex == 1);
            cube.isSelected = (selectedIndex == 2);

            building.draw(modelShader);
            obstacle.draw(modelShader);
            cube.draw(modelShader);
            for (const auto& av : teamAvatars) av.draw(modelShader);

            navGraph.draw(view, proj, lineShader, activePath);
            glFlush();
        };

        // 1. Captura de selección del obstáculo
        renderScene(LightingModel::BLINN_PHONG, false, 1);
        savePNG("screenshots/1_seleccion_obstaculo.png", W, H);

        // 2. Captura de sombras dinámicas
        cam.reset(glm::vec3(8.0f, 10.0f, 12.0f), -125.0f, -30.0f);
        renderScene(LightingModel::BLINN_PHONG, false, -1);
        savePNG("screenshots/2_sombras_dinamicas.png", W, H);

        // 3. Captura comparativa de modelo Phong vs Blinn-Phong
        cam.reset(glm::vec3(6.5f, 2.0f, 2.5f), -90.0f, -10.0f);
        renderScene(LightingModel::PHONG, false, 2);
        savePNG("screenshots/3_modo_phong.png", W, H);
        renderScene(LightingModel::BLINN_PHONG, false, 2);
        savePNG("screenshots/3_modo_blinn_phong.png", W, H);

        // 4. Captura de alerta de emergencia activada
        cam.reset(glm::vec3(0.0f, 6.0f, 15.0f), -90.0f, -20.0f);
        renderScene(LightingModel::BLINN_PHONG, true, -1);
        savePNG("screenshots/4_alerta_emergencia_activada.png", W, H);

        // 5. Captura de multitud con los 5 integrantes evacuando en cápsulas
        cam.reset(glm::vec3(-2.0f, 7.5f, 10.0f), -90.0f, -35.0f);
        renderScene(LightingModel::BLINN_PHONG, true, -1);
        savePNG("screenshots/5_multitud_5_avatares_evacuacion.png", W, H);

        glDeleteTextures(1, &floorTex);
        glDeleteTextures(1, &hazardTex);
        glDeleteTextures(1, &specGridTex);
        shadowMap.cleanUp();
        Avatar::cleanupStaticBuffers();
    }

    glfwDestroyWindow(window);
    glfwTerminate();
    std::cout << "[Capturas] Todas las capturas fueron generadas exitosamente en ./screenshots/\n";
    return 0;
}
