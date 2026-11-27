#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include "core/Platform.h"
#include <glm/glm.hpp>
#include <iostream>
#include <vector>
#include <filesystem>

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
#include "../src/core/MathPipeline.h"
#include "../src/nav/NavMesh.h"
#include "../src/sim/CrowdSimulator.h"
#include "../src/app/CommandEval.h"
#include "../src/nav/Avatar.h"
#include "../src/ui/Gizmo.h"
#include "../src/core/DoorSystem.h"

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

static void drawFrustumWireframe(const std::vector<glm::vec3>& corners,
                                 const glm::vec3& camPos,
                                 const glm::mat4& view,
                                 const glm::mat4& proj,
                                 const Shader& lineShader)
{
    if (corners.size() < 8) return;

    static unsigned int fVAO = 0, fVBO = 0;
    if (fVAO == 0)
    {
        glGenVertexArrays(1, &fVAO);
        glGenBuffers(1, &fVBO);
        glBindVertexArray(fVAO);
        glBindBuffer(GL_ARRAY_BUFFER, fVBO);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(glm::vec3), (void*)0);
        glBindVertexArray(0);
    }

    lineShader.use();
    lineShader.setMat4("view", view);
    lineShader.setMat4("projection", proj);
    lineShader.setMat4("model", glm::mat4(1.0f));

    glBindVertexArray(fVAO);
    glBindBuffer(GL_ARRAY_BUFFER, fVBO);

    // Near plane - Cian
    glm::vec3 nearLines[] = {
        corners[0], corners[1],
        corners[1], corners[2],
        corners[2], corners[3],
        corners[3], corners[0]
    };
    lineShader.setVec3("lineColor", glm::vec3(0.0f, 1.0f, 1.0f));
    glBufferData(GL_ARRAY_BUFFER, sizeof(nearLines), nearLines, GL_DYNAMIC_DRAW);
    glDrawArrays(GL_LINES, 0, 8);

    // Far plane - Magenta
    glm::vec3 farLines[] = {
        corners[4], corners[5],
        corners[5], corners[6],
        corners[6], corners[7],
        corners[7], corners[4]
    };
    lineShader.setVec3("lineColor", glm::vec3(1.0f, 0.2f, 1.0f));
    glBufferData(GL_ARRAY_BUFFER, sizeof(farLines), farLines, GL_DYNAMIC_DRAW);
    glDrawArrays(GL_LINES, 0, 8);

    // Sides - Amarillo
    glm::vec3 sideLines[] = {
        corners[0], corners[4],
        corners[1], corners[5],
        corners[2], corners[6],
        corners[3], corners[7],
        camPos, corners[0],
        camPos, corners[1],
        camPos, corners[2],
        camPos, corners[3]
    };
    lineShader.setVec3("lineColor", glm::vec3(1.0f, 0.95f, 0.15f));
    glBufferData(GL_ARRAY_BUFFER, sizeof(sideLines), sideLines, GL_DYNAMIC_DRAW);
    glDrawArrays(GL_LINES, 0, 16);

    glBindVertexArray(0);
}

