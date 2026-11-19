#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <iostream>
#include <vector>
#include <memory>
#include <cmath>
#include <imgui.h>

#include "core/Shader.h"
#include "core/Camera.h"
#include "core/Transform.h"
#include "core/CubeMesh.h"
#include "core/Model.h"
#include "core/Entity.h"
#include "core/Ray.h"
#include "core/AABBRenderer.h"
#include "core/Light.h"
#include "core/Material.h"
#include "core/ShadowMap.h"
#include "core/TextureGenerator.h"
#include "nav/NavGraph.h"
#include "nav/Avatar.h"
#include "ui/Inspector.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb/stb_image_write.h>

// Dimensiones iniciales de la ventana
const unsigned int SCR_WIDTH = 1280;
const unsigned int SCR_HEIGHT = 720;

// Estado global de la cámara
Camera camera(glm::vec3(0.0f, 6.0f, 15.0f), glm::vec3(0.0f, 1.0f, 0.0f), -90.0f, -20.0f);

// Estado del Sistema de Iluminación y Sombras (Etapa 5 / Fase 1)
LightingModel lightingModel = LightingModel::BLINN_PHONG;
DirectionalLight dirLight;
std::vector<PointLight> pointLights;
SpotLight spotLight;
EmergencyLighting emergency;
bool showNavGraph = true;
static std::vector<Avatar>* g_pAvatars = nullptr;

// =============================================================================
// SISTEMA DE NAVEGACIÓN Y CONTROL 3D PROFESIONAL (ETAPA 6)
// =============================================================================
enum class NavMode { Idle, Look, Orbit, Pan, FPS };
static NavMode navMode = NavMode::Idle;
static bool lmbDown = false, lmbDragging = false;
static double lmbPressX = 0.0, lmbPressY = 0.0;
static glm::vec3 orbitPivot(0.0f);
static float orbitDistance = 5.0f;
static float flySpeedScale = 1.0f;
constexpr double DRAG_THRESHOLD_PX = 4.0;

static const char* getNavModeName(NavMode m)
{
    switch (m)
    {
    case NavMode::Idle: return "Idle (Seleccion / Orbitar)";
    case NavMode::Look: return "Look (Fly-Look)";
    case NavMode::Orbit: return "Orbit (Orbitando Objeto)";
    case NavMode::Pan: return "Pan (Desplazamiento Lateral)";
    case NavMode::FPS: return "FPS (Camara Primera Persona)";
    default: return "Desconocido";
    }
}

// Control de entrada del ratón
float lastX = SCR_WIDTH / 2.0f;
float lastY = SCR_HEIGHT / 2.0f;
double currentMouseX = lastX;
double currentMouseY = lastY;
bool firstMouse = true;
bool cursorCaptured = false;

// Estado de selección y Ray Casting
int selectedEntityIndex = 0;
Ray lastRay;
bool lastRayHit = false;
float lastHitDistance = 0.0f;
glm::vec3 lastHitPoint(0.0f);
bool showAABB = true;

// Control de animación
bool autoRotate = false;
float autoRotateSpeed = 35.0f; // grados por segundo

// Control de tiempo entre fotogramas
float deltaTime = 0.0f;
float lastFrame = 0.0f;

// Puntero global a las entidades para el callback de click
std::vector<Entity*> g_Entities;

// Prototipos de funciones
void framebuffer_size_callback(GLFWwindow* window, int width, int height);
void window_focus_callback(GLFWwindow* window, int focused);
void mouse_callback(GLFWwindow* window, double xpos, double ypos);
void mouse_button_callback(GLFWwindow* window, int button, int action, int mods);
void scroll_callback(GLFWwindow* window, double xoffset, double yoffset);
void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods);
void processInput(GLFWwindow* window);
void performRaycastSelection(int windowWidth, int windowHeight, const glm::mat4& view, const glm::mat4& projection);
void glfw_error_callback(int error, const char* description);
void glfw_error_callback(int error, const char* description);
static void setCursorMode(GLFWwindow* window, bool captured);
static void captureScreenshot(const std::string& path, int width, int height);
static float normalizeAngle(float angle);

void glfw_error_callback(int error, const char* description)
{
    std::cerr << "[GLFW Error " << error << "]: " << description << std::endl;
}

static void captureScreenshot(const std::string& path, int width, int height)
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
    std::cout << "[Screenshot] Captura guardada exitosamente: " << path << std::endl;
}

static void setCursorMode(GLFWwindow* window, bool captured)
{
    if (captured)
    {
        glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
        if (glfwRawMouseMotionSupported())
        {
            glfwSetInputMode(window, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);
        }
    }
    else
    {
        if (glfwRawMouseMotionSupported())
        {
            glfwSetInputMode(window, GLFW_RAW_MOUSE_MOTION, GLFW_FALSE);
        }
        glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
    }
}

static float normalizeAngle(float angle)
{
    angle = std::fmod(angle, 360.0f);
    if (angle < 0.0f)
    {
        angle += 360.0f;
    }
    return angle;
}

