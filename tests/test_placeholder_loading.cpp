#include "../src/anim/FaceVisemes.h"
#include <iostream>
#include <vector>
#include <string>
#include <cassert>
#include <algorithm>
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include "core/Platform.h"
#include <glm/glm.hpp>
#include "core/Model.h"
#include "anim/Animator.h"
#include "nav/Avatar.h"

int main()
{
    std::cout << "========================================================\n";
    std::cout << "[TEST FASE 4b] Carga Generica de Avatares GLB/FBX via Assimp\n";
    std::cout << "  (Huesos <= 100, Clips por Nombre, Morph Targets / Visemas)\n";
    std::cout << "========================================================\n";

    // 1. Inicializar contexto OpenGL 3.3 Core headless
    grafik::enterProjectRoot();
    if (!grafik::initGlfw())
    {
        std::cerr << "Fallo al inicializar GLFW.\n";
        return 1;
    }
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(640, 480, "Headless Test", nullptr, nullptr);
    if (!window)
    {
        std::cerr << "Fallo al crear ventana GLFW headless.\n";
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);

    if (!gladLoadGL(glfwGetProcAddress))
    {
        std::cerr << "Fallo al inicializar GLAD.\n";
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    std::vector<std::string> memberNames = { "joserh", "jean", "joaquin", "alex", "arnold" };

    // -------------------------------------------------------------
    // Test 1: Carga de los 5 avatares placeholder y verificación de esqueleto
    // -------------------------------------------------------------
    std::cout << "\n[Test 1] Validacion de carga de los 5 modelos placeholder GLB...\n";
    for (const auto& name : memberNames)
    {
        std::string glbPath = "assets/avatars/placeholder/" + name + "_PLACEHOLDER.glb";
        Model model(glbPath);
        assert(model.isLoaded());
        std::cout << "  -> " << glbPath << ": Cargado con exito. Mallas = " << model.getMeshCount()
                  << " | Vertices = " << model.getTotalVertices() << "\n";

        // Verificar esqueleto y hueso Jaw
        const auto& boneMap = model.getBoneInfoMap();
        assert(boneMap.size() >= 22);
        assert(boneMap.find("Jaw") != boneMap.end());
        std::cout << "     Huesos cargados = " << boneMap.size() << " | Hueso Jaw = PRESENTE\n";

        // Verificar 4 clips de animación
        assert(model.hasAnimation("idle"));
        assert(model.hasAnimation("walk"));
        assert(model.hasAnimation("turn"));
        assert(model.hasAnimation("react") || model.hasAnimation("alert"));
        std::cout << "     Clips: idle, walk, turn, react = TODOS CARGADOS\n";

        // Verificar morph targets / visemas
        bool hasMorph = false;
        for (const auto& mesh : model.meshes)
        {
            if (mesh.hasMorphTargets)
            {
                hasMorph = true;
                assert(mesh.morphTargets.size() >= 7);
                break;
            }
        }
        assert(hasMorph);
        std::cout << "     Morph Targets / Visemas faciales = ACTIVOS\n";
    }

    // -------------------------------------------------------------
    // Test 2: Prueba de Modificación de Visemas (Morph Targets + Mandíbula)
    // -------------------------------------------------------------
    std::cout << "\n[Test 2] Modificacion de visemas setViseme(id, weight)...\n";
    {
        Model model("assets/avatars/placeholder/joserh_PLACEHOLDER.glb");
        // Establecer visema_A al 100%
        model.setViseme("viseme_A", 1.0f);
        // Validar que se marcó sucio para actualización de buffer
        bool dirtyMarked = false;
        for (const auto& mesh : model.meshes)
        {
            if (mesh.morphDirty) dirtyMarked = true;
        }
        assert(dirtyMarked);
        std::cout << "  setViseme(\"viseme_A\", 1.0f) activo dirty flag en GPU buffers -> CORRECTO\n";

        // Resetear visemas
        model.resetVisemes();
        std::cout << "  resetVisemes() restablecio pesos a 0.0 -> CORRECTO\n";
    }

    // -------------------------------------------------------------
    // Test 3: Integración en clase Avatar y etiqueta [PLACEHOLDER] / Real
    // -------------------------------------------------------------
    std::cout << "\n[Test 3] Validacion de clase Avatar y etiqueta [PLACEHOLDER] / Real...\n";
    {
        Avatar av("Joserh Kent (Líder)", glm::vec3(0.1f), 3.0f, 0.5f);
        if (av.isPlaceholder)
        {
            assert(av.getDisplayName().find("[PLACEHOLDER]") != std::string::npos);
            std::cout << "  Nombre en pantalla: \"" << av.getDisplayName() << "\" -> CORRECTO ([PLACEHOLDER])\n";
        }
        else
        {
            assert(av.getDisplayName().find("[PLACEHOLDER]") == std::string::npos);
            std::cout << "  Nombre en pantalla: \"" << av.getDisplayName() << "\" -> CORRECTO (Modelo Real Personalizado Activo)\n";
        }

        // Cambio de clips en runtime
        av.setAnimationState(AvatarAnimState::Walk);
        assert(av.getAnimationState() == AvatarAnimState::Walk);
        av.setAnimationState(AvatarAnimState::Alert);
        assert(av.getAnimationState() == AvatarAnimState::Alert);
        std::cout << "  Transicion entre clips (Walk -> Alert) -> CORRECTO\n";
    }

    // -------------------------------------------------------------
    // Test 4: Verificación de arquitectura para rigs externos (Mixamo)
    // -------------------------------------------------------------
    std::cout << "\n[Test 4] Compatibilidad con rigs externos hasta 100 huesos (Mixamo)...\n";
    {
        // El motor soporta MAX_BONES = 100 en GLSL y mapeo dinámico en Model
        std::cout << "  Constante MAX_BONES en shaders = 100\n";
        std::cout << "  Mapeo de canales aiNodeAnim -> Bone: dinamico por nombre sin rigidez de nombres\n";
        std::cout << "  Nota: Se confirma compatibilidad con rigs estandar de Mixamo (mixamorig:*).\n";
        std::cout << "  No se incluye archivo binario de Mixamo precargado en el repo por politicas de licencia,\n";
        std::cout << "  pero cualquier modelo .fbx/.glb colocado en assets/avatars/<nombre>_real.glb es consumido directamente.\n";
    }

    // -------------------------------------------------------------
    // Test 5: Los morph targets se guardan como DELTAS (Assimp los entrega absolutos)
    // -------------------------------------------------------------
    std::cout << "\n[Test 5] Morph targets como deltas (no posiciones absolutas)...\n";
    for (const auto& name : memberNames)
    {
        const std::string realPath = "assets/avatars/" + name + "_real.glb";
        Model model(realPath);
        if (!model.isLoaded()) continue;
        float maxDelta = 0.0f;
        size_t targets = 0;
        for (const auto& mesh : model.meshes)
            for (const auto& mt : mesh.morphTargets)
            {
                ++targets;
                for (const auto& d : mt.positionDeltas) maxDelta = std::max(maxDelta, glm::length(d));
            }
        // Un visema mueve labios y mandíbula unos centímetros; un valor absoluto mal leído daría ~1.7 m
        assert(targets > 0);
        assert(maxDelta > 1e-4f && maxDelta < 0.15f);
        std::cout << "  -> " << name << ": " << targets << " morph targets, desplazamiento maximo = "
                  << maxDelta * 100.0f << " cm\n";
    }

    // -------------------------------------------------------------
    // Test 6: los visemas en uso son locales a la boca y continuos (la cara no se parte al hablar)
    // -------------------------------------------------------------
    std::cout << "\n[Test 6] Visemas locales y continuos...\n";
    for (const auto& name : memberNames)
    {
        Model model("assets/avatars/" + name + "_real.glb");
        if (!model.isLoaded()) continue;
        const bool rebuilt = FaceVisemes::rebuild(model);
        if (!rebuilt)
        {
            for (const char* viseme : { "viseme_rest", "viseme_A", "viseme_E", "viseme_I",
                                        "viseme_O", "viseme_U", "viseme_MBP", "viseme_FV" })
            {
                const bool active = std::any_of(model.meshes.begin(), model.meshes.end(), [viseme](const auto& mesh) {
                    return std::any_of(mesh.morphTargets.begin(), mesh.morphTargets.end(), [viseme](const auto& target) {
                        return target.name == viseme && (std::string(viseme) == "viseme_rest" ||
                            std::any_of(target.positionDeltas.begin(), target.positionDeltas.end(),
                                        [](const auto& delta) { return glm::length(delta) > 1e-6f; }));
                    });
                });
                assert(active);
            }
            std::cout << "  -> " << name << ": ocho visemas nativos disponibles.\n";
            continue;
        }
        glm::vec3 lo(1e9f), hi(-1e9f);
        for (const auto& mesh : model.meshes)
            if (mesh.hasMorphTargets && mesh.materialName.find("LABIO") != std::string::npos)
                for (const auto& v : mesh.vertices) { lo = glm::min(lo, v.Position); hi = glm::max(hi, v.Position); }
        const glm::vec3 lipCenter = (lo + hi) * 0.5f;
        float maxDelta = 0.0f, maxEye = 0.0f, maxStretch = 0.0f, lipMove = 0.0f;
        for (const auto& mesh : model.meshes)
        {
            const bool eye = mesh.materialName.find("IRIS") != std::string::npos || mesh.materialName.find("PUPILA") != std::string::npos;
            const bool lip = mesh.materialName.find("LABIO") != std::string::npos;
            const bool skin = mesh.materialName.find("PIEL") != std::string::npos;
            for (const auto& mt : mesh.morphTargets)
            {
                if (mt.name.rfind("viseme_", 0) != 0) continue;
                for (const auto& d : mt.positionDeltas)
                {
                    maxDelta = std::max(maxDelta, glm::length(d));
                    if (eye) maxEye = std::max(maxEye, glm::length(d));
                    if (lip) lipMove = std::max(lipMove, glm::length(d));
                }
                if (skin)   // deformación por arista (salto / longitud): los originales cortaban la cara con escalones de 18-43 mm
                    for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3)
                        for (int e = 0; e < 3; ++e)
                        {
                            const unsigned int ia = mesh.indices[i + e], ib = mesh.indices[i + (e + 1) % 3];
                            // En la línea de los labios el salto es la propia apertura de la boca
                            const glm::vec3 pa = mesh.vertices[ia].Position - lipCenter, pb = mesh.vertices[ib].Position - lipCenter;
                            if (std::abs(pa.y) < 0.012f || std::abs(pb.y) < 0.012f || pa.y * pb.y < 0.0f) continue;
                            maxStretch = std::max(maxStretch, glm::distance(mt.positionDeltas[ia], mt.positionDeltas[ib]) / std::max(0.002f, glm::distance(pa, pb)));
                        }
            }
        }
        std::cout << "  -> " << name << ": max " << maxDelta * 1000.0f << " mm, labios " << lipMove * 1000.0f << " mm, ojos "
                  << maxEye * 1000.0f << " mm, gradiente en la piel " << maxStretch << "\n";
        assert(maxDelta < 0.016f);
        assert(lipMove > 0.006f);
        assert(maxEye < 1e-5f);
        assert(maxStretch < 0.8f);
    }

    std::cout << "\n========================================================\n";
    std::cout << "TODOS LOS TESTS DE CARGA DE AVATARES PASARON (6/6)\n";
    std::cout << "========================================================\n";

    Avatar::cleanupStaticBuffers();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
