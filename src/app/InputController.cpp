#include "InputController.h"

#include "TeamControl.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <iostream>

namespace app
{
    // ------------------------------------------------------------------------------- selección por rayo
    void performRaycastSelection(int windowWidth, int windowHeight, const glm::mat4& view, const glm::mat4& projection)
    {
        if (g_Entities.empty() || windowWidth <= 0 || windowHeight <= 0) return;
        lastRay = Ray::fromScreen(currentMouseX, currentMouseY, windowWidth, windowHeight, view, projection);
        float closest = 1e9f;
        int hitIndex = -1;
        glm::vec3 best(0.0f);
        for (size_t i = 0; i < g_Entities.size(); ++i)
        {
            float t = 0.0f;
            glm::vec3 p(0.0f);
            if (g_Entities[i]->intersectRay(lastRay, t, p, true) && t > 0.0f && t < closest)
            {
                closest = t;
                best = p;
                hitIndex = static_cast<int>(i);
            }
        }
        for (auto* e : g_Entities) if (e) e->isSelected = false;
        lastRayHit = hitIndex >= 0;
        selectedEntityIndex = -1;
        if (!lastRayHit) return;
        lastHitDistance = closest;
        lastHitPoint = best;
        const Entity* e = g_Entities[hitIndex];
        g_pickHit = e->lastHit;
        if (e != g_pBuildingEntity)
        {
            selectedEntityIndex = hitIndex;
            g_Entities[hitIndex]->isSelected = true;
        }
        std::cout << "[Rayo] " << e->name << " t=" << closest << " m";
        if (e->lastHit.valid)
            std::cout << " | malla " << e->lastHit.mesh << ", triangulo " << e->lastHit.triangle << ", baricentricas ("
                      << e->lastHit.barycentric.x << ", " << e->lastHit.barycentric.y << ", " << e->lastHit.barycentric.z << ")";
        if (g_pNav) std::cout << " | " << g_pNav->describeLocation(best);
        std::cout << "\n";
    }

    glm::vec3 currentPivot()
    {
        if (selectedEntityIndex >= 0 && selectedEntityIndex < static_cast<int>(g_Entities.size()))
        {
            const AABB b = g_Entities[selectedEntityIndex]->getWorldAABB();
            return (b.min + b.max) * 0.5f;
        }
        return lastRayHit ? lastHitPoint : glm::vec3(43.0f, 4.0f, -5.0f);
    }