int main()
{
    glfwSetErrorCallback(glfw_error_callback);

    // 1. Inicialización de GLFW
    if (!glfwInit())
    {
        std::cerr << "Error crítico: no se pudo inicializar GLFW." << std::endl;
        return -1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    // 2. Creación de la ventana
    GLFWwindow* window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT,
                                          "Gemelo Digital - Motor Grafico (OpenGL 3.3 Core + Assimp)",
                                          nullptr, nullptr);
    if (!window)
    {
        std::cerr << "Error crítico: no se pudo crear la ventana GLFW." << std::endl;
        glfwTerminate();
        return -1;
    }

    // 3. Activar contexto OpenGL y sincronización vertical (vsync)
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    // 4. Inicialización de GLAD (Glad 2)
    int version = gladLoadGL((GLADloadfunc)glfwGetProcAddress);
    if (version == 0)
    {
        std::cerr << "Error crítico: no se pudo inicializar GLAD." << std::endl;
        glfwDestroyWindow(window);
        glfwTerminate();
        return -1;
    }

    std::cout << "========================================================\n"
              << "[Motor Grafico] OpenGL version cargada: "
              << GLAD_VERSION_MAJOR(version) << "."
              << GLAD_VERSION_MINOR(version) << "\n"
              << "[Motor Grafico] GPU:  " << glGetString(GL_RENDERER) << "\n"
              << "[Motor Grafico] GLSL: " << glGetString(GL_SHADING_LANGUAGE_VERSION) << "\n"
              << "========================================================" << std::endl;

    // 5. Registro de callbacks propios antes de ImGui para permitir el encadenamiento correcto
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetWindowFocusCallback(window, window_focus_callback);
    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetMouseButtonCallback(window, mouse_button_callback);
    glfwSetScrollCallback(window, scroll_callback);
    glfwSetKeyCallback(window, key_callback);

    setCursorMode(window, false);

    // 6. Configuración de estados de OpenGL
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);

    // Scope interno RAII: asegura que todos los recursos OpenGL se destruyan antes de destruir el contexto
    {
        Inspector inspector;
        inspector.init(window);

        // Compilar shaders del motor
        Shader modelShader("shaders/model.vert", "shaders/model.frag");
        Shader lineShader("shaders/line.vert", "shaders/line.frag");
        Shader shadowDepthShader("shaders/shadow_depth.vert", "shaders/shadow_depth.frag");

        // Inicializar Framebuffer para Shadow Mapping (2048x2048)
        ShadowMap shadowMap(2048, 2048);
        if (!shadowMap.init())
        {
            std::cerr << "[ShadowMap WARN] No se pudo inicializar el mapa de sombras. Continuando sin sombras.\n";
        }

        // Generar texturas de apoyo procedimentales (difusas, franjas de peligro y especulares)
        unsigned int floorTex = TextureGenerator::createCheckerboard(512, 512, 32,
                                                                     glm::vec3(0.82f, 0.83f, 0.86f),
                                                                     glm::vec3(0.68f, 0.69f, 0.72f));
        unsigned int hazardTex = TextureGenerator::createHazardStripes(512, 512, 40,
                                                                       glm::vec3(0.95f, 0.75f, 0.05f),
                                                                       glm::vec3(0.12f, 0.12f, 0.12f));
        unsigned int specGridTex = TextureGenerator::createSpecularGrid(512, 512, 32);

        // Cargar modelos 3D y geometrías
        CubeMesh cubeMesh;
        AABB cubeAABB(glm::vec3(-0.5f), glm::vec3(0.5f));

        Model buildingModel("assets/models/building.obj");
        Model obstacleModel("assets/models/obstacle.obj");

        AABBRenderer aabbRenderer;

        // Construir entidades de la escena
        std::vector<Entity*> entities;

        Entity buildingEntity(0, "Edificio Real (3 Ambientes + 2 Rutas)", &buildingModel);
        Transform buildingTransform(glm::vec3(0.0f, 0.0f, 0.0f));
        buildingEntity.setInitialTransform(buildingTransform);
        buildingEntity.tintColor = glm::vec3(0.92f, 0.94f, 0.98f);
        buildingEntity.material.ambient = glm::vec3(0.20f);
        buildingEntity.material.diffuse = glm::vec3(0.85f);
        buildingEntity.material.specular = glm::vec3(0.35f);
        buildingEntity.material.shininess = 32.0f;
        entities.push_back(&buildingEntity);

        Entity obstacleEntity(1, "Obstaculo 1 (Caja de Emergencia)", &obstacleModel);
        Transform obstacleTransform(glm::vec3(-1.0f, 0.0f, 3.5f));
        obstacleEntity.setInitialTransform(obstacleTransform);
        obstacleEntity.tintColor = glm::vec3(0.95f, 0.50f, 0.20f);
        obstacleEntity.material.ambient = glm::vec3(0.25f);
        obstacleEntity.material.diffuse = glm::vec3(0.90f);
        obstacleEntity.material.specular = glm::vec3(0.60f);
        obstacleEntity.material.shininess = 64.0f;
        obstacleEntity.material.diffuseMap = hazardTex;
        obstacleEntity.material.hasDiffuseMap = true;
        entities.push_back(&obstacleEntity);

        Entity calibrationCube(2, "Cubo de Calibración 3D", &cubeMesh, cubeAABB);
        Transform cubeTransformObj(glm::vec3(6.5f, 1.0f, -1.0f), glm::vec3(15.0f, 25.0f, 0.0f), glm::vec3(1.4f));
        calibrationCube.setInitialTransform(cubeTransformObj);
        calibrationCube.tintColor = glm::vec3(1.0f);
        calibrationCube.material.ambient = glm::vec3(0.30f);
        calibrationCube.material.diffuse = glm::vec3(0.80f);
        calibrationCube.material.specular = glm::vec3(1.0f);
        calibrationCube.material.shininess = 128.0f;
        calibrationCube.material.diffuseMap = floorTex;
        calibrationCube.material.hasDiffuseMap = true;
        calibrationCube.material.specularMap = specGridTex;
        calibrationCube.material.hasSpecularMap = true;
        entities.push_back(&calibrationCube);

        g_Entities = entities;
        if (!entities.empty())
        {
            entities[selectedEntityIndex]->isSelected = true;
        }

        // Configuración de array de luces puntuales para las salas del edificio
        PointLight lightSala1;
        lightSala1.position = glm::vec3(-6.0f, 1.8f, -2.0f);
        lightSala1.color = glm::vec3(1.0f, 0.75f, 0.35f); // Tono cálido
        lightSala1.radius = 8.0f;
        pointLights.push_back(lightSala1);

        PointLight lightSala2;
        lightSala2.position = glm::vec3(1.0f, 1.8f, -2.0f);
        lightSala2.color = glm::vec3(0.85f, 0.90f, 1.0f); // Tono neutro/servidores
        lightSala2.radius = 8.0f;
        pointLights.push_back(lightSala2);

        PointLight lightSala3;
        lightSala3.position = glm::vec3(6.5f, 1.8f, 0.0f);
        lightSala3.color = glm::vec3(0.90f, 0.95f, 0.95f); // Tono salida
        lightSala3.radius = 8.0f;
        pointLights.push_back(lightSala3);

        PointLight lightPasilloSur;
        lightPasilloSur.position = glm::vec3(-1.0f, 1.8f, 3.8f);
        lightPasilloSur.color = glm::vec3(1.0f, 0.60f, 0.20f); // Tono ámbar
        lightPasilloSur.radius = 6.0f;
        pointLights.push_back(lightPasilloSur);

        // Inicializar Grafo de Navegación A* y Multitud de Avatares (Etapa 6 / Fase 1)
        NavGraph navGraph;
        navGraph.validateEdgesAgainstBuilding(buildingEntity);

        std::vector<int> activePath = navGraph.findPathAStar(0, 7);
        auto initialWaypoints = navGraph.getPathWaypoints(activePath);

        // Los 5 avatares del equipo (Fase 1 / Requisito 10) con cápsulas 3D antropomórficas,
        // salidas asignadas diferenciadas (Este vs Oeste), desfase temporal de reacción y colores individuales
        std::vector<Avatar> avatars = {
            // 1. Joserh Kent (Líder): sale de Sala 1 (Oeste), rumbo a Salida de Emergencia Este (Nodo 7), desfase 0.4s
            Avatar("Joserh Kent (Líder)", glm::vec3(0.10f, 0.85f, 0.70f), 3.2f, 0.4f, 0, 7, "Salida de Emergencia Este"),
            // 2. Jean Pierre: sale de Sala 1 (Oeste), rumbo a Salida de Emergencia Este (Nodo 7), desfase 0.9s
            Avatar("Jean Pierre", glm::vec3(0.95f, 0.55f, 0.15f), 2.9f, 0.9f, 0, 7, "Salida de Emergencia Este"),
            // 3. Joaquin Charcape: sale de Pasillo Central A (Nodo 2), rumbo a Salida Principal Oeste (Nodo 0), desfase 1.4s
            Avatar("Joaquin Charcape", glm::vec3(0.85f, 0.30f, 0.85f), 2.7f, 1.4f, 2, 0, "Salida Principal Oeste"),
            // 4. Alex Velasquez: sale de Sala 3 / Acceso Sur (Nodo 6), rumbo a Salida Principal Oeste (Nodo 0), desfase 1.8s
            Avatar("Alex Velasquez", glm::vec3(0.35f, 0.90f, 0.20f), 3.0f, 1.8f, 6, 0, "Salida Principal Oeste"),
            // 5. Arnold Vasquez: sale de Acceso Norte Sala 1 (Nodo 1), rumbo a Salida de Emergencia Este (Nodo 7), desfase 2.2s
            Avatar("Arnold Vasquez", glm::vec3(0.95f, 0.85f, 0.20f), 2.6f, 2.2f, 1, 7, "Salida de Emergencia Este")
        };

        for (size_t i = 0; i < avatars.size(); ++i)
        {
            std::vector<int> path = navGraph.findPathAStar(avatars[i].startNodeId, avatars[i].goalNodeId);
            avatars[i].setPath(navGraph.getPathWaypoints(path));
            // Desplazamiento lateral de dispersión inicial para no superponer centros
            avatars[i].transform.Position.x += (static_cast<float>(i % 3) - 1.0f) * 0.25f;
            avatars[i].transform.Position.z += (i % 2 == 0 ? 0.2f : -0.2f);
        }
        g_pAvatars = &avatars;

        // Inicializar tiempo
        lastFrame = static_cast<float>(glfwGetTime());

        // 7. Ciclo principal de renderizado
        while (!glfwWindowShouldClose(window))
        {
            float currentFrame = static_cast<float>(glfwGetTime());
            deltaTime = std::min(currentFrame - lastFrame, 0.1f);
            lastFrame = currentFrame;

            glfwPollEvents();
            processInput(window);

            // Actualización dinámica del grafo con AABB del obstáculo inflado (r = 0.35 m, ancho = 2.0 m)
            static std::vector<bool> previousEdgeBlocks;
            if (previousEdgeBlocks.empty())
            {
                previousEdgeBlocks.resize(navGraph.edges.size(), false);
            }

            navGraph.updateDynamicObstacle(obstacleEntity.getWorldAABB(), 0.35f, 2.0f);
            bool blockChanged = false;
            for (size_t i = 0; i < navGraph.edges.size(); ++i)
            {
                if (navGraph.edges[i].isBlocked != previousEdgeBlocks[i])
                {
                    blockChanged = true;
                    previousEdgeBlocks[i] = navGraph.edges[i].isBlocked;
                }
            }

            activePath = navGraph.findPathAStar(0, 7);

            // Replanning dinámico para la multitud de 5 avatares individuales
            bool emergencyActive = (emergency.state == EmergencyState::EVACUACION);
            for (auto& av : avatars)
            {
                if (blockChanged && av.isMoving && !av.isEvacuated)
                {
                    int closestNode = navGraph.findClosestReachableNode(av.transform.Position, obstacleEntity.getWorldAABB(), 0.35f);
                    if (closestNode >= 0)
                    {
                        std::vector<int> replannedNodePath = navGraph.findPathAStar(closestNode, av.goalNodeId);
                        if (!replannedNodePath.empty())
                        {
                            std::vector<glm::vec3> newWps = navGraph.getPathWaypoints(replannedNodePath);
                            av.replanPath(newWps);
                        }
                    }
                }
                else if (!av.isMoving && !av.isEvacuated && emergencyActive)
                {
                    if (av.getTotalWaypoints() < 2)
                    {
                        std::vector<int> p = navGraph.findPathAStar(av.startNodeId, av.goalNodeId);
                        av.setPath(navGraph.getPathWaypoints(p));
                    }
                }
                av.update(deltaTime, emergencyActive);
            }

            // Rotación automática si está activa sobre la entidad seleccionada
            if (autoRotate && selectedEntityIndex >= 0 && selectedEntityIndex < static_cast<int>(entities.size()))
            {
                entities[selectedEntityIndex]->transform.Rotation.y += autoRotateSpeed * deltaTime;
                entities[selectedEntityIndex]->transform.Rotation.y = normalizeAngle(entities[selectedEntityIndex]->transform.Rotation.y);
            }

            // Dimensiones de ventana (coordenadas de pantalla del SO) y framebuffer (píxeles reales de OpenGL)
            int win_w, win_h;
            glfwGetWindowSize(window, &win_w, &win_h);

            int display_w, display_h;
            glfwGetFramebufferSize(window, &display_w, &display_h);
            float aspectRatio = (display_h > 0) ? (static_cast<float>(display_w) / static_cast<float>(display_h)) : 1.0f;

            // Matrices reales de Vista y Proyección
            glm::mat4 view = camera.getViewMatrix();
            glm::mat4 projection = camera.getProjectionMatrix(aspectRatio);

            // Matriz en espacio de luz para cálculo de sombras
            glm::mat4 lightSpaceMatrix = shadowMap.computeLightSpaceMatrix(dirLight.direction, glm::vec3(0.0f, 0.0f, 0.0f), 18.0f);

            // =====================================================================
            // PASE 1: RENDERIZADO DEL MAPA DE PROFUNDIDAD PARA SOMBRAS DINÁMICAS
            // =====================================================================
            if (shadowMap.enabled)
            {
                shadowMap.bindForWriting();
                shadowDepthShader.use();
                shadowDepthShader.setMat4("lightSpaceMatrix", lightSpaceMatrix);

                for (auto* entity : entities)
                {
                    if (entity)
                    {
                        shadowDepthShader.setMat4("model", entity->transform.getModelMatrix());
                        if (entity->model)
                        {
                            entity->model->draw(shadowDepthShader);
                        }
                        else if (entity->cubeMesh)
                        {
                            entity->cubeMesh->draw();
                        }
                    }
                }

                // Los avatares también proyectan sombras dinámicas
                for (const auto& av : avatars)
                {
                    av.draw(shadowDepthShader);
                }

                shadowMap.unbindWriting(display_w, display_h);
            }

            // =====================================================================
            // PASE 2: RENDERIZADO PRINCIPAL CON ILUMINACIÓN Y MATERIALES
            // =====================================================================
            glViewport(0, 0, display_w, display_h);
            glClearColor(0.08f, 0.10f, 0.14f, 1.0f); // Azul grisáceo profundo
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

            modelShader.use();
            modelShader.setMat4("view", view);
            modelShader.setMat4("projection", projection);
            modelShader.setVec3("viewPos", camera.Position);
            modelShader.setMat4("lightSpaceMatrix", lightSpaceMatrix);

            // Parámetros de modelo de iluminación
            modelShader.setInt("u_LightingModel", (lightingModel == LightingModel::PHONG) ? 0 : 1);
            modelShader.setBool("u_ShadowsEnabled", shadowMap.enabled);
            modelShader.setFloat("u_ShadowBias", shadowMap.bias);

            // Parámetros de emergencia dinámica
            modelShader.setBool("u_EmergencyActive", emergency.active);
            modelShader.setVec3("u_EmergencyColor", emergency.color);
            modelShader.setFloat("u_EmergencyStrobeFreq", emergency.strobeFrequency);
            modelShader.setFloat("u_EmergencyIntensity", emergency.intensity);
            modelShader.setFloat("u_Time", currentFrame);

            // Uniforms de Luz Direccional
            modelShader.setVec3("dirLight.direction", dirLight.direction);
            modelShader.setVec3("dirLight.color", dirLight.color);
            modelShader.setFloat("dirLight.ambientIntensity", dirLight.ambientIntensity);
            modelShader.setFloat("dirLight.diffuseIntensity", dirLight.diffuseIntensity);
            modelShader.setFloat("dirLight.specularIntensity", dirLight.specularIntensity);
            modelShader.setBool("dirLight.enabled", dirLight.enabled);

            // Uniforms de Luces Puntuales (Array de hasta 4 luces)
            modelShader.setInt("u_NumPointLights", static_cast<int>(pointLights.size()));
            for (size_t i = 0; i < pointLights.size() && i < 4; ++i)
            {
                std::string base = "pointLights[" + std::to_string(i) + "].";
                modelShader.setVec3(base + "position", pointLights[i].position);
                modelShader.setVec3(base + "color", pointLights[i].color);
                modelShader.setFloat(base + "constant", pointLights[i].constant);
                modelShader.setFloat(base + "linear", pointLights[i].linear);
                modelShader.setFloat(base + "quadratic", pointLights[i].quadratic);
                modelShader.setFloat(base + "radius", pointLights[i].radius);
                modelShader.setFloat(base + "ambientIntensity", pointLights[i].ambientIntensity);
                modelShader.setFloat(base + "diffuseIntensity", pointLights[i].diffuseIntensity);
                modelShader.setFloat(base + "specularIntensity", pointLights[i].specularIntensity);
                modelShader.setBool(base + "enabled", pointLights[i].enabled);
            }

            // Uniforms de Luz Focal (Spotlight)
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

            // Vincular textura del mapa de sombras en GL_TEXTURE2
            shadowMap.bindForReading(GL_TEXTURE2);
            modelShader.setInt("shadowMap", 2);

            // Renderizar todas las entidades con el pipeline de iluminación completo
            for (auto* entity : entities)
            {
                if (entity)
                {
                    entity->draw(modelShader);
                }
            }

            // Renderizar la Multitud de Avatares (Etapa 6 / Fase 1)
            for (const auto& av : avatars)
            {
                av.draw(modelShader);
            }

            // Renderizar Grafo de Navegación 3D si está activo en el Inspector
            if (showNavGraph)
            {
                navGraph.draw(view, projection, lineShader, activePath);
            }

            // 3. Renderizar Cajas Delimitadoras (AABB) si están activas
            if (showAABB)
            {
                lineShader.use();
                lineShader.setMat4("view", view);
                lineShader.setMat4("projection", projection);

                for (size_t i = 0; i < entities.size(); ++i)
                {
                    bool isCurSelected = (static_cast<int>(i) == selectedEntityIndex);
                    glm::vec3 boxColor = isCurSelected ? glm::vec3(1.0f, 0.85f, 0.20f) : glm::vec3(0.20f, 0.70f, 0.90f);
                    aabbRenderer.draw(entities[i]->getWorldAABB(), lineShader, boxColor);
                }
            }

            // 4. Renderizado del Inspector UI (recibe win_w, win_h para NDC del cursor)
            inspector.beginFrame();

            // Dibujar mira central (Crosshair) cuando se está en modo FPS
            if (navMode == NavMode::FPS)
            {
                ImVec2 c(ImGui::GetIO().DisplaySize.x * 0.5f, ImGui::GetIO().DisplaySize.y * 0.5f);
                ImGui::GetForegroundDrawList()->AddCircle(c, 5.0f, IM_COL32(255, 255, 255, 200), 16, 1.5f);
            }

            inspector.render(entities, selectedEntityIndex, camera, view, projection,
                             win_w, win_h, currentMouseX, currentMouseY,
                             lastRay, lastRayHit, lastHitDistance, lastHitPoint,
                             autoRotate, autoRotateSpeed, showAABB, cursorCaptured,
                             lightingModel, dirLight, pointLights, spotLight, shadowMap, emergency,
                             &navGraph, &avatars, &activePath, &flySpeedScale, getNavModeName(navMode),
                             &showNavGraph);
            inspector.endFrame();

            glfwSwapBuffers(window);
        }

        // Liberar texturas procedimentales y mapa de sombras
        glDeleteTextures(1, &floorTex);
        glDeleteTextures(1, &hazardTex);
        glDeleteTextures(1, &specGridTex);
        shadowMap.cleanUp();

        // Limpiar contenedor global para evitar punteros colgantes al salir del bloque
        g_Entities.clear();
        Avatar::cleanupStaticBuffers();
        inspector.shutdown();
    }

    glfwDestroyWindow(window);
    glfwTerminate();

    std::cout << "[Motor Grafico] Sistema cerrado exitosamente." << std::endl;
    return 0;
}

