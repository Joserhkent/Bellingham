#include <iostream>
#include <cassert>
#include <cmath>
#include <vector>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include "anim/AnimData.h"
#include "anim/Bone.h"
#include "anim/HumanoidRig.h"
#include "anim/Animation.h"
#include "anim/Animator.h"
#include "core/Vertex.h"

// Macro de aserción con mensaje informativo
#define ASSERT_TRUE(cond, msg) \
    do { \
        if (!(cond)) { \
            std::cerr << "[-] FALLO EN TEST: " << (msg) << " en " << __FILE__ << ":" << __LINE__ << std::endl; \
            std::exit(1); \
        } \
    } while (0)

#define ASSERT_NEAR(a, b, eps, msg) \
    do { \
        float diff = std::abs((a) - (b)); \
        if (diff > (eps)) { \
            std::cerr << "[-] FALLO EN TEST: " << (msg) << " | Esperado: " << (b) << ", Obtenido: " << (a) \
                      << ", Error: " << diff << " > " << (eps) << " en " << __FILE__ << ":" << __LINE__ << std::endl; \
            std::exit(1); \
        } \
    } while (0)

static void test_skeletal_hierarchy()
{
    std::cout << "[Test 1] Verificacion de Jerarquia Osea de 22 Articulaciones..." << std::endl;

    using namespace HumanoidJoints;
    ASSERT_TRUE(TOTAL_JOINTS >= 20, "El esqueleto debe contener al menos 20 articulaciones funcionales (Exigencia del Silabo)");
    ASSERT_TRUE(TOTAL_JOINTS == 22, "Se esperan 22 articulaciones anatomicas implementadas");

    AssimpNodeData root = HumanoidRig::createHumanoidHierarchy();
    ASSERT_TRUE(root.name == "Pelvis", "La raiz del arbol oseo debe ser Pelvis");

    // Pelvis debe tener 3 ramas principales: Spine, Thigh_L, Thigh_R
    ASSERT_TRUE(root.children.size() == 3, "Pelvis debe conectar con Columna y ambas piernas");

    // Verificar existencia de los 22 nombres
    for (int i = 0; i < TOTAL_JOINTS; ++i)
    {
        std::string name = getName(i);
        ASSERT_TRUE(name != "Unknown", "Cada ID de articulacion debe tener un nombre valido");
    }

    std::cout << "  -> 22 articulaciones funcionales verificadas en topologia jerarquica. PASO." << std::endl;
}

static void test_rest_pose_identity()
{
    std::cout << "[Test 2] Verificacion de Pose de Enlace (Bind Pose * Offset = Identidad)..." << std::endl;

    using namespace HumanoidJoints;
    auto boneInfoMap = HumanoidRig::createBoneInfoMap();
    ASSERT_TRUE(boneInfoMap.size() == static_cast<size_t>(TOTAL_JOINTS), "Mapa de huesos incompleto");

    for (int i = 0; i < TOTAL_JOINTS; ++i)
    {
        std::string name = getName(i);
        glm::vec3 globalPos = HumanoidRig::getRestGlobalPosition(i);
        glm::mat4 globalRest = glm::translate(glm::mat4(1.0f), globalPos);

        auto it = boneInfoMap.find(name);
        ASSERT_TRUE(it != boneInfoMap.end(), "Hueso no encontrado en mapa");

        glm::mat4 offset = it->second.offset;
        glm::mat4 identityCandidate = globalRest * offset;

        // Comprobar que identityCandidate es la matriz identidad I con tolerancia < 1e-5
        for (int row = 0; row < 4; ++row)
        {
            for (int col = 0; col < 4; ++col)
            {
                float expected = (row == col) ? 1.0f : 0.0f;
                ASSERT_NEAR(identityCandidate[col][row], expected, 1e-5f, "Matriz offset * globalRest debe ser Identidad");
            }
        }
    }

    std::cout << "  -> M* = G_rest * B^-1 = Identidad para todos los 22 huesos (error < 1e-5). PASO." << std::endl;
}