    void setNavMode(GLFWwindow* w, NavMode m)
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
        setCursorMode(w, m != NavMode::Idle && m != NavMode::DraggingGizmo);
    }

    void doSelection(GLFWwindow* w, double cx, double cy)
    {
        int winW, winH, fbW, fbH;
        glfwGetWindowSize(w, &winW, &winH);
        glfwGetFramebufferSize(w, &fbW, &fbH);
        const float aspect = fbH > 0 ? static_cast<float>(fbW) / static_cast<float>(fbH) : 1.0f;
        currentMouseX = cx;
        currentMouseY = cy;
        if (g_placeMode != PlaceMode::None)
        {
            placeAtCursor(Ray::fromScreen(cx, cy, winW, winH, camera.getViewMatrix(), camera.getProjectionMatrix(aspect)));
            return;
        }
        performRaycastSelection(winW, winH, camera.getViewMatrix(), camera.getProjectionMatrix(aspect));
    }

    Ray cursorRay(GLFWwindow* w, double x, double y)
    {
        int winW, winH, fbW, fbH;
        glfwGetWindowSize(w, &winW, &winH);
        glfwGetFramebufferSize(w, &fbW, &fbH);
        const float aspect = fbH > 0 ? static_cast<float>(fbW) / static_cast<float>(fbH) : 1.0f;
        return Ray::fromScreen(x, y, winW, winH, camera.getViewMatrix(), camera.getProjectionMatrix(aspect));
    }

    // ------------------------------------------------------------------------------------- callbacks
    void glfw_error_callback(int error, const char* description) { std::cerr << "[GLFW " << error << "] " << description << "\n"; }

    void framebuffer_size_callback(GLFWwindow*, int width, int height) { glViewport(0, 0, width, height); }

    void window_focus_callback(GLFWwindow* w, int focused)
    {
        if (!focused)
        {
            setNavMode(w, NavMode::Idle);
            lmbDown = lmbDragging = false;
            gizmo.resetInteraction();
            if (g_pVoice) g_pVoice->pushToTalk(false);
        }
    }

    void mouse_button_callback(GLFWwindow* w, int button, int action, int)
    {
        ImGuiIO& io = ImGui::GetIO();
        if (action == GLFW_PRESS)
        {
            if (navMode == NavMode::FPS || io.WantCaptureMouse) return;
            if (button == GLFW_MOUSE_BUTTON_LEFT && camera.mode == CameraMode::SEGUIMIENTO && !cursorCaptured)
            {
                cursorCaptured = true;
                setCursorMode(w, true);
                firstMouse = true;
                return;
            }
            if (button == GLFW_MOUSE_BUTTON_LEFT)
            {
                if (gizmo.type != GizmoType::None && selectedEntityIndex >= 0 &&
                    gizmo.updateInteraction(cursorRay(w, currentMouseX, currentMouseY), g_Entities[selectedEntityIndex], true))
                {
                    lmbDown = true;
                    lmbDragging = false;
                    setNavMode(w, NavMode::DraggingGizmo);
                    return;
                }
                lmbDown = true;
                lmbDragging = false;
                glfwGetCursorPos(w, &lmbPressX, &lmbPressY);
            }
            else if (button == GLFW_MOUSE_BUTTON_RIGHT)
            {
                lmbDown = false;
                if (gizmo.isDragging) gizmo.resetInteraction();
                if (camera.mode != CameraMode::SEGUIMIENTO) setNavMode(w, NavMode::Look);
            }
            else if (button == GLFW_MOUSE_BUTTON_MIDDLE)
            {
                lmbDown = false;
                if (gizmo.isDragging) gizmo.resetInteraction();
                setNavMode(w, NavMode::Pan);
            }
            return;
        }
        if (button == GLFW_MOUSE_BUTTON_LEFT)
        {
            if (gizmo.isDragging) { gizmo.resetInteraction(); setNavMode(w, NavMode::Idle); }
            else if (lmbDown)
            {
                if (navMode == NavMode::Orbit) setNavMode(w, NavMode::Idle);
                else if (navMode == NavMode::Idle && !lmbDragging && camera.mode != CameraMode::SEGUIMIENTO)
                {
                    double x, y;
                    glfwGetCursorPos(w, &x, &y);
                    doSelection(w, x, y);
                }
            }
            lmbDown = lmbDragging = false;
        }
        else if (button == GLFW_MOUSE_BUTTON_RIGHT && navMode == NavMode::Look) setNavMode(w, NavMode::Idle);
        else if (button == GLFW_MOUSE_BUTTON_MIDDLE && navMode == NavMode::Pan) setNavMode(w, NavMode::Idle);
    }

    void mouse_callback(GLFWwindow* w, double x, double y)
    {
        currentMouseX = x;
        currentMouseY = y;
        if (gizmo.isDragging && selectedEntityIndex >= 0)
        {
            gizmo.updateInteraction(cursorRay(w, x, y), g_Entities[selectedEntityIndex], true);
            return;
        }
        if (firstMouse)
        {
            lastX = static_cast<float>(x);
            lastY = static_cast<float>(y);
            firstMouse = false;
            return;
        }
        const float dx = static_cast<float>(x) - lastX;
        const float dy = lastY - static_cast<float>(y);
        lastX = static_cast<float>(x);
        lastY = static_cast<float>(y);

        if (cursorCaptured) { camera.processMouseMovement(dx, dy); return; }
        if (navMode == NavMode::Idle)
        {
            if (!ImGui::GetIO().WantCaptureMouse && gizmo.type != GizmoType::None && selectedEntityIndex >= 0)
            {
                float p = 0.0f;
                gizmo.hoveredAxis = gizmo.intersectRay(cursorRay(w, x, y), g_Entities[selectedEntityIndex]->transform.Position, p);
            }
            if (lmbDown && !lmbDragging && std::hypot(x - lmbPressX, y - lmbPressY) > DRAG_THRESHOLD_PX)
            {
                lmbDragging = true;
                setNavMode(w, NavMode::Orbit);
            }
            return;
        }
        switch (navMode)
        {
        case NavMode::Look:
        case NavMode::FPS: camera.processMouseMovement(dx, dy); break;
        case NavMode::Orbit:
            camera.processMouseMovement(dx, dy);
            camera.Position = orbitPivot - camera.Front * orbitDistance;
            break;
        case NavMode::Pan: camera.Position += (-camera.Right * dx + camera.Up * dy) * (0.0015f * orbitDistance); break;
        default: break;
        }
    }

    void scroll_callback(GLFWwindow*, double, double yoffset)
    {
        if (ImGui::GetIO().WantCaptureMouse) return;
        const float y = static_cast<float>(yoffset);
        if (camera.mode == CameraMode::SEGUIMIENTO)
            camera.desiredFollowDistance = std::clamp(camera.desiredFollowDistance - y * 0.4f, 1.5f, 12.0f);
        else if (navMode == NavMode::Look || navMode == NavMode::FPS)
            flySpeedScale = glm::clamp(flySpeedScale * (1.0f + 0.15f * y), 0.1f, 20.0f);
        else if (camera.IsOrthographic)
            camera.OrthoSize = std::clamp(camera.OrthoSize * (1.0f - 0.1f * y), 2.0f, 80.0f);
        else
            camera.Position += camera.Front * (y * std::max(glm::length(camera.Position - currentPivot()), 0.5f) * 0.1f);
    }

    void key_callback(GLFWwindow* window, int key, int, int action, int mods)
    {
        ImGuiIO& io = ImGui::GetIO();
        // Pulsar para hablar: se procesa también al soltar
        if (key == GLFW_KEY_Z && !io.WantTextInput && g_pVoice)
        {
            if (action == GLFW_PRESS && !g_pVoice->settings.consent)
            {
                showVoice = true;
                notify("Autorice el microfono en Consola de voz > Privacidad", 4.0f);
            }
            else if (action == GLFW_PRESS) g_pVoice->pushToTalk(true);
            else if (action == GLFW_RELEASE) g_pVoice->pushToTalk(false);
            return;
        }
        if (action != GLFW_PRESS || io.WantTextInput) return;

        switch (key)
        {
        case GLFW_KEY_ESCAPE:
            // Esc va de lo más urgente a lo menos: cortar la voz, cancelar la colocación, cerrar la ayuda, soltar el ratón
            if (g_pVoice && g_pVoice->stage() != VoicePipeline::Stage::Idle)
            {
                g_pVoice->cancel();
                notify("Voz cancelada");
                break;
            }
            if (g_placeMode != PlaceMode::None) { g_placeMode = PlaceMode::None; break; }
            if (showHelp) { showHelp = false; break; }
            selectedEntityIndex = -1;
            for (auto* e : g_Entities) if (e) e->isSelected = false;
            if (gizmo.isDragging) gizmo.resetInteraction();
            cursorCaptured = false;
            setCursorMode(window, false);
            setNavMode(window, NavMode::Idle);
            break;
        case GLFW_KEY_TAB:
            cursorCaptured = !cursorCaptured;
            setCursorMode(window, cursorCaptured);
            firstMouse = true;
            break;
        case GLFW_KEY_Q:
            if (camera.mode == CameraMode::SEGUIMIENTO && g_manualControl && activeAvatar() >= 0) trySit((*g_pAvatars)[activeAvatar()]);
            break;
        case GLFW_KEY_R:
            if (mods & GLFW_MOD_SHIFT)
            {
                for (auto* e : g_Entities) if (e) e->resetTransform();
                autoRotate = false;
                camera.reset();
                gizmo.resetInteraction();
                notify("Camara y transformaciones restablecidas");
            }
            else if (g_pVoice)
            {
                g_pVoice->repeat();   // requisito 9: repetir la última respuesta
            }
            break;
        case GLFW_KEY_1: case GLFW_KEY_2: case GLFW_KEY_3: case GLFW_KEY_4: enterFloor(window, key - GLFW_KEY_0); break;
        case GLFW_KEY_5: case GLFW_KEY_6: case GLFW_KEY_7: case GLFW_KEY_8: case GLFW_KEY_9: switchActiveAvatar(key - GLFW_KEY_5); break;
        case GLFW_KEY_X:
            if (g_pAvatars && !g_pAvatars->empty()) switchActiveAvatar((activeAvatar() + 1) % static_cast<int>(g_pAvatars->size()));
            break;
        case GLFW_KEY_C:
            if (camera.mode != CameraMode::SEGUIMIENTO) switchActiveAvatar(std::max(0, activeAvatar()));
            else setManualControl(!g_manualControl);
            break;
        case GLFW_KEY_F1: showHelp = !showHelp; break;
        case GLFW_KEY_F2: showInspector = !showInspector; if (showInspector) showTeacher = false; break;
        case GLFW_KEY_F4: showTeacher = !showTeacher; if (showTeacher) showInspector = false; break;
        case GLFW_KEY_F3: showVoice = !showVoice; break;
        case GLFW_KEY_V: g_PlayerCollision.noclip = !g_PlayerCollision.noclip; break;
        case GLFW_KEY_T: hideRoof = !hideRoof; break;
        case GLFW_KEY_B: lights.blackout = !lights.blackout; break;
        case GLFW_KEY_G: showNav = !showNav; break;
        case GLFW_KEY_N: showCrowd = !showCrowd; break;
        case GLFW_KEY_E:
            if (g_pDoors && !g_pDoors->toggleNearestPortal()) notify("No hay una puerta interactuable delante", 2.0f);
            break;
        case GLFW_KEY_H: g_requestChat = true; break;
        case GLFW_KEY_L: lights.flashlight = !lights.flashlight; break;
        case GLFW_KEY_P: autoRotate = !autoRotate; break;
        case GLFW_KEY_M: lightingModel = lightingModel == LightingModel::PHONG ? LightingModel::BLINN_PHONG : LightingModel::PHONG; break;
        case GLFW_KEY_F:
            if (g_pSim)
            {
                if (!g_pSim->alarmActive()) g_pSim->triggerAlarm();
                else notify("La alarma ya esta activa; recargue el escenario para reiniciar");
            }
            break;
        case GLFW_KEY_SPACE:
            if (g_pSim && (mods & GLFW_MOD_CONTROL)) g_pSim->setPaused(!g_pSim->paused());
            break;
        case GLFW_KEY_F12:
        {
            int fbW, fbH;
            glfwGetFramebufferSize(window, &fbW, &fbH);
            captureScreenshot("screenshot_manual.png", fbW, fbH);
            break;
        }
        default: break;
        }
    }

    void processInput(GLFWwindow* window)
    {
        ImGuiIO& io = ImGui::GetIO();
        if (io.WantTextInput) return;
        auto down = [&](int k) { return glfwGetKey(window, k) == GLFW_PRESS; };
        const bool shift = down(GLFW_KEY_LEFT_SHIFT);
        const float speedFactor = flySpeedScale * (shift ? 2.2f : 1.0f);

        const bool manualFollow = camera.mode == CameraMode::SEGUIMIENTO && g_manualControl &&
                                  activeAvatar() >= 0 && g_pSim;
        if (manualFollow)
        {
            constexpr float lookSpeed = 105.0f; // grados por segundo
            const float turn = static_cast<float>(down(GLFW_KEY_RIGHT)) - static_cast<float>(down(GLFW_KEY_LEFT));
            const float tilt = static_cast<float>(down(GLFW_KEY_UP)) - static_cast<float>(down(GLFW_KEY_DOWN));
            camera.Yaw += turn * lookSpeed * deltaTime;
            camera.Pitch = std::clamp(camera.Pitch + tilt * lookSpeed * deltaTime, -65.0f, 25.0f);
            camera.updateCameraVectors();
        }

        glm::vec3 hFront(camera.Front.x, 0.0f, camera.Front.z);
        hFront = glm::length(hFront) > 1e-4f ? glm::normalize(hFront) : glm::vec3(0, 0, -1);
        glm::vec3 hRight(camera.Right.x, 0.0f, camera.Right.z);
        hRight = glm::length(hRight) > 1e-4f ? glm::normalize(hRight) : glm::vec3(1, 0, 0);
        glm::vec3 wish(0.0f);
        if (down(GLFW_KEY_W) || (!manualFollow && down(GLFW_KEY_UP))) wish += hFront;
        if (down(GLFW_KEY_S) || (!manualFollow && down(GLFW_KEY_DOWN))) wish -= hFront;
        if (down(GLFW_KEY_A) || (!manualFollow && down(GLFW_KEY_LEFT))) wish -= hRight;
        if (down(GLFW_KEY_D) || (!manualFollow && down(GLFW_KEY_RIGHT))) wish += hRight;
        if (glm::length(wish) > 1e-4f) wish = glm::normalize(wish);

        const bool rmb = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS;
        camera.FOV = glm::mix(camera.FOV, rmb && navMode == NavMode::FPS ? 24.0f : 45.0f, std::min(1.0f, deltaTime * 12.0f));
        const bool crouch = down(GLFW_KEY_LEFT_CONTROL) || down(GLFW_KEY_LEFT_ALT);

        if (manualFollow)
        {
            // Integrante controlado: velocidad de marcha real del integrante (1.3-1.4 m/s; ×1.6 al correr)
            Avatar& av = (*g_pAvatars)[activeAvatar()];
            const int ai = activeAgentIndex();
            if (down(GLFW_KEY_SPACE)) g_PlayerCollision.jump();
            g_PlayerCollision.setCrouch(crouch);
            av.setCrouch(crouch);   // pose agachada con IK de piernas (antes se escalaba el modelo y se veía "encogido")
            float v = g_pSim->agents()[ai].desiredSpeed;
            if (crouch) v *= 0.5f;
            else if (shift) v *= 2.0f;   // trote ~2.8 m/s (antes ×1.6 apenas se notaba)
            const glm::vec3 step = wish * (v * deltaTime);
            g_PlayerCollision.playerRadius = g_PlayerCollision.avatarBodyRadius;   // el cuerpo visible (manos incluidas) no cruza muros
            glm::vec3 next = av.transform.Position + step;
            if (!g_PlayerCollision.noclip)
                next = g_PlayerCollision.resolveFootMovement(av.transform.Position, step, g_pBuildingEntity, deltaTime);
            av.applyManualLocomotion(next - av.transform.Position, deltaTime, wish);
            g_pSim->setManualPosition(ai, av.transform.Position, deltaTime);
        }
        else if (navMode == NavMode::FPS && !g_PlayerCollision.noclip)
        {
            if (down(GLFW_KEY_SPACE)) g_PlayerCollision.jump();
            g_PlayerCollision.setCrouch(crouch);
            g_PlayerCollision.playerRadius = 0.22f;   // cámara en primera persona: sin cuerpo visible
            float v = 1.4f * (crouch ? 0.5f : (shift ? 1.6f : 1.0f));
            const glm::vec3 delta = wish * (v * deltaTime);
            // Balanceo de cabeza como desfase de la vista (no se acumula en la posición física)
            if (glm::length(delta) > 1e-5f && g_PlayerCollision.isGrounded) g_bobPhase += deltaTime * (shift ? 14.0f : 9.5f);
            else g_bobPhase = 0.0f;
            camera.Position = g_PlayerCollision.resolveMovement(camera.Position, delta, g_pBuildingEntity, deltaTime);
        }
        else if (camera.mode != CameraMode::SEGUIMIENTO)
        {
            if (navMode == NavMode::FPS) camera.Position += wish * (camera.MovementSpeed * speedFactor * deltaTime);
            else
            {
                if (down(GLFW_KEY_W) || down(GLFW_KEY_UP)) camera.processKeyboard(CameraMovement::FORWARD, deltaTime * speedFactor);
                if (down(GLFW_KEY_S) || down(GLFW_KEY_DOWN)) camera.processKeyboard(CameraMovement::BACKWARD, deltaTime * speedFactor);
                if (down(GLFW_KEY_A) || down(GLFW_KEY_LEFT)) camera.processKeyboard(CameraMovement::LEFT, deltaTime * speedFactor);
                if (down(GLFW_KEY_D) || down(GLFW_KEY_RIGHT)) camera.processKeyboard(CameraMovement::RIGHT, deltaTime * speedFactor);
            }
            if (down(GLFW_KEY_SPACE) && !(down(GLFW_KEY_LEFT_CONTROL))) camera.processKeyboard(CameraMovement::UP, deltaTime * speedFactor);
            if (down(GLFW_KEY_LEFT_CONTROL)) camera.processKeyboard(CameraMovement::DOWN, deltaTime * speedFactor);
        }

        // Objeto seleccionado: J/K giro (Y), U/I cabeceo (X), RePág/AvPág escala (L queda para la linterna)
        if (selectedEntityIndex >= 0 && selectedEntityIndex < static_cast<int>(g_Entities.size()))
        {
            Entity* sel = g_Entities[selectedEntityIndex];
            const float rot = 90.0f * deltaTime;
            if (down(GLFW_KEY_J)) sel->transform.Rotation.y -= rot;
            if (down(GLFW_KEY_K)) sel->transform.Rotation.y += rot;
            if (down(GLFW_KEY_U)) sel->transform.Rotation.x -= rot;
            if (down(GLFW_KEY_I)) sel->transform.Rotation.x += rot;
            sel->transform.Rotation.x = normalizeAngle(sel->transform.Rotation.x);
            sel->transform.Rotation.y = normalizeAngle(sel->transform.Rotation.y);
            if (down(GLFW_KEY_PAGE_DOWN)) sel->transform.Scale = glm::max(glm::vec3(0.1f), sel->transform.Scale - glm::vec3(deltaTime));
            if (down(GLFW_KEY_PAGE_UP)) sel->transform.Scale += glm::vec3(deltaTime);
        }
    }
}
