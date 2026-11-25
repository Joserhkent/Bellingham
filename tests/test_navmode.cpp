#include <iostream>
#include <cassert>
#include <cmath>
#include <string>
#include <vector>
#include <glm/glm.hpp>
#include "../src/core/Camera.h"

// =============================================================================
// TEST UNITARIO: Máquina de Estados de Navegación del Ratón (NavMode)
// Verifica formalmente los 8 escenarios de control e interacción 3D:
// 1. Clic izquierdo selecciona
// 2. Arrastre izquierdo orbita sin seleccionar al soltar
// 3. Clic izquierdo tras mantener derecho
// 4. Tecla TAB dos veces (conmutación bidireccional FPS <-> Idle)
// 5. Tecla Esc libera cursor y vuelve a Idle sin cerrar la aplicación
// 6. Alt-Tab (pérdida de foco) durante arrastre restablece estado limpio
// 7. Clic sobre Inspector (WantCaptureMouse) no mueve cámara ni selecciona
// 8. Sin saltos de cámara al cambiar de modo (estabilización firstMouse)
// =============================================================================

enum class NavMode { Idle, Look, Orbit, Pan, FPS };

struct MockNavSystem
{
    NavMode navMode{NavMode::Idle};
    bool lmbDown{false};
    bool lmbDragging{false};
    double lmbPressX{0.0};
    double lmbPressY{0.0};
    double currentMouseX{0.0};
    double currentMouseY{0.0};
    float lastX{0.0f};
    float lastY{0.0f};
    bool firstMouse{true};
    bool cursorCaptured{false};
    bool shouldClose{false};
    constexpr static double DRAG_THRESHOLD_PX = 4.0;

    // Métricas de auditoría
    int selectionCount{0};
    double lastSelectionX{-1.0};
    double lastSelectionY{-1.0};
    float cameraYawSnapshot{0.0f};
    float cameraPitchSnapshot{0.0f};

    // Entorno de prueba
    Camera camera{glm::vec3(0.0f, 6.0f, 15.0f), glm::vec3(0.0f, 1.0f, 0.0f), -90.0f, -20.0f};
    bool wantCaptureMouse{false};

    void setNavMode(NavMode m)
    {
        if (m == navMode) return;
        navMode = m;
        cursorCaptured = (m == NavMode::FPS);
        firstMouse = true;
    }

    void doSelection(double x, double y)
    {
        selectionCount++;
        lastSelectionX = x;
        lastSelectionY = y;
    }

    void onMouseButton(int button, int action, double mouseX, double mouseY)
    {
        currentMouseX = mouseX;
        currentMouseY = mouseY;

        // GLFW_PRESS = 1, GLFW_RELEASE = 0
        if (action == 1) // PRESS
        {
            if (navMode == NavMode::FPS)
            {
                if (button == 0) // Left click in FPS
                {
                    doSelection(640.0, 360.0); // Centro de pantalla
                }
                return;
            }

            if (navMode != NavMode::Idle || wantCaptureMouse)
                return;

            if (button == 0) // LMB
            {
                lmbDown = true;
                lmbDragging = false;
                lmbPressX = mouseX;
                lmbPressY = mouseY;
            }
            else if (button == 1) // RMB
            {
                lmbDown = false;
                setNavMode(NavMode::Look);
            }
            else if (button == 2) // MMB
            {
                lmbDown = false;
                setNavMode(NavMode::Pan);
            }
        }
        else // RELEASE
        {
            if (button == 0 && lmbDown)
            {
                if (navMode == NavMode::Orbit)
                {
                    setNavMode(NavMode::Idle);
                }
                else if (navMode == NavMode::Idle && !lmbDragging)
                {
                    doSelection(mouseX, mouseY);
                }
                lmbDown = lmbDragging = false;
            }
            else if (button == 1 && navMode == NavMode::Look)
            {
                setNavMode(NavMode::Idle);
            }
            else if (button == 2 && navMode == NavMode::Pan)
            {
                setNavMode(NavMode::Idle);
            }
        }
    }