void performRaycastSelection(int windowWidth, int windowHeight, const glm::mat4& view, const glm::mat4& projection)
{
    if (g_Entities.empty() || windowWidth <= 0 || windowHeight <= 0)
        return;

    // 1. Construir rayo desde las coordenadas de ventana a espacio de mundo
    lastRay = Ray::fromScreen(currentMouseX, currentMouseY, windowWidth, windowHeight, view, projection);

    float closestHit = 1e9f;
    int hitIndex = -1;
    glm::vec3 bestHitPoint(0.0f);

    // 2. Probar intersección en dos fases (Fase A: filtro AABB, Fase B: Möller-Trumbore sobre triángulos reales)
    for (size_t i = 0; i < g_Entities.size(); ++i)
    {
        float tHit = 0.0f;
        glm::vec3 hitPt(0.0f);
        if (g_Entities[i]->intersectRay(lastRay, tHit, hitPt, true))
        {
            if (tHit > 0.0f && tHit < closestHit)
            {
                closestHit = tHit;
                bestHitPoint = hitPt;
                hitIndex = static_cast<int>(i);
            }
        }
    }

    // 3. Actualizar selección
    if (hitIndex != -1)
    {
        selectedEntityIndex = hitIndex;
        lastRayHit = true;
        lastHitDistance = closestHit;
        lastHitPoint = bestHitPoint;

        for (size_t i = 0; i < g_Entities.size(); ++i)
        {
            g_Entities[i]->isSelected = (static_cast<int>(i) == selectedEntityIndex);
        }

        std::cout << "[Ray Casting] Objeto seleccionado: " << g_Entities[hitIndex]->name
                  << " | Distancia t: " << closestHit << " m"
                  << " | Punto Impacto: (" << bestHitPoint.x << ", " << bestHitPoint.y << ", " << bestHitPoint.z << ")" << std::endl;
    }
    else
    {
        lastRayHit = false;
        std::cout << "[Ray Casting] Clic en espacio vacio (sin interseccion)" << std::endl;
    }
}

