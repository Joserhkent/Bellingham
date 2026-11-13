#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <iostream>
#include <cmath>
#include <imgui.h>

#include "core/Shader.h"
#include "core/Camera.h"
#include "core/Transform.h"
#include "core/CubeMesh.h"
#include "ui/Inspector.h"

// Dimensiones iniciales de la ventana
const unsigned int SCR_WIDTH = 1280;
const unsigned int SCR_HEIGHT = 720;

// Estado global de cámara y modelo
Camera camera(DEFAULT_CAMERA_POS);
Transform cubeTransform(glm::vec3(0.0f, 0.0f, 0.0f),
                       glm::vec3(20.0f, 35.0f, 0.0f),
                       glm::vec3(1.2f, 1.2f, 1.2f));

float lastX = SCR_WIDTH / 2.0f;
float lastY = SCR_HEIGHT / 2.0f;
bool firstMouse = true;
bool cursorCaptured = false;
bool rightMouseDragging = false;

bool autoRotate = false;
float autoRotateSpeed = 45.0f; // grados por segundo

// Control de tiempo entre fotogramas
float deltaTime = 0.0f;
float lastFrame = 0.0f;

// Prototipos de funciones
void framebuffer_size_callback(GLFWwindow* window, int width, int height);
void mouse_callback(GLFWwindow* window, double xpos, double ypos);
void mouse_button_callback(GLFWwindow* window, int button, int action, int mods);
void scroll_callback(GLFWwindow* window, double xoffset, double yoffset);
void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods);
void processInput(GLFWwindow* window);
void glfw_error_callback(int error, const char* description);
static void setCursorMode(GLFWwindow* window, bool captured);
static float normalizeAngle(float angle);