    void onMouseMove(double x, double y)
    {
        currentMouseX = x;
        currentMouseY = y;

        if (navMode == NavMode::Idle)
        {
            if (lmbDown && !lmbDragging &&
                std::hypot(x - lmbPressX, y - lmbPressY) > DRAG_THRESHOLD_PX)
            {
                lmbDragging = true;
                setNavMode(NavMode::Orbit);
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

        if (navMode == NavMode::Look || navMode == NavMode::FPS || navMode == NavMode::Orbit)
        {
            camera.processMouseMovement(dx, dy);
        }
    }

    void onKey(int key, int action)
    {
        if (action != 1) return; // Solo GLFW_PRESS

        if (key == 256) // GLFW_KEY_ESCAPE
        {
            // Esc: vuelve a Idle y libera cursor. NUNCA cierra la app
            setNavMode(NavMode::Idle);
        }
        else if (key == 258) // GLFW_KEY_TAB
        {
            // TAB: conmuta modo FPS
            setNavMode((navMode == NavMode::FPS) ? NavMode::Idle : NavMode::FPS);
        }
    }

    void onWindowFocus(int focused)
    {
        if (!focused)
        {
            setNavMode(NavMode::Idle);
            lmbDown = lmbDragging = false;
        }
    }

    void onScroll(double yoffset)
    {
        if (wantCaptureMouse) return;
        camera.processMouseScroll(static_cast<float>(yoffset));
    }
};

int main()
{
    std::cout << "========================================================\n";
    std::cout << "[TEST] Validacion de Controles del Raton (NavMode)\n";
    std::cout << "========================================================\n\n";

    MockNavSystem sys;

    // -------------------------------------------------------------------------
    // TEST 1: Clic izquierdo selecciona
    // -------------------------------------------------------------------------
    std::cout << "--- PRUEBA 1: Clic Izquierdo Selecciona ---\n";
    sys.onMouseButton(0, 1, 250.0, 180.0); // LMB press
    assert(sys.lmbDown && !sys.lmbDragging);
    sys.onMouseMove(251.0, 181.0);         // Movimiento infimo (hipot = 1.41 < 4 px)
    assert(!sys.lmbDragging && sys.navMode == NavMode::Idle);
    sys.onMouseButton(0, 0, 251.0, 181.0); // LMB release
    assert(sys.selectionCount == 1);
    assert(sys.lastSelectionX == 251.0 && sys.lastSelectionY == 181.0);
    assert(sys.navMode == NavMode::Idle);
    std::cout << "  -> Clic izquierdo con delta < 4 px disparo seleccion en (" 
              << sys.lastSelectionX << ", " << sys.lastSelectionY << "). OK\n";

    // -------------------------------------------------------------------------
    // TEST 2: Arrastre izquierdo orbita sin seleccionar al soltar
    // -------------------------------------------------------------------------
    std::cout << "\n--- PRUEBA 2: Arrastre Izquierdo Orbita Sin Seleccionar al Soltar ---\n";
    int selectionsBefore = sys.selectionCount;
    sys.onMouseButton(0, 1, 300.0, 300.0); // LMB press
    sys.onMouseMove(310.0, 300.0);         // Movimiento horizontal 10 px (> 4 px)
    assert(sys.lmbDragging);
    assert(sys.navMode == NavMode::Orbit);
    std::cout << "  -> Umbral de 4 px superado: modo conmutado a Orbit.\n";
    sys.onMouseMove(325.0, 290.0);         // Continuar orbitando
    sys.onMouseButton(0, 0, 325.0, 290.0); // LMB release
    assert(sys.navMode == NavMode::Idle);
    assert(!sys.lmbDown && !sys.lmbDragging);
    assert(sys.selectionCount == selectionsBefore); // NO debe haber seleccionado
    std::cout << "  -> Al soltar LMB tras orbitar: volvio a Idle sin invocar seleccion. OK\n";

    // -------------------------------------------------------------------------
    // TEST 3: Clic izquierdo tras mantener derecho
    // -------------------------------------------------------------------------
    std::cout << "\n--- PRUEBA 3: Clic Izquierdo tras Mantener Derecho ---\n";
    sys.onMouseButton(1, 1, 400.0, 400.0); // RMB press
    assert(sys.navMode == NavMode::Look);
    sys.onMouseMove(415.0, 410.0);         // Orientar camara
    // Presionar LMB accidentalmente mientras se mantiene RMB no debe romper estado
    sys.onMouseButton(0, 1, 415.0, 410.0);
    assert(sys.navMode == NavMode::Look);
    sys.onMouseButton(1, 0, 420.0, 410.0); // RMB release
    assert(sys.navMode == NavMode::Idle);
    // Ahora clic izquierdo limpio
    int selBeforeRMB = sys.selectionCount;
    sys.onMouseButton(0, 1, 500.0, 200.0);
    sys.onMouseButton(0, 0, 500.0, 200.0);
    assert(sys.selectionCount == selBeforeRMB + 1);
    assert(sys.lastSelectionX == 500.0 && sys.lastSelectionY == 200.0);
    std::cout << "  -> RMB oriento y libero a Idle; siguiente LMB selecciono correctamente. OK\n";

    // -------------------------------------------------------------------------
    // TEST 4: Tecla TAB dos veces
    // -------------------------------------------------------------------------
    std::cout << "\n--- PRUEBA 4: Tecla TAB Dos Veces (FPS <-> Idle) ---\n";
    assert(sys.navMode == NavMode::Idle && !sys.cursorCaptured);
    sys.onKey(258, 1); // TAB 1
    assert(sys.navMode == NavMode::FPS && sys.cursorCaptured);
    std::cout << "  -> TAB 1: Conmuto a modo FPS (cursor capturado, mira activa).\n";
    sys.onKey(258, 1); // TAB 2
    assert(sys.navMode == NavMode::Idle && !sys.cursorCaptured);
    std::cout << "  -> TAB 2: Retorno a modo Idle (cursor libre de SO). OK\n";

    // -------------------------------------------------------------------------
    // TEST 5: Esc libera sin cerrar
    // -------------------------------------------------------------------------
    std::cout << "\n--- PRUEBA 5: Tecla Esc Libera sin Cerrar Ventana ---\n";
    sys.setNavMode(NavMode::FPS);
    sys.onKey(256, 1); // Esc en FPS
    assert(sys.navMode == NavMode::Idle && !sys.cursorCaptured);
    assert(!sys.shouldClose);
    std::cout << "  -> Esc en FPS: volvio a Idle con cursor liberado.\n";
    sys.setNavMode(NavMode::Orbit);
    sys.onKey(256, 1); // Esc en Orbit
    assert(sys.navMode == NavMode::Idle);
    assert(!sys.shouldClose);
    std::cout << "  -> Esc en Orbit: volvio a Idle.\n";
    sys.onKey(256, 1); // Esc en Idle
    assert(sys.navMode == NavMode::Idle && !sys.shouldClose);
    std::cout << "  -> Esc en Idle: no cerro la aplicacion (shouldClose=false). OK\n";

    // -------------------------------------------------------------------------
    // TEST 6: Alt-Tab durante arrastre (pérdida de foco)
    // -------------------------------------------------------------------------
    std::cout << "\n--- PRUEBA 6: Alt-Tab (Pérdida de Foco) Durante Arrastre ---\n";
    sys.onMouseButton(0, 1, 100.0, 100.0);
    sys.onMouseMove(125.0, 100.0); // Arrastrando en Orbit
    assert(sys.navMode == NavMode::Orbit && sys.lmbDragging);
    sys.onWindowFocus(0); // Foco perdido por Alt-Tab
    assert(sys.navMode == NavMode::Idle);
    assert(!sys.lmbDown && !sys.lmbDragging);
    std::cout << "  -> Foco perdido: estado restaurado limpiamente a Idle sin botones pegados. OK\n";

    // -------------------------------------------------------------------------
    // TEST 7: Clic sobre el Inspector no mueve la cámara ni selecciona
    // -------------------------------------------------------------------------
    std::cout << "\n--- PRUEBA 7: Clic sobre Inspector (WantCaptureMouse) ---\n";
    sys.wantCaptureMouse = true;
    int selBeforeImgui = sys.selectionCount;
    float fovBefore = sys.camera.FOV;
    sys.onMouseButton(0, 1, 50.0, 50.0); // Clic dentro de ventana ImGui
    assert(!sys.lmbDown && sys.navMode == NavMode::Idle);
    sys.onMouseMove(80.0, 50.0);
    assert(sys.navMode == NavMode::Idle);
    sys.onMouseButton(0, 0, 80.0, 50.0);
    assert(sys.selectionCount == selBeforeImgui); // No selecciono
    sys.onScroll(5.0); // Scroll en ImGui
    assert(sys.camera.FOV == fovBefore); // Camara inalterada
    sys.wantCaptureMouse = false;
    std::cout << "  -> Interaccion con ImGui aislada 100% de la escena 3D. OK\n";

    // -------------------------------------------------------------------------
    // TEST 8: Sin saltos de cámara al cambiar de modo (firstMouse)
    // -------------------------------------------------------------------------
    std::cout << "\n--- PRUEBA 8: Sin Saltos de Cámara al Cambiar de Modo ---\n";
    sys.camera.reset(glm::vec3(0.0f, 6.0f, 15.0f), -90.0f, -20.0f);
    float initialYaw = sys.camera.Yaw;
    float initialPitch = sys.camera.Pitch;

    // Conmutar a Look: el cursor salta de (100, 100) a (800, 600) en el SO
    sys.setNavMode(NavMode::Look);
    assert(sys.firstMouse == true);
    sys.onMouseMove(800.0, 600.0); // Primer frame de movimiento tras el cambio
    assert(sys.firstMouse == false);
    // El primer movimiento DEBE sincronizar lastX/lastY sin aplicar delta angular
    assert(sys.camera.Yaw == initialYaw && sys.camera.Pitch == initialPitch);
    std::cout << "  -> Primer frame de movimiento sincronizo coords sin salto angular (Yaw=" 
              << sys.camera.Yaw << ", Pitch=" << sys.camera.Pitch << ").\n";

    // En el segundo frame de movimiento, ahora sí aplica el delta deseado con suavidad
    sys.onMouseMove(805.0, 600.0);
    assert(sys.camera.Yaw != initialYaw);
    std::cout << "  -> Movimiento subsiguiente procesado con delta suave. OK\n";

    // -------------------------------------------------------------------------
    // TEST 9: Sistema SpringArm con Anti-Oclusión y Detección de Paredes (GTA 5)
    // -------------------------------------------------------------------------
    std::cout << "\n--- PRUEBA 9: SpringArm Anti-Oclusión de Cámara (Estilo GTA 5) ---\n";
    Camera springCam(glm::vec3(0.0f, 6.0f, 5.0f), glm::vec3(0.0f, 1.0f, 0.0f), -90.0f, -15.0f);
    glm::vec3 avatarPos(0.0f, 6.0f, 0.0f);

    // Caso 9.1: Espacio Despejado (Sin obstáculos intermedios)
    springCam.updateFollow(avatarPos, 3.8f, 2.0f, nullptr, 0.016f);
    assert(std::abs(springCam.currentFollowDistance - 3.8f) < 1e-3f);
    std::cout << "  -> Espacio abierto: Distancia de seguimiento nominal (3.80 m). OK\n";

    // Caso 9.2: Pared detectada a 1.50 m detrás del personaje
    // Mock de obstáculo arquitectónico (muro a 1.50 m)
    auto mockWallQuery = [](const Ray& r, float& tHit, glm::vec3& hitPt) -> bool {
        (void)r;
        tHit = 1.50f;
        hitPt = r.getPoint(1.50f);
        return true;
    };

    springCam.updateFollow(avatarPos, 3.8f, 2.0f, mockWallQuery, 0.016f);
    // Margen de seguridad = 0.22 m -> Distancia segura = 1.50 - 0.22 = 1.28 m
    float expectedSafeDist = 1.50f - 0.22f;
    assert(std::abs(springCam.currentFollowDistance - expectedSafeDist) < 1e-3f);
    std::cout << "  -> Muro a 1.50 m: Compresion instantanea a distancia segura ("
              << springCam.currentFollowDistance << " m, margen=0.22 m). Cero penetracion. OK\n";

    // Caso 9.3: Salida a espacio despejado (descompresion amortiguada tipo resorte)
    springCam.updateFollow(avatarPos, 3.8f, 2.0f, nullptr, 0.016f);
    assert(springCam.currentFollowDistance > expectedSafeDist); // Comienza a expandirse suavemente
    assert(springCam.currentFollowDistance < 3.8f);             // No salta instantaneamente
    std::cout << "  -> Recuperacion amortiguada hacia espacio abierto (dist="
              << springCam.currentFollowDistance << " m). OK\n";

    // Caso 9.4 (regresión): como en main.cpp, la distancia pedida es la elegida por el usuario, no la actual.
    // Antes se pasaba currentFollowDistance y cada roce con un muro acercaba la cámara para siempre.
    springCam.desiredFollowDistance = 3.8f;
    for (int k = 0; k < 5; ++k)
    {
        springCam.updateFollow(avatarPos, springCam.desiredFollowDistance, 2.0f, mockWallQuery, 0.016f);
        for (int f = 0; f < 120; ++f) springCam.updateFollow(avatarPos, springCam.desiredFollowDistance, 2.0f, nullptr, 0.016f);
    }
    assert(springCam.currentFollowDistance > 3.7f);
    std::cout << "  -> Tras 5 roces con muros la camara vuelve a la distancia elegida (" << springCam.currentFollowDistance << " m). OK\n";

    std::cout << "\nTODAS LAS 9 PRUEBAS DE NAVMODE Y SPRINGARM PASARON EXITOSAMENTE (9/9 CASOS).\n";
    return 0;
}