void framebuffer_size_callback(GLFWwindow* window, int width, int height)
{
    (void)window;
    glViewport(0, 0, width, height);
}

static glm::vec3 currentPivot()
{
    if (selectedEntityIndex >= 0 && selectedEntityIndex < static_cast<int>(g_Entities.size()))
    {
        AABB b = g_Entities[selectedEntityIndex]->getWorldAABB();
        return (b.min + b.max) * 0.5f;
    }
    return glm::vec3(0.0f, 1.0f, 0.0f);
}

static void setNavMode(GLFWwindow* w, NavMode m)
{
    if (m == navMode) return;
    navMode = m;
    cursorCaptured = (m == NavMode::FPS);
    firstMouse = true;
    if (m == NavMode::Orbit || m == NavMode::Pan)
    {
        orbitPivot = currentPivot();
        orbitDistance = std::max(glm::length(camera.Position - orbitPivot), 0.5f);
    }
    setCursorMode(w, m != NavMode::Idle);
}

static void doSelection(GLFWwindow* w, double cx, double cy)
{
    int winW, winH, fbW, fbH;
    glfwGetWindowSize(w, &winW, &winH);
    glfwGetFramebufferSize(w, &fbW, &fbH);
    float aspect = (fbH > 0) ? static_cast<float>(fbW) / static_cast<float>(fbH) : 1.0f;
    currentMouseX = cx; currentMouseY = cy;
    performRaycastSelection(winW, winH, camera.getViewMatrix(), camera.getProjectionMatrix(aspect));
}

