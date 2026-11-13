#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <iostream>
#include <imgui.h>

#include "core/Shader.h"
#include "core/Camera.h"
#include "core/Transform.h"
#include "core/CubeMesh.h"
#include "ui/Inspector.h"

// Dimensiones de ventana iniciales
const unsigned int SCR_WIDTH = 1280;
const unsigned int SCR_HEIGHT = 720;

// Estado global de la cámara y transformaciones
Camera camera(glm::vec3(0.0f, 1.5f, 4.0f));
Transform cubeTransform(glm::vec3(0.0f, 0.0f, 0.0f),
                       glm::vec3(20.0f, 35.0f, 0.0f),
                       glm::vec3(1.2f, 1.2f, 1.2f));

float lastX = SCR_WIDTH / 2.0f;
float lastY = SCR_HEIGHT / 2.0f;
bool firstMouse = true;
bool cursorCaptured = false;
bool rightMouseDragging = false;

bool autoRotate = false; // Comienza desactivado para que el usuario controle directamente el cubo
float autoRotateSpeed = 45.0f; // grados/segundo

// Control de tiempo
float deltaTime = 0.0f;
float lastFrame = 0.0f;

// Prototipos de callbacks
void framebuffer_size_callback(GLFWwindow* window, int width, int height);
void mouse_callback(GLFWwindow* window, double xpos, double ypos);
void mouse_button_callback(GLFWwindow* window, int button, int action, int mods);
void scroll_callback(GLFWwindow* window, double xoffset, double yoffset);
void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods);
void processInput(GLFWwindow* window);

void glfw_error_callback(int error, const char* description)
{
    std::cerr << "[GLFW Error " << error << "]: " << description << std::endl;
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
                                          "Gemelo Digital - Motor Grafico (OpenGL 3.3 Core)",
                                          nullptr, nullptr);
    if (!window)
    {
        std::cerr << "Error crítico: no se pudo crear la ventana GLFW." << std::endl;
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);

    // Inicializar primero el Inspector (Dear ImGui) para que configure su sistema de eventos
    Inspector inspector;
    inspector.init(window);

    // Registrar callbacks propios (ImGui los encadena automáticamente)
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetMouseButtonCallback(window, mouse_button_callback);
    glfwSetScrollCallback(window, scroll_callback);
    glfwSetKeyCallback(window, key_callback);

    // Cursor visible por defecto
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);

    // 3. Inicialización de GLAD (Glad 2)
    int version = gladLoadGL((GLADloadfunc)glfwGetProcAddress);
    if (version == 0)
    {
        std::cerr << "Error crítico: no se pudo inicializar GLAD." << std::endl;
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

    // 4. Configuración de OpenGL
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);

    // 5. Carga de recursos del motor
    Shader basicShader("shaders/basic.vert", "shaders/basic.frag");
    CubeMesh cubeMesh;

    // 6. Ciclo principal de renderizado
    while (!glfwWindowShouldClose(window))
    {
        // Medición de deltaTime
        float currentFrame = static_cast<float>(glfwGetTime());
        deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;

        // Sondeo de eventos del sistema operativo
        glfwPollEvents();

        // Procesar teclas continuas (movimiento fluido de cámara y cubo)
        processInput(window);

        // Actualización de rotación automática si está activa
        if (autoRotate)
        {
            cubeTransform.Rotation.y += autoRotateSpeed * deltaTime;
            if (cubeTransform.Rotation.y >= 360.0f)
                cubeTransform.Rotation.y -= 360.0f;
        }

        // Obtener tamaño actual del framebuffer
        int display_w, display_h;
        glfwGetFramebufferSize(window, &display_w, &display_h);
        float aspectRatio = (display_h > 0) ? (static_cast<float>(display_w) / static_cast<float>(display_h)) : 1.0f;

        // Cálculo de matrices reales del motor
        glm::mat4 model = cubeTransform.getModelMatrix();
        glm::mat4 view = camera.getViewMatrix();
        glm::mat4 projection = camera.getProjectionMatrix(aspectRatio);

        // Renderizado 3D de la escena
        glViewport(0, 0, display_w, display_h);
        glClearColor(0.10f, 0.12f, 0.16f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // Dibujar el cubo con el shader propio
        basicShader.use();
        basicShader.setMat4("model", model);
        basicShader.setMat4("view", view);
        basicShader.setMat4("projection", projection);

        cubeMesh.draw();

        // Renderizado del Inspector UI
        inspector.beginFrame();
        inspector.render(cubeTransform, camera, model, view, projection,
                         display_w, display_h, autoRotate, autoRotateSpeed, cursorCaptured);
        inspector.endFrame();

        // Intercambio de buffers
        glfwSwapBuffers(window);
    }

    // 7. Limpieza y cierre
    inspector.shutdown();
    glfwDestroyWindow(window);
    glfwTerminate();

    std::cout << "[Motor Grafico] Sistema cerrado exitosamente." << std::endl;
    return 0;
}