static void test_slerp_interpolation()
{
    std::cout << "[Test 3] Verificacion de Interpolacion de Rotacion SLERP y Posicion LERP..." << std::endl;

    std::vector<KeyPosition> posKeys = {
        { glm::vec3(0.0f, 0.0f, 0.0f), 0.0f },
        { glm::vec3(10.0f, 20.0f, 30.0f), 10.0f }
    };

    // Rotación de 0 a 90 grados alrededor de Y
    glm::quat q0 = glm::angleAxis(glm::radians(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    glm::quat q1 = glm::angleAxis(glm::radians(90.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    std::vector<KeyRotation> rotKeys = {
        { q0, 0.0f },
        { q1, 10.0f }
    };
    std::vector<KeyScale> scaleKeys = { { glm::vec3(1.0f), 0.0f } };

    Bone testBone("TestBone", 0, posKeys, rotKeys, scaleKeys);

    // Evaluar en t = 5.0 (exactamente a la mitad)
    glm::vec3 posMid = testBone.getInterpolatedPosition(5.0f);
    ASSERT_NEAR(posMid.x, 5.0f, 1e-4f, "LERP de posicion X a t=0.5");
    ASSERT_NEAR(posMid.y, 10.0f, 1e-4f, "LERP de posicion Y a t=0.5");
    ASSERT_NEAR(posMid.z, 15.0f, 1e-4f, "LERP de posicion Z a t=0.5");

    glm::quat rotMid = testBone.getInterpolatedRotation(5.0f);
    // Debe ser rotación unitaria de 45 grados en Y
    glm::quat expectedRot = glm::angleAxis(glm::radians(45.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    float dotVal = std::abs(glm::dot(rotMid, expectedRot));
    ASSERT_NEAR(dotVal, 1.0f, 1e-4f, "SLERP de cuaternion a t=0.5 debe coincidir con 45 grados");

    float len = glm::length(rotMid);
    ASSERT_NEAR(len, 1.0f, 1e-5f, "El cuaternion interpolado debe ser estrictamente unitario");

    std::cout << "  -> SLERP de cuaterniones y LERP de traslacion exactos. PASO." << std::endl;
}

static void test_procedural_animation_clips()
{
    std::cout << "[Test 4] Verificacion de los 4 Clips de Animacion (Reposo, Marcha, Giro, Reaccion)..." << std::endl;

    auto idle = Animation::createIdleAnimation();
    auto walk = Animation::createWalkAnimation();
    auto turn = Animation::createTurnAnimation();
    auto alert = Animation::createAlertAnimation();

    ASSERT_TRUE(idle != nullptr && idle->getName() == "Idle", "Clip Idle creado");
    ASSERT_TRUE(walk != nullptr && walk->getName() == "Walk", "Clip Walk creado");
    ASSERT_TRUE(turn != nullptr && turn->getName() == "Turn", "Clip Turn creado");
    ASSERT_TRUE(alert != nullptr && alert->getName() == "Alert", "Clip Alert creado");

    ASSERT_TRUE(idle->getDuration() > 0.0f, "Duracion de Idle valida");
    ASSERT_TRUE(walk->getDuration() > 0.0f, "Duracion de Walk valida");
    ASSERT_TRUE(turn->getDuration() > 0.0f, "Duracion de Turn valida");
    ASSERT_TRUE(alert->getDuration() > 0.0f, "Duracion de Alert valida");

    ASSERT_TRUE(idle->getBones().size() == 22, "Idle contiene los 22 huesos");
    ASSERT_TRUE(walk->getBones().size() == 22, "Walk contiene los 22 huesos");
    ASSERT_TRUE(turn->getBones().size() == 22, "Turn contiene los 22 huesos");
    ASSERT_TRUE(alert->getBones().size() == 22, "Alert contiene los 22 huesos");

    // Probar el Animator reproduciendo y actualizando frames
    Animator animator(idle);
    for (int frame = 0; frame < 60; ++frame)
    {
        animator.updateAnimation(1.0f / 60.0f);
        const auto& matrices = animator.getFinalBoneMatrices();
        ASSERT_TRUE(matrices.size() == 100, "Buffer de matrices final para shader es de 100 uniformes");

        // Verificar que no existan valores NaN o infinitos
        for (int b = 0; b < 22; ++b)
        {
            for (int r = 0; r < 4; ++r)
            {
                for (int c = 0; c < 4; ++c)
                {
                    float val = matrices[b][c][r];
                    ASSERT_TRUE(!std::isnan(val) && !std::isinf(val), "Matriz de hueso valida sin NaN");
                }
            }
        }
    }

    // Transición suave (cross-fading) de Idle a Walk
    animator.playAnimation(walk, 0.20f);
    animator.updateAnimation(0.10f); // Mitad del blend
    ASSERT_TRUE(animator.getCurrentClipName() == "Walk", "Clip activo actualizado");

    std::cout << "  -> 4 clips procedurales y transiciones cross-fade operativas al 100%. PASO." << std::endl;
}

static void test_vertex_skinning_weights()
{
    std::cout << "[Test 5] Verificacion de Asignacion y Normalizacion de Pesos de Skinning..." << std::endl;

    std::vector<Vertex> testVertices(5);
    testVertices[0].Position = glm::vec3(0.0f, 1.62f, 0.0f);  // Cabeza
    testVertices[1].Position = glm::vec3(0.0f, 1.25f, 0.0f);  // Pecho
    testVertices[2].Position = glm::vec3(0.25f, 1.05f, 0.0f); // Antebrazo izquierdo
    testVertices[3].Position = glm::vec3(0.10f, 0.50f, 0.0f); // Rodilla izquierda
    testVertices[4].Position = glm::vec3(-0.10f, 0.05f, 0.0f); // Pie derecho

    HumanoidRig::skinHumanoidVertices(testVertices);

    for (size_t i = 0; i < testVertices.size(); ++i)
    {
        const auto& v = testVertices[i];
        float sumWeights = 0.0f;
        int activeBones = 0;

        for (int k = 0; k < 4; ++k)
        {
            if (v.BoneIDs[k] >= 0)
            {
                activeBones++;
                ASSERT_TRUE(v.BoneIDs[k] < 22, "ID de hueso valido dentro del rango [0, 21]");
                ASSERT_TRUE(v.Weights[k] > 0.0f, "Peso de hueso positivo");
                sumWeights += v.Weights[k];
            }
        }

        ASSERT_TRUE(activeBones > 0, "Al menos un hueso asignado al vertice");
        ASSERT_NEAR(sumWeights, 1.0f, 1e-4f, "La suma de influencias sum(w_i) debe ser exactamente 1.0");
    }

    // Deformación física: simular transformación con matriz de skinning
    auto idle = Animation::createIdleAnimation();
    Animator anim(idle);
    anim.updateAnimation(0.0f);
    const auto& mats = anim.getFinalBoneMatrices();

    for (const auto& v : testVertices)
    {
        glm::vec4 skinnedPos(0.0f);
        for (int k = 0; k < 4; ++k)
        {
            if (v.BoneIDs[k] >= 0)
            {
                skinnedPos += (mats[v.BoneIDs[k]] * glm::vec4(v.Position, 1.0f)) * v.Weights[k];
            }
        }
        // En reposo (t=0), la posición deformada debe coincidir con la posición original
        ASSERT_NEAR(skinnedPos.x, v.Position.x, 1e-3f, "Skinning en t=0 reproduce pos original X");
        ASSERT_NEAR(skinnedPos.y, v.Position.y, 1e-3f, "Skinning en t=0 reproduce pos original Y");
        ASSERT_NEAR(skinnedPos.z, v.Position.z, 1e-3f, "Skinning en t=0 reproduce pos original Z");
    }

    std::cout << "  -> Pesos de skinning normalizados sum(w_i)=1.0 y transformacion exacta en GPU skinning. PASO." << std::endl;
}

int main()
{
    std::cout << "========================================================\n"
              << "[TEST] Bateria de Pruebas: Animacion Esqueletica y GPU Skinning (Fase 4)\n"
              << "========================================================" << std::endl;

    test_skeletal_hierarchy();
    test_rest_pose_identity();
    test_slerp_interpolation();
    test_procedural_animation_clips();
    test_vertex_skinning_weights();

    std::cout << "\n>>> TODOS LOS TESTS DE ANIMACION ESQUELETICA (FASE 4) PASARON SATISFACTORIAMENTE <<<\n" << std::endl;
    return 0;
}