void window_focus_callback(GLFWwindow* w, int focused)
{
    if (!focused)
    {
        setNavMode(w, NavMode::Idle);
        lmbDown = lmbDragging = false;
    }
}

void mouse_button_callback(GLFWwindow* w, int button, int action, int mods)
{
    (void)mods;
    ImGuiIO& io = ImGui::GetIO();

    if (action == GLFW_PRESS)
    {
        if (navMode == NavMode::FPS)
        {
            if (button == GLFW_MOUSE_BUTTON_LEFT)
            {
                int ww, wh;
                glfwGetWindowSize(w, &ww, &wh);
                doSelection(w, ww * 0.5, wh * 0.5);
            }
            return;
        }

        if (navMode != NavMode::Idle || io.WantCaptureMouse)
            return;

        if (button == GLFW_MOUSE_BUTTON_LEFT)
        {
            lmbDown = true;
            lmbDragging = false;
            glfwGetCursorPos(w, &lmbPressX, &lmbPressY);
        }
        else if (button == GLFW_MOUSE_BUTTON_RIGHT)
        {
            lmbDown = false; // Cancela arrastre izquierdo si se presiona derecho
            setNavMode(w, NavMode::Look);
        }
        else if (button == GLFW_MOUSE_BUTTON_MIDDLE)
        {
            lmbDown = false;
            setNavMode(w, NavMode::Pan);
        }
    }
    else // RELEASE: siempre se procesa aunque ImGui capture el ratón
    {
        if (button == GLFW_MOUSE_BUTTON_LEFT && lmbDown)
        {
            if (navMode == NavMode::Orbit)
            {
                setNavMode(w, NavMode::Idle);
            }
            else if (navMode == NavMode::Idle && !lmbDragging)
            {
                double x, y;
                glfwGetCursorPos(w, &x, &y);
                doSelection(w, x, y);
            }
            lmbDown = lmbDragging = false;
        }
        else if (button == GLFW_MOUSE_BUTTON_RIGHT && navMode == NavMode::Look)
        {
            setNavMode(w, NavMode::Idle);
        }
        else if (button == GLFW_MOUSE_BUTTON_MIDDLE && navMode == NavMode::Pan)
        {
            setNavMode(w, NavMode::Idle);
        }
    }
}