void framebuffer_size_callback(GLFWwindow* window, int width, int height)
{
    (void)window;
    glViewport(0, 0, width, height);
}

void mouse_button_callback(GLFWwindow* window, int button, int action, int mods)
{
    (void)mods;
    ImGuiIO& io = ImGui::GetIO();

    if (button == GLFW_MOUSE_BUTTON_RIGHT)
    {
        if (action == GLFW_PRESS)
        {
            rightMouseDragging = true;
            firstMouse = true;
            glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
        }
        else if (action == GLFW_RELEASE)
        {
            rightMouseDragging = false;
            if (!cursorCaptured)
            {
                glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
            }
        }
    }
}

void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods)
{
    (void)scancode;
    (void)mods;

    if (action != GLFW_PRESS)
        return;

    // TAB: Alternar modo de captura completa del mouse
    if (key == GLFW_KEY_TAB)
    {
        cursorCaptured = !cursorCaptured;
        firstMouse = true;
        if (cursorCaptured)
        {
            glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
        }
        else
        {
            glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
        }
    }

    // P: Pausar / Iniciar rotación automática
    if (key == GLFW_KEY_P)
    {
        autoRotate = !autoRotate;
    }

    // R: Restablecer todo
    if (key == GLFW_KEY_R)
    {
        cubeTransform.reset();
        autoRotate = false;
        camera.Position = glm::vec3(0.0f, 1.5f, 4.0f);
        camera.Yaw = -90.0f;
        camera.Pitch = 0.0f;
    }
}

void processInput(GLFWwindow* window)
{
    // Salir con Escape
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);

    ImGuiIO& io = ImGui::GetIO();

    // 1. Navegación de Cámara (WASD, Flechas, Espacio, Shift, Q, E)
    // Funciona SIEMPRE que el usuario no esté escribiendo texto en un campo de la UI
    if (!io.WantTextInput)
    {
        float speedFactor = (glfwGetKey(window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS) ? 2.5f : 1.0f;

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
        if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS)
            camera.processKeyboard(CameraMovement::DOWN, deltaTime * speedFactor);

        // 2. Control directo por teclado del Modelo (Cubo):
        // J / L: Rotar Y | I / K: Rotar X | U / O: Escalar
        float rotStep = 90.0f * deltaTime;
        if (glfwGetKey(window, GLFW_KEY_J) == GLFW_PRESS)
            cubeTransform.Rotation.y -= rotStep;
        if (glfwGetKey(window, GLFW_KEY_L) == GLFW_PRESS)
            cubeTransform.Rotation.y += rotStep;
        if (glfwGetKey(window, GLFW_KEY_I) == GLFW_PRESS)
            cubeTransform.Rotation.x -= rotStep;
        if (glfwGetKey(window, GLFW_KEY_K) == GLFW_PRESS)
            cubeTransform.Rotation.x += rotStep;
        if (glfwGetKey(window, GLFW_KEY_U) == GLFW_PRESS)
            cubeTransform.Scale = glm::max(glm::vec3(0.2f), cubeTransform.Scale - glm::vec3(1.0f * deltaTime));
        if (glfwGetKey(window, GLFW_KEY_O) == GLFW_PRESS)
            cubeTransform.Scale += glm::vec3(1.0f * deltaTime);
    }
}

void mouse_callback(GLFWwindow* window, double xposIn, double yposIn)
{
    (void)window;
    float xpos = static_cast<float>(xposIn);
    float ypos = static_cast<float>(yposIn);

    // Solo mover la cámara si el mouse está bloqueado por TAB o si se arrastra con Click Derecho
    if (!cursorCaptured && !rightMouseDragging)
        return;

    if (firstMouse)
    {
        lastX = xpos;
        lastY = ypos;
        firstMouse = false;
    }

    float xoffset = xpos - lastX;
    float yoffset = lastY - ypos; // Invertido: Y en OpenGL va de abajo hacia arriba
    lastX = xpos;
    lastY = ypos;

    camera.processMouseMovement(xoffset, yoffset);
}

void scroll_callback(GLFWwindow* window, double xoffset, double yoffset)
{
    (void)window;
    (void)xoffset;
    ImGuiIO& io = ImGui::GetIO();
    if (!io.WantCaptureMouse)
    {
        camera.processMouseScroll(static_cast<float>(yoffset));
    }
}