int main()
{
    grafik::enterProjectRoot();
    std::filesystem::create_directories("screenshots");
    if (!grafik::initGlfw())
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
        unsigned int tileNormalMap = TextureGenerator::createTileNormalMap(512, 512, 32);
        unsigned int roughnessMap = TextureGenerator::createRoughnessMap(512, 512, 32);

        CubeMesh cubeMesh;
        AABB cubeAABB(glm::vec3(-0.5f), glm::vec3(0.5f));
        Model buildingModel("assets/models/pabellon_informatica_p3.obj");
        Model obstacleModel("assets/models/obstacle.obj");

        Entity building(0, "Pabellon Informatica UNT (Escenario Real)", &buildingModel);
        building.tintColor = glm::vec3(0.92f, 0.94f, 0.98f);
        building.material.ambient = glm::vec3(0.20f);
        building.material.diffuse = glm::vec3(0.85f);
        building.material.specular = glm::vec3(0.35f);
        building.material.shininess = 32.0f;

        Entity obstacle(1, "Obstaculo", &obstacleModel);
        obstacle.setInitialTransform(Transform(glm::vec3(35.0f, 8.0f, -11.0f)));
        obstacle.tintColor = glm::vec3(0.95f, 0.50f, 0.20f);
        obstacle.material.ambient = glm::vec3(0.25f);
        obstacle.material.diffuse = glm::vec3(0.90f);
        obstacle.material.specular = glm::vec3(0.60f);
        obstacle.material.shininess = 64.0f;
        obstacle.material.diffuseMap = hazardTex;
        obstacle.material.hasDiffuseMap = true;
        obstacle.material.normalMap = tileNormalMap;
        obstacle.material.hasNormalMap = true;

        Entity cube(2, "Cubo Calibracion", &cubeMesh, cubeAABB);
        cube.setInitialTransform(Transform(glm::vec3(43.0f, 0.5f, 15.0f), glm::vec3(15.0f, 25.0f, 0.0f), glm::vec3(1.4f)));
        cube.tintColor = glm::vec3(1.0f);
        cube.material.ambient = glm::vec3(0.30f);
        cube.material.diffuse = glm::vec3(0.80f);
        cube.material.specular = glm::vec3(1.0f);
        cube.material.shininess = 128.0f;
        cube.material.diffuseMap = floorTex;
        cube.material.hasDiffuseMap = true;
        cube.material.specularMap = specGridTex;
        cube.material.hasSpecularMap = true;
        cube.material.normalMap = tileNormalMap;
        cube.material.hasNormalMap = true;
        cube.material.roughnessMap = roughnessMap;
        cube.material.hasRoughnessMap = true;

        NavMesh navMesh;
        if (!navMesh.load("assets/data/navigation_graph.json", "assets/data/rooms.json")) return 1;
        const auto team = defaultTeam();
        CrowdSimulator sim;
        sim.init(&navMesh, team);
        ScenarioParams sp = ScenarioParams::defaults(ScenarioType::Fire);
        sp.agentCount = 30;
        sim.loadScenario(sp);
        for (int i = 0; i < 400; ++i) sim.update(0.02f);   // 8 s: rutas de evacuación ya trazadas

        std::vector<Avatar> teamAvatars;
        for (const auto& t : team)
        {
            teamAvatars.emplace_back(t.name, t.color, t.speed, 0.0f);
            teamAvatars.back().isPlaceholder = false;
            const auto& a = sim.agents()[sim.findAgentByKey(t.key)];
            teamAvatars.back().driveFromAgent(a.position, a.velocity, false, 0.016f);
        }
        const auto activePaths = sim.activePaths();

        DoorSystem doorSystem;
        doorSystem.init("assets/data/doors.json", "");

        Camera cam(glm::vec3(43.0f, 28.0f, 35.0f), glm::vec3(0.0f, 1.0f, 0.0f), -90.0f, -25.0f);
        float aspect = static_cast<float>(W) / static_cast<float>(H);

        DirectionalLight dirLight;
        dirLight.direction = glm::normalize(glm::vec3(-0.35f, -1.0f, -0.25f));
        PointLight pointLight;
        pointLight.position = glm::vec3(43.0f, 10.5f, -11.0f);
        SpotLight spotLight;
        spotLight.position = glm::vec3(35.0f, 11.5f, -11.0f);
        spotLight.direction = glm::vec3(0.0f, -1.0f, 0.0f);
        EmergencyLighting emergency;

        Gizmo gizmo;

        auto renderScene = [&](LightingModel lm, bool emActive, int selectedIndex)
        {
            glm::mat4 view = cam.getViewMatrix();
            glm::mat4 proj = cam.getProjectionMatrix(aspect);
            glm::mat4 lsm = shadowMap.computeLightSpaceMatrix(dirLight.direction, glm::vec3(43.0f, 6.0f, -11.0f), 55.0f);

            // Pase de sombras
            if (shadowMap.enabled)
            {
                shadowMap.bindForWriting();
                shadowDepthShader.use();
                shadowDepthShader.setMat4("lightSpaceMatrix", lsm);
                building.draw(shadowDepthShader);
                doorSystem.drawShadow(shadowDepthShader);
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
            modelShader.setBool("u_Blackout", false);
            modelShader.setBool("u_GammaCorrection", true);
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
            doorSystem.draw(modelShader);
            obstacle.draw(modelShader);
            cube.draw(modelShader);
            for (const auto& av : teamAvatars) av.draw(modelShader);

            navMesh.draw(view, proj, lineShader, activePaths, false);
            glFlush();
        };

        // 1. Captura de selección del obstáculo en el pasillo del Piso 3
        cam.reset(glm::vec3(35.0f, 9.5f, -7.5f), -90.0f, -15.0f);
        renderScene(LightingModel::BLINN_PHONG, false, 1);
        savePNG("screenshots/1_seleccion_obstaculo.png", W, H);

        // 2. Captura de sombras dinámicas sobre el pabellón real
        cam.reset(glm::vec3(43.0f, 28.0f, 35.0f), -90.0f, -30.0f);
        renderScene(LightingModel::BLINN_PHONG, false, -1);
        savePNG("screenshots/2_sombras_dinamicas.png", W, H);

        // 3. Captura comparativa de modelo Phong vs Blinn-Phong en cubo de calibración
        cam.reset(glm::vec3(43.0f, 1.8f, 18.5f), -90.0f, -15.0f);
        renderScene(LightingModel::PHONG, false, 2);
        savePNG("screenshots/3_modo_phong.png", W, H);
        renderScene(LightingModel::BLINN_PHONG, false, 2);
        savePNG("screenshots/3_modo_blinn_phong.png", W, H);

        // 4. Captura de alerta de emergencia activada en el pabellón
        cam.reset(glm::vec3(43.0f, 10.5f, -7.0f), -90.0f, -10.0f);
        renderScene(LightingModel::BLINN_PHONG, true, -1);
        savePNG("screenshots/4_alerta_emergencia_activada.png", W, H);

        // 5. Captura de multitud con los 5 integrantes evacuando por el pasillo
        cam.reset(glm::vec3(30.0f, 11.5f, -6.0f), -90.0f, -25.0f);
        renderScene(LightingModel::BLINN_PHONG, true, -1);
        savePNG("screenshots/5_multitud_5_avatares_evacuacion.png", W, H);

        // =====================================================================
        // CAPTURAS ESPECÍFICAS DE LA FASE 2
        // =====================================================================

        // 6. Captura de Viewport Secundario Cenital (PIP) con Frustum de Cámara Principal (Fase 2.c)
        cam.reset(glm::vec3(43.0f, 25.0f, 25.0f), -90.0f, -35.0f);
        renderScene(LightingModel::BLINN_PHONG, false, -1);

        // Renderizar Viewport Secundario PIP
        int pipW = W / 3;
        int pipH = H / 3;
        int pipX = W - pipW - 20;
        int pipY = H - pipH - 20;

        glEnable(GL_SCISSOR_TEST);
        glScissor(pipX, pipY, pipW, pipH);
        glViewport(pipX, pipY, pipW, pipH);

        glClearColor(0.04f, 0.05f, 0.08f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        float pipAspect = static_cast<float>(pipW) / static_cast<float>(pipH);
        glm::mat4 cenView = glm::lookAt(glm::vec3(43.0f, 45.0f, -11.0f), glm::vec3(43.0f, 0.0f, -11.0f), glm::vec3(0.0f, 0.0f, -1.0f));
        glm::mat4 cenProj = glm::ortho(-45.0f * pipAspect, 45.0f * pipAspect, -25.0f, 25.0f, 0.1f, 100.0f);

        modelShader.use();
        modelShader.setMat4("view", cenView);
        modelShader.setMat4("projection", cenProj);
        modelShader.setVec3("viewPos", glm::vec3(43.0f, 45.0f, -11.0f));

        building.draw(modelShader);
        obstacle.draw(modelShader);
        cube.draw(modelShader);

        std::vector<glm::vec3> corners = MathPipeline::computeFrustumCorners(cam.getViewMatrix(), cam.getProjectionMatrix(aspect));
        drawFrustumWireframe(corners, cam.Position, cenView, cenProj, lineShader);

        glDisable(GL_SCISSOR_TEST);
        glViewport(0, 0, W, H);
        glFlush();
        savePNG("screenshots/6_camara_cenital_frustum_pip.png", W, H);

        // 7. Captura de Gizmo 3D de Traslación/Rotación sobre el obstáculo (Fase 2.d)
        cam.reset(glm::vec3(35.0f, 9.5f, -7.5f), -90.0f, -15.0f);
        renderScene(LightingModel::BLINN_PHONG, false, 1);
        gizmo.type = GizmoType::Translate;
        gizmo.hoveredAxis = GizmoAxis::Y;
        gizmo.draw(cam.getViewMatrix(), cam.getProjectionMatrix(aspect), obstacle.transform.Position, lineShader);
        glFlush();
        savePNG("screenshots/7_gizmo_3d_transformacion.png", W, H);

        // 8. Captura de Normal Mapping en espacio tangente y rugosidad (Fase 2.e)
        cam.reset(glm::vec3(43.0f, 1.6f, 17.5f), -90.0f, -12.0f);
        renderScene(LightingModel::BLINN_PHONG, false, 2);
        glFlush();
        savePNG("screenshots/8_normal_mapping_tangente.png", W, H);

        // =====================================================================
        // CAPTURAS ESPECÍFICAS DE LA FASE 3 (ENTORNO REAL PABELLÓN INFORMÁTICA UNT)
        // =====================================================================

        // 9. Captura del Modelo Real del Pabellón de Informática (Planta Baja, Pisos 1-2, Piso 3 y Cubierta)
        cam.reset(glm::vec3(43.0f, 28.0f, 35.0f), -90.0f, -28.0f);
        glViewport(0, 0, W, H);
        glClearColor(0.06f, 0.08f, 0.12f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        modelShader.use();
        modelShader.setMat4("view", cam.getViewMatrix());
        modelShader.setMat4("projection", cam.getProjectionMatrix(aspect));
        modelShader.setVec3("viewPos", cam.Position);
        modelShader.setInt("u_LightingModel", 1); // Blinn-Phong
        modelShader.setVec3("dirLight.direction", dirLight.direction);
        modelShader.setVec3("dirLight.color", dirLight.color);
        modelShader.setFloat("dirLight.diffuseIntensity", dirLight.diffuseIntensity);
        modelShader.setFloat("dirLight.ambientIntensity", dirLight.ambientIntensity);
        modelShader.setFloat("dirLight.specularIntensity", dirLight.specularIntensity);
        modelShader.setBool("u_EmergencyActive", false);
        modelShader.setBool("u_ShadowsEnabled", false);
        modelShader.setInt("u_NumPointLights", 0);
        modelShader.setBool("u_Blackout", false);
        modelShader.setBool("u_GammaCorrection", true);

        building.draw(modelShader);
        glFlush();
        savePNG("screenshots/9_pabellon_informatica_p3_entorno_real.png", W, H);

        // 10. Captura del Grafo de Navegación A* del Pabellón con Escaleras Completas a Planta Baja
        glClear(GL_DEPTH_BUFFER_BIT);
        navMesh.draw(cam.getViewMatrix(), cam.getProjectionMatrix(aspect), lineShader, activePaths, false);
        glFlush();
        savePNG("screenshots/10_grafo_pabellon_p3_sin_colisiones.png", W, H);

        // 11. Captura de la Multitud de 5 Integrantes Evacuando el Piso 3 hacia las Salidas de Planta Baja
        cam.reset(glm::vec3(20.0f, 22.0f, 20.0f), -80.0f, -30.0f);
        glClearColor(0.06f, 0.08f, 0.12f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        modelShader.use();
        modelShader.setMat4("view", cam.getViewMatrix());
        modelShader.setMat4("projection", cam.getProjectionMatrix(aspect));
        modelShader.setVec3("viewPos", cam.Position);
        building.draw(modelShader);
        for (const auto& av : teamAvatars)
        {
            av.draw(modelShader);
        }
        glClear(GL_DEPTH_BUFFER_BIT);
        navMesh.draw(cam.getViewMatrix(), cam.getProjectionMatrix(aspect), lineShader, activePaths, false);
        glFlush();
        savePNG("screenshots/11_evacuacion_5_integrantes_pabellon.png", W, H);

        // 12. Captura de Modo Blackout (Corte de Energía) con Alarma y Evacuación Activa
        glClearColor(0.02f, 0.02f, 0.04f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        modelShader.use();
        modelShader.setBool("u_Blackout", true);
        modelShader.setBool("u_EmergencyActive", true);
        modelShader.setVec3("u_EmergencyColor", glm::vec3(1.0f, 0.08f, 0.04f));
        modelShader.setFloat("u_EmergencyStrobeFreq", 1.5f);
        modelShader.setFloat("u_EmergencyIntensity", 1.4f);
        modelShader.setFloat("u_Time", 1.25f);
        building.draw(modelShader);
        for (const auto& av : teamAvatars)
        {
            av.draw(modelShader);
        }
        glClear(GL_DEPTH_BUFFER_BIT);
        navMesh.draw(cam.getViewMatrix(), cam.getProjectionMatrix(aspect), lineShader, activePaths, false);
        glFlush();
        savePNG("screenshots/12_modo_blackout_corte_energia.png", W, H);

        // =====================================================================
        // CAPTURAS DE VERIFICACIÓN DE BUGS (ENTREGA FORMAL DE BUGS 1, 2, 3, 4)
        // =====================================================================

        // BUG 1 (DESPUÉS): Puertas de doble hoja CERRADAS sin ranuras ni paneles invertidos
        // Ubicación idéntica a la captura del usuario: Terraza Piso 3 frente a DOOR_P3_INGRESO
        for (auto& leaf : doorSystem.leaves) leaf.currentAngle = 0.0f;
        teamAvatars[0].transform.Position = glm::vec3(9.8f, 8.0f, -11.0f);
        teamAvatars[0].transform.Rotation.y = 90.0f;
        cam.reset(glm::vec3(7.2f, 9.35f, -11.0f), 0.0f, -4.0f);
        renderScene(LightingModel::BLINN_PHONG, false, -1);
        savePNG("screenshots/bug1_after_puertas_cerradas.png", W, H);

        // BUG 2 (DESPUÉS): Puertas de doble hoja al ABRIRSE (hojas sólidas girando sobre bisagras exteriores)
        for (auto& leaf : doorSystem.leaves)
        {
            if (leaf.name.find("INGRESO") != std::string::npos || leaf.name.find("LAB_C") != std::string::npos)
            {
                leaf.currentAngle = leaf.targetOpenAngle;
            }
        }
        cam.reset(glm::vec3(7.2f, 9.35f, -11.0f), 0.0f, -4.0f);
        renderScene(LightingModel::BLINN_PHONG, false, -1);
        savePNG("screenshots/bug2_after_puertas_abiertas.png", W, H);

        // BUG 3 (DESPUÉS): Avatar sentado en carpeta/silla de aula (cadera en asiento, muslos horizontales, 90° de flexión)
        for (auto& leaf : doorSystem.leaves) leaf.currentAngle = 0.0f;
        // Anclaje real de assets/data/seats_v2.json (P3_LAB_C_CARPETA_CENTRAL): superficie a 8.47 m, tablero hacia -X
        teamAvatars[0].transform.Position = glm::vec3(20.0f, 8.0f, -16.1f);
        teamAvatars[0].sitOnSeatSurface(glm::vec3(20.59f, 8.47f, -16.475f), Avatar::yawForDirection(glm::vec3(-1, 0, 0)), 0.47f);
        // Transición (raíz y pose a la vez, pies plantados): captura a mitad del gesto y al terminar
        for (int f = 0; f < 42; ++f) teamAvatars[0].tickSit(1.0f / 60.0f);
        cam.reset(glm::vec3(20.45f, 9.0f, -14.3f), -90.0f, -14.0f);
        renderScene(LightingModel::BLINN_PHONG, false, -1);
        savePNG("screenshots/bug3_avatar_sentandose_transicion.png", W, H);
        for (int f = 0; f < 80; ++f) teamAvatars[0].tickSit(1.0f / 60.0f);
        cam.reset(glm::vec3(22.6f, 9.25f, -15.5f), -155.0f, -18.0f);
        renderScene(LightingModel::BLINN_PHONG, false, -1);
        savePNG("screenshots/bug3_after_avatar_sentado.png", W, H);
        cam.reset(glm::vec3(20.45f, 9.0f, -14.3f), -90.0f, -14.0f);   // vista lateral: muslos, rodillas y pies
        renderScene(LightingModel::BLINN_PHONG, false, -1);
        savePNG("screenshots/bug3_after_avatar_sentado_lateral.png", W, H);
        teamAvatars[0].standUp();
        for (int f = 0; f < 60; ++f) teamAvatars[0].tickSit(1.0f / 60.0f);

        // Agachado (Ctrl): media sentadilla con IK de piernas, sin escalar el modelo
        teamAvatars[0].transform.Position = glm::vec3(18.5f, 8.0f, -15.0f);
        teamAvatars[0].transform.Rotation.y = 0.0f;
        teamAvatars[0].isManualControlled = true;
        teamAvatars[0].setCrouch(true);
        for (int f = 0; f < 60; ++f) teamAvatars[0].applyManualLocomotion(glm::vec3(0.0f), 1.0f / 60.0f, glm::vec3(0.0f));
        cam.reset(glm::vec3(16.6f, 9.0f, -15.0f), 0.0f, -12.0f);
        renderScene(LightingModel::BLINN_PHONG, false, -1);
        savePNG("screenshots/avatar_agachado_lateral.png", W, H);
        teamAvatars[0].setCrouch(false);
        for (int f = 0; f < 60; ++f) teamAvatars[0].applyManualLocomotion(glm::vec3(0.0f), 1.0f / 60.0f, glm::vec3(0.0f));
        teamAvatars[0].isManualControlled = false;

        // BUG 4 (DESPUÉS): Tramo de pared completado en Piso 3 hacia la Escuela Profesional
        teamAvatars[0].transform.Position = glm::vec3(10.5f, 8.0f, -10.5f);
        teamAvatars[0].transform.Rotation.y = 0.0f;
        cam.reset(glm::vec3(10.5f, 9.2f, -12.2f), 90.0f, -8.0f);
        renderScene(LightingModel::BLINN_PHONG, false, -1);
        savePNG("screenshots/bug4_after_pared_piso3.png", W, H);

        glDeleteTextures(1, &floorTex);
        glDeleteTextures(1, &hazardTex);
        glDeleteTextures(1, &specGridTex);
        glDeleteTextures(1, &tileNormalMap);
        glDeleteTextures(1, &roughnessMap);
        shadowMap.cleanUp();
        Avatar::cleanupStaticBuffers();
    }

    glfwDestroyWindow(window);
    glfwTerminate();
    std::cout << "[Capturas] Todas las capturas fueron generadas exitosamente en ./screenshots/\n";
    return 0;
}