void mouse_callback(GLFWwindow* w, double x, double y)
{
    if (navMode == NavMode::Idle)
    {
        currentMouseX = x;
        currentMouseY = y;
        if (lmbDown && !lmbDragging &&
            std::hypot(x - lmbPressX, y - lmbPressY) > DRAG_THRESHOLD_PX)
        {
            lmbDragging = true;
            setNavMode(w, NavMode::Orbit);
        }
        return;
    }

    if (firstMouse)
    {
        lastX = static_cast<float>(x);
        lastY = static_cast<float>(y);
        firstMouse = false;
        return;
    }

    float dx = static_cast<float>(x) - lastX;
    float dy = lastY - static_cast<float>(y);
    lastX = static_cast<float>(x);
    lastY = static_cast<float>(y);

    switch (navMode)
    {
    case NavMode::Look:
    case NavMode::FPS:
        camera.processMouseMovement(dx, dy);
        break;
    case NavMode::Orbit:
        camera.processMouseMovement(dx, dy);
        camera.Position = orbitPivot - camera.Front * orbitDistance;
        break;
    case NavMode::Pan:
    {
        float k = 0.0015f * orbitDistance;
        camera.Position += (-camera.Right * dx + camera.Up * dy) * k;
        break;
    }
    default:
        break;
    }
}

