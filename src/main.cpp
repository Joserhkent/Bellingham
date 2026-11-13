#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <iostream>

#include "core/Shader.h"
#include "core/Camera.h"
#include "core/Transform.h"
#include "core/CubeMesh.h"
#include "ui/Inspector.h"

// Dimensiones de ventana
const unsigned int SCR_WIDTH = 1280;
const unsigned int SCR_HEIGHT = 720;

// Variables globales para callbacks de GLFW
Camera camera(glm::vec3(0.0f, 1.5f, 4.0f));
float lastX = SCR_WIDTH / 2.0f;
float lastY = SCR_HEIGHT / 2.0f;
bool firstMouse = true;
bool cursorCaptured = false; // Comienza libre para poder interactuar con la UI de inmediato

// Control de tiempo
float deltaTime = 0.0f;
float lastFrame = 0.0f;

// Prototipos de callbacks
void framebuffer_size_callback(GLFWwindow* window, int width, int height);
void mouse_callback(GLFWwindow* window, double xpos, double ypos);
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

    // Registro de callbacks
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetScrollCallback(window, scroll_callback);
    glfwSetKeyCallback(window, key_callback);

    // Modo inicial del cursor: visible para el inspector
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);

    // 3. Inicialización de GLAD (Glad 2)
    int version = gladLoadGL((GLADloadfunc)glfwGetProcAddress);
    if (version == 0)
    {
        std::cerr << "Error crítico: no se pudo inicializar GLAD." << std::endl;
        glfwTerminate();
        return -1;
    }

    std::cout << "[Motor Grafico] OpenGL version cargada: "
              << GLAD_VERSION_MAJOR(version) << "."
              << GLAD_VERSION_MINOR(version) << std::endl;
    std::cout << "[Motor Grafico] Renderer: " << glGetString(GL_RENDERER) << std::endl;
    std::cout << "[Motor Grafico] GLSL: " << glGetString(GL_SHADING_LANGUAGE_VERSION) << std::endl;

    // 4. Configuración del estado global de OpenGL
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);

    // 5. Carga de recursos del motor
    Shader basicShader("shaders/basic.vert", "shaders/basic.frag");
    CubeMesh cubeMesh;
    Transform cubeTransform(glm::vec3(0.0f, 0.0f, 0.0f),
                           glm::vec3(20.0f, 35.0f, 0.0f),
                           glm::vec3(1.2f, 1.2f, 1.2f));

    // 6. Inicialización del Inspector Gráfico (ImGui desacoplado)
    Inspector inspector;
    inspector.init(window);

    bool autoRotate = true;
    float autoRotateSpeed = 45.0f; // grados por segundo

    // 7. Ciclo principal de renderizado
    while (!glfwWindowShouldClose(window))
    {
        // Medición de deltaTime
        float currentFrame = static_cast<float>(glfwGetTime());
        deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;

        // Entrada por teclado
        processInput(window);

        // Actualización de transformaciones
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

        // Cálculo de matrices reales
        glm::mat4 model = cubeTransform.getModelMatrix();
        glm::mat4 view = camera.getViewMatrix();
        glm::mat4 projection = camera.getProjectionMatrix(aspectRatio);

        // Renderizado 3D de la escena
        glViewport(0, 0, display_w, display_h);
        glClearColor(0.12f, 0.14f, 0.18f, 1.0f); // Fondo azul-gris oscuro moderno
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // Dibujar el cubo con el shader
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

        // Intercambio de buffers y sondeo de eventos
        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    // 8. Liberación de recursos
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

void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods)
{
    (void)scancode;
    (void)mods;

    if (key == GLFW_KEY_TAB && action == GLFW_PRESS)
    {
        cursorCaptured = !cursorCaptured;
        if (cursorCaptured)
        {
            glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
            firstMouse = true;
        }
        else
        {
            glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
        }
    }
}

void processInput(GLFWwindow* window)
{
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);

    // Solo mover la cámara con teclado si está en modo cámara o si el usuario presiona las teclas de navegación
    if (cursorCaptured)
    {
        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
            camera.processKeyboard(CameraMovement::FORWARD, deltaTime);
        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
            camera.processKeyboard(CameraMovement::BACKWARD, deltaTime);
        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
            camera.processKeyboard(CameraMovement::LEFT, deltaTime);
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
            camera.processKeyboard(CameraMovement::RIGHT, deltaTime);
        if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS)
            camera.processKeyboard(CameraMovement::UP, deltaTime);
        if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS)
            camera.processKeyboard(CameraMovement::DOWN, deltaTime);
    }
}

void mouse_callback(GLFWwindow* window, double xposIn, double yposIn)
{
    (void)window;
    float xpos = static_cast<float>(xposIn);
    float ypos = static_cast<float>(yposIn);

    if (!cursorCaptured)
        return;

    if (firstMouse)
    {
        lastX = xpos;
        lastY = ypos;
        firstMouse = false;
    }

    float xoffset = xpos - lastX;
    float yoffset = lastY - ypos; // Invertido: coordenadas Y van de abajo hacia arriba en OpenGL
    lastX = xpos;
    lastY = ypos;

    camera.processMouseMovement(xoffset, yoffset);
}

void scroll_callback(GLFWwindow* window, double xoffset, double yoffset)
{
    (void)window;
    (void)xoffset;
    if (cursorCaptured)
    {
        camera.processMouseScroll(static_cast<float>(yoffset));
    }
}