void glfw_error_callback(int error, const char* description)
{
    std::cerr << "[GLFW Error " << error << "]: " << description << std::endl;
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
                                          "Gemelo Digital - Motor Grafico (OpenGL 3.3 Core)",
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

    // 4. Inicialización de GLAD (Glad 2) - Carga de punteros de funciones OpenGL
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

    // 5. Registro de callbacks de GLFW.
    // NOTA ARQUITECTÓNICA: Se registran ANTES de inicializar ImGui porque ImGui_ImplGlfw
    // con install_callbacks=true guarda los punteros a los callbacks de usuario previamente
    // registrados (PrevUserCallback*) y los encadena en cada evento.
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetMouseButtonCallback(window, mouse_button_callback);
    glfwSetScrollCallback(window, scroll_callback);
    glfwSetKeyCallback(window, key_callback);

    setCursorMode(window, false);

    // 6. Configuración global de estados de OpenGL
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);

    // Scope interno: garantiza que todos los objetos OpenGL (Shader, CubeMesh, Inspector)
    // ejecuten sus destructores MIENTRAS el contexto de OpenGL aún sigue vivo y válido.
    {
        // Inicialización de la interfaz ImGui (después de GLAD y después de registrar callbacks)
        Inspector inspector;
        inspector.init(window);

        // Carga de recursos gráficos
        Shader basicShader("shaders/basic.vert", "shaders/basic.frag");
        CubeMesh cubeMesh;

        // Inicializar lastFrame justo antes de arrancar el bucle para evitar un primer deltaTime gigante
        lastFrame = static_cast<float>(glfwGetTime());

        // 7. Ciclo principal de renderizado
        while (!glfwWindowShouldClose(window))
        {
            // Medición de deltaTime con tiempo real del sistema
            float currentFrame = static_cast<float>(glfwGetTime());
            deltaTime = currentFrame - lastFrame;
            lastFrame = currentFrame;

            // Procesar eventos de GLFW
            glfwPollEvents();

            // Procesar entradas continuas de teclado
            processInput(window);

            // Actualización de rotación automática normalizada
            if (autoRotate)
            {
                cubeTransform.Rotation.y += autoRotateSpeed * deltaTime;
                cubeTransform.Rotation.y = normalizeAngle(cubeTransform.Rotation.y);
            }

            // Obtener dimensiones reales del framebuffer para el viewport
            int display_w, display_h;
            glfwGetFramebufferSize(window, &display_w, &display_h);
            float aspectRatio = (display_h > 0) ? (static_cast<float>(display_w) / static_cast<float>(display_h)) : 1.0f;

            // Cálculo de matrices matemáticas reales del pipeline gráfico
            glm::mat4 model = cubeTransform.getModelMatrix();
            glm::mat4 view = camera.getViewMatrix();
            glm::mat4 projection = camera.getProjectionMatrix(aspectRatio);

            // Renderizado 3D de la escena
            glViewport(0, 0, display_w, display_h);
            glClearColor(0.10f, 0.12f, 0.16f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

            // Dibujar geometría con el shader compilado
            basicShader.use();
            basicShader.setMat4("model", model);
            basicShader.setMat4("view", view);
            basicShader.setMat4("projection", projection);

            cubeMesh.draw();

            // Renderizado del Inspector (Dear ImGui desacoplado)
            inspector.beginFrame();
            inspector.render(cubeTransform, camera, model, view, projection,
                             display_w, display_h, autoRotate, autoRotateSpeed, cursorCaptured);
            inspector.endFrame();

            // Intercambio de buffers con vsync activo
            glfwSwapBuffers(window);
        }

        // Cierre explícito de los recursos de ImGui antes de salir del scope
        inspector.shutdown();
    } // Aquí se destruyen basicShader, cubeMesh e inspector llamando glDelete* válidamente

    // 8. Destrucción de la ventana y terminación de GLFW
    glfwDestroyWindow(window);
    glfwTerminate();

    std::cout << "[Motor Grafico] Sistema cerrado exitosamente sin fugas." << std::endl;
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
            // Si el cursor está sobre un elemento interactivo de ImGui, no capturar la cámara
            if (io.WantCaptureMouse)
                return;

            rightMouseDragging = true;
            firstMouse = true;
            setCursorMode(window, true);
        }
        else if (action == GLFW_RELEASE)
        {
            // Siempre procesar RELEASE para no dejar el arrastre atascado
            rightMouseDragging = false;
            if (!cursorCaptured)
            {
                setCursorMode(window, false);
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

    ImGuiIO& io = ImGui::GetIO();

    // Si el usuario está escribiendo texto en la UI, no disparar atajos globales
    if (io.WantTextInput)
        return;

    // TAB: Alternar modo de captura del mouse (solo si ImGui no está navegando por teclado)
    if (key == GLFW_KEY_TAB)
    {
        if (io.WantCaptureKeyboard)
            return;

        cursorCaptured = !cursorCaptured;
        firstMouse = true;
        setCursorMode(window, cursorCaptured);
    }

    // P: Pausar / Iniciar giro automático
    if (key == GLFW_KEY_P)
    {
        autoRotate = !autoRotate;
    }

    // R: Restablecer modelo, cámara y rotación
    if (key == GLFW_KEY_R)
    {
        cubeTransform.reset();
        autoRotate = false;
        camera.reset(); // Recalcula vectores de cámara y usa DEFAULT_CAMERA_POS
    }
}

void processInput(GLFWwindow* window)
{
    ImGuiIO& io = ImGui::GetIO();

    // Escape para cerrar la aplicación (no cerrar si el usuario está editando un campo de texto en la UI)
    if (!io.WantTextInput && glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
    {
        glfwSetWindowShouldClose(window, true);
    }

    // Navegación de cámara y manipulación del modelo por teclado
    if (!io.WantTextInput)
    {
        float speedFactor = (glfwGetKey(window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS) ? 2.5f : 1.0f;

        // Vuelo de cámara (WASD / Flechas / Espacio / Shift / Q / E)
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

        // Control directo por teclado del Cubo: J/L (Yaw), I/K (Pitch), U/O (Escala)
        float rotStep = 90.0f * deltaTime;
        if (glfwGetKey(window, GLFW_KEY_J) == GLFW_PRESS)
            cubeTransform.Rotation.y -= rotStep;
        if (glfwGetKey(window, GLFW_KEY_L) == GLFW_PRESS)
            cubeTransform.Rotation.y += rotStep;
        if (glfwGetKey(window, GLFW_KEY_I) == GLFW_PRESS)
            cubeTransform.Rotation.x -= rotStep;
        if (glfwGetKey(window, GLFW_KEY_K) == GLFW_PRESS)
            cubeTransform.Rotation.x += rotStep;

        // Normalizar los tres ángulos de rotación de Euler
        cubeTransform.Rotation.x = normalizeAngle(cubeTransform.Rotation.x);
        cubeTransform.Rotation.y = normalizeAngle(cubeTransform.Rotation.y);
        cubeTransform.Rotation.z = normalizeAngle(cubeTransform.Rotation.z);

        // Escala con U / O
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

    // Procesar orientación de la cámara solo si el mouse está capturado o se arrastra con click derecho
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