void scroll_callback(GLFWwindow* w, double xoffset, double yoffset)
{
    (void)w;
    (void)xoffset;
    if (ImGui::GetIO().WantCaptureMouse) return;

    float y = static_cast<float>(yoffset);
    if (navMode == NavMode::Look || navMode == NavMode::FPS)
    {
        flySpeedScale = glm::clamp(flySpeedScale * (1.0f + 0.15f * y), 0.1f, 20.0f);
    }
    else
    {
        float dist = std::max(glm::length(camera.Position - currentPivot()), 0.5f);
        camera.Position += camera.Front * (y * dist * 0.1f);
    }
}

void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods)
{
    (void)scancode;
    (void)mods;

    if (action != GLFW_PRESS)
        return;

    ImGuiIO& io = ImGui::GetIO();
    if (io.WantTextInput)
        return;

    // Esc: si navMode != Idle, vuelve a Idle y libera el cursor. Ya NO cierra la aplicación.
    if (key == GLFW_KEY_ESCAPE)
    {
        setNavMode(window, NavMode::Idle);
        return;
    }

    // TAB: alterna modo FPS (cursor capturado, mira al centro)
    if (key == GLFW_KEY_TAB)
    {
        setNavMode(window, (navMode == NavMode::FPS) ? NavMode::Idle : NavMode::FPS);
    }

    // P: Pausar / Iniciar giro de la entidad seleccionada
    if (key == GLFW_KEY_P)
    {
        autoRotate = !autoRotate;
    }

    // R: Restablecer cámara y transformaciones individuales de cada entidad
    if (key == GLFW_KEY_R)
    {
        for (auto* entity : g_Entities)
        {
            if (entity)
                entity->resetTransform();
        }
        autoRotate = false;
        camera.reset();
    }

    // M: Alternar entre modelo Phong y Blinn-Phong
    if (key == GLFW_KEY_M)
    {
        lightingModel = (lightingModel == LightingModel::PHONG) ? LightingModel::BLINN_PHONG : LightingModel::PHONG;
        std::cout << "[Iluminacion] Modelo conmutado a: "
                  << ((lightingModel == LightingModel::PHONG) ? "PHONG" : "BLINN-PHONG") << std::endl;
    }

    // F: Transición cíclica de la máquina de estados de emergencia (Normal -> Alerta -> Evacuación -> Normal)
    if (key == GLFW_KEY_F)
    {
        if (emergency.state == EmergencyState::NORMAL)
        {
            emergency.state = EmergencyState::ALERTA;
            emergency.active = true;
            std::cout << "[Emergencia] Estado cambiado a: ALERTA (Alarma estroboscopica a 1.5 Hz)" << std::endl;
        }
        else if (emergency.state == EmergencyState::ALERTA)
        {
            emergency.state = EmergencyState::EVACUACION;
            emergency.active = true;
            if (g_pAvatars)
            {
                for (auto& av : *g_pAvatars) av.startNavigation();
            }
            std::cout << "[Emergencia] Estado cambiado a: EVACUACION (Multitud en movimiento)" << std::endl;
        }
        else
        {
            emergency.state = EmergencyState::NORMAL;
            emergency.active = false;
            if (g_pAvatars)
            {
                for (auto& av : *g_pAvatars) av.resetToStart();
            }
            std::cout << "[Emergencia] Estado restablecido a: NORMAL" << std::endl;
        }
    }

    // F12: Captura de pantalla
    if (key == GLFW_KEY_F12)
    {
        int fbW, fbH;
        glfwGetFramebufferSize(window, &fbW, &fbH);
        captureScreenshot("screenshot_manual.png", fbW, fbH);
    }
}

void processInput(GLFWwindow* window)
{
    ImGuiIO& io = ImGui::GetIO();

    if (!io.WantTextInput)
    {
        float speedFactor = flySpeedScale * (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS ? 2.5f : 1.0f);

        // Vuelo de cámara
        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS)
            camera.processKeyboard(CameraMovement::FORWARD, deltaTime * speedFactor);
        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS)
            camera.processKeyboard(CameraMovement::BACKWARD, deltaTime * speedFactor);
        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS)
            camera.processKeyboard(CameraMovement::LEFT, deltaTime * speedFactor);
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS)
            camera.processKeyboard(CameraMovement::RIGHT, deltaTime * speedFactor);
        if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS)
            camera.processKeyboard(CameraMovement::UP, deltaTime * speedFactor);
        if (glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS)
            camera.processKeyboard(CameraMovement::DOWN, deltaTime * speedFactor);

        // Control por teclado del objeto seleccionado: J/L (Yaw), I/K (Pitch), U/O (Escala)
        if (selectedEntityIndex >= 0 && selectedEntityIndex < static_cast<int>(g_Entities.size()))
        {
            Entity* selected = g_Entities[selectedEntityIndex];
            float rotStep = 90.0f * deltaTime;

            if (glfwGetKey(window, GLFW_KEY_J) == GLFW_PRESS)
                selected->transform.Rotation.y -= rotStep;
            if (glfwGetKey(window, GLFW_KEY_L) == GLFW_PRESS)
                selected->transform.Rotation.y += rotStep;
            if (glfwGetKey(window, GLFW_KEY_I) == GLFW_PRESS)
                selected->transform.Rotation.x -= rotStep;
            if (glfwGetKey(window, GLFW_KEY_K) == GLFW_PRESS)
                selected->transform.Rotation.x += rotStep;

            selected->transform.Rotation.x = normalizeAngle(selected->transform.Rotation.x);
            selected->transform.Rotation.y = normalizeAngle(selected->transform.Rotation.y);
            selected->transform.Rotation.z = normalizeAngle(selected->transform.Rotation.z);

            if (glfwGetKey(window, GLFW_KEY_U) == GLFW_PRESS)
                selected->transform.Scale = glm::max(glm::vec3(0.1f), selected->transform.Scale - glm::vec3(1.0f * deltaTime));
            if (glfwGetKey(window, GLFW_KEY_O) == GLFW_PRESS)
                selected->transform.Scale += glm::vec3(1.0f * deltaTime);
        }
    }
}
