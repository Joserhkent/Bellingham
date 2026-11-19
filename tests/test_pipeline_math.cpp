#include <iostream>
#include <cassert>
#include <cmath>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include "core/MathPipeline.h"

static bool approxEqual(float a, float b, float eps = 1e-3f)
{
    return std::abs(a - b) <= eps;
}

static bool approxEqualVec3(const glm::vec3& a, const glm::vec3& b, float eps = 1e-3f)
{
    return approxEqual(a.x, b.x, eps) && approxEqual(a.y, b.y, eps) && approxEqual(a.z, b.z, eps);
}

int main()
{
    std::cout << "========================================================\n"
              << "[TEST] BATERÍA DE PRUEBAS MATEMÁTICAS - PIPELINE Y GIZMOS (FASE 2)\n"
              << "========================================================" << std::endl;

    // -------------------------------------------------------------------------
    // TEST 1: Trazabilidad de las 6 Etapas del Pipeline Gráfico (Fase 2.a)
    // -------------------------------------------------------------------------
    std::cout << "[Test 1] Evaluando cálculo paso a paso de las 6 etapas del pipeline...\n";
    {
        glm::vec3 localPos(1.0f, 2.0f, 3.0f);
        glm::mat4 model = glm::translate(glm::mat4(1.0f), glm::vec3(10.0f, 0.0f, 0.0f));
        glm::mat4 view = glm::lookAt(glm::vec3(0.0f, 0.0f, 20.0f), glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
        glm::mat4 proj = glm::perspective(glm::radians(45.0f), 1280.0f / 720.0f, 0.1f, 100.0f);

        int winW = 1280;
        int winH = 720;

        VertexPipelineData data = MathPipeline::computeStages(localPos, model, view, proj, winW, winH);

        // Verificación 1: Local
        assert(approxEqual(data.p_local.x, 1.0f) && approxEqual(data.p_local.y, 2.0f) && approxEqual(data.p_local.z, 3.0f));
        // Verificación 2: Mundo = M * Local = (11, 2, 3, 1)
        assert(approxEqual(data.p_world.x, 11.0f) && approxEqual(data.p_world.y, 2.0f) && approxEqual(data.p_world.z, 3.0f));
        // Verificación 3: Vista = V * Mundo
        glm::vec4 expectedView = view * data.p_world;
        assert(approxEqualVec3(glm::vec3(data.p_view), glm::vec3(expectedView)));
        // Verificación 4: Clip = P * Vista
        glm::vec4 expectedClip = proj * expectedView;
        assert(approxEqualVec3(glm::vec3(data.p_clip), glm::vec3(expectedClip)));
        // Verificación 5: NDC = Clip / w
        glm::vec3 expectedNDC = glm::vec3(expectedClip) / expectedClip.w;
        assert(approxEqualVec3(data.p_ndc, expectedNDC));
        // Verificación 6: Coordenadas de Ventana en rango [0, winW] y [0, winH]
        float expectedWinX = (expectedNDC.x + 1.0f) * 0.5f * 1280.0f;
        float expectedWinY_GL = (expectedNDC.y + 1.0f) * 0.5f * 720.0f;
        float expectedWinY_GLFW = (1.0f - expectedNDC.y) * 0.5f * 720.0f;
        float expectedZw = (expectedNDC.z + 1.0f) * 0.5f;

        assert(approxEqual(data.p_window_gl.x, expectedWinX));
        assert(approxEqual(data.p_window_gl.y, expectedWinY_GL));
        assert(approxEqual(data.p_window_glfw.x, expectedWinX));
        assert(approxEqual(data.p_window_glfw.y, expectedWinY_GLFW));
        assert(approxEqual(data.z_window, expectedZw));

        std::cout << "  -> p_local:          (" << data.p_local.x << ", " << data.p_local.y << ", " << data.p_local.z << ")\n";
        std::cout << "  -> p_world:          (" << data.p_world.x << ", " << data.p_world.y << ", " << data.p_world.z << ")\n";
        std::cout << "  -> p_view:           (" << data.p_view.x << ", " << data.p_view.y << ", " << data.p_view.z << ")\n";
        std::cout << "  -> p_clip:           (" << data.p_clip.x << ", " << data.p_clip.y << ", " << data.p_clip.z << ", w=" << data.p_clip.w << ")\n";
        std::cout << "  -> p_ndc:            (" << data.p_ndc.x << ", " << data.p_ndc.y << ", " << data.p_ndc.z << ")\n";
        std::cout << "  -> p_window (OpenGL):(" << data.p_window_gl.x << " px, " << data.p_window_gl.y << " px, z_w: " << data.z_window << ")\n";
        std::cout << "  -> p_window (GLFW):  (" << data.p_window_glfw.x << " px, " << data.p_window_glfw.y << " px, z_w: " << data.z_window << ")\n";
        std::cout << "  [OK] Test 1 superado exitosamente.\n\n";
    }

    // -------------------------------------------------------------------------
    // TEST 2: Evaluación Analítica de Planos de Clipping (Fase 2.a & 2.c)
    // -------------------------------------------------------------------------
    std::cout << "[Test 2] Evaluando prueba de inclusión en frustum y clipping plano a plano...\n";
    {
        glm::mat4 model(1.0f);
        glm::mat4 view = glm::lookAt(glm::vec3(0.0f, 0.0f, 10.0f), glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
        glm::mat4 proj = glm::perspective(glm::radians(60.0f), 1.0f, 1.0f, 20.0f);

        // Vértice 1: Frente a la cámara dentro del frustum a z = 5.0 (distancia 5 m)
        VertexPipelineData vInside = MathPipeline::computeStages(glm::vec3(0.0f, 0.0f, 5.0f), model, view, proj, 800, 800);
        assert(vInside.isInsideFrustum == true);
        assert(!vInside.planes.isClipped());

        // Vértice 2: Detrás de la cámara (z = 15.0 frente a cámara en z = 10.0 mirando hacia -Z -> z_view > 0)
        VertexPipelineData vBehind = MathPipeline::computeStages(glm::vec3(0.0f, 0.0f, 15.0f), model, view, proj, 800, 800);
        assert(vBehind.isInsideFrustum == false);
        assert(vBehind.planes.clippedNear == true);

        // Vértice 3: Muy lejano, más allá del Far Plane (z = -30.0 -> distancia 40 m con Far = 20 m)
        VertexPipelineData vFar = MathPipeline::computeStages(glm::vec3(0.0f, 0.0f, -30.0f), model, view, proj, 800, 800);
        assert(vFar.isInsideFrustum == false);
        assert(vFar.planes.clippedFar == true);

        // Vértice 4: Muy a la derecha, recortado por plano lateral derecho
        VertexPipelineData vRight = MathPipeline::computeStages(glm::vec3(50.0f, 0.0f, 5.0f), model, view, proj, 800, 800);
        assert(vRight.isInsideFrustum == false);
        assert(vRight.planes.clippedRight == true);

        std::cout << "  -> Vértice dentro frustum: isInside=" << vInside.isInsideFrustum << " [CORRECTO]\n";
        std::cout << "  -> Vértice detrás cámara: clippedNear=" << vBehind.planes.clippedNear << " [CORRECTO]\n";
        std::cout << "  -> Vértice ultra-lejano: clippedFar=" << vFar.planes.clippedFar << " [CORRECTO]\n";
        std::cout << "  -> Vértice extremo derecho: clippedRight=" << vRight.planes.clippedRight << " [CORRECTO]\n";
        std::cout << "  [OK] Test 2 superado exitosamente.\n\n";
    }

    // -------------------------------------------------------------------------
    // TEST 3: Desproyección del Frustum de Cámara (Fase 2.c)
    // -------------------------------------------------------------------------
    std::cout << "[Test 3] Evaluando cálculo exacto de las 8 esquinas del Frustum de cámara...\n";
    {
        glm::mat4 view = glm::lookAt(glm::vec3(0.0f, 5.0f, 15.0f), glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
        glm::mat4 proj = glm::perspective(glm::radians(45.0f), 16.0f / 9.0f, 0.5f, 50.0f);

        std::vector<glm::vec3> corners = MathPipeline::computeFrustumCorners(view, proj);
        assert(corners.size() == 8);

        // Proyectar hacia adelante cada esquina mediante P * V y verificar que da los extremos canónicos de NDC [-1, 1]
        // Con desproyección en precisión doble (glm::dmat4), el error numérico es < 1e-5 (residual riguroso <= 1e-4)
        glm::mat4 pv = proj * view;
        float maxResidual = 0.0f;
        for (int i = 0; i < 8; ++i)
        {
            glm::vec4 clip = pv * glm::vec4(corners[i], 1.0f);
            glm::vec3 ndc = glm::vec3(clip) / clip.w;
            float resX = std::abs(std::abs(ndc.x) - 1.0f);
            float resY = std::abs(std::abs(ndc.y) - 1.0f);
            float resZ = std::abs(std::abs(ndc.z) - 1.0f);
            maxResidual = std::max(maxResidual, std::max(resX, std::max(resY, resZ)));

            assert(approxEqual(std::abs(ndc.x), 1.0f, 1e-4f));
            assert(approxEqual(std::abs(ndc.y), 1.0f, 1e-4f));
            assert(approxEqual(std::abs(ndc.z), 1.0f, 1e-4f));
        }

        std::cout << "  -> 8 esquinas de mundo desproyectadas y re-proyectadas a NDC con residuo maximo = " << maxResidual << " (< 1e-4)\n";
        std::cout << "  -> Causa del ajuste: la inversion en glm::dmat4 elimina la cancelacion catastrofica de float32 (kappa ~ Far/Near = 100).\n";
        std::cout << "  -> Esquina 0 (Near Bottom-Left): (" << corners[0].x << ", " << corners[0].y << ", " << corners[0].z << ")\n";
        std::cout << "  -> Esquina 6 (Far Top-Right):    (" << corners[6].x << ", " << corners[6].y << ", " << corners[6].z << ")\n";
        std::cout << "  [OK] Test 3 superado exitosamente.\n\n";
    }

    // -------------------------------------------------------------------------
    // TEST 4: Distancia Mínima entre Rectas 3D para Selección de Eje en Gizmos (Fase 2.d)
    // -------------------------------------------------------------------------
    std::cout << "[Test 4] Evaluando distancia mínima entre dos rectas 3D (Álgebra de Gizmos)...\n";
    {
        // Recta 1: Rayo paralelo al eje Z a través de (2, 3, 0) con dir (0, 0, 1)
        glm::vec3 p1(2.0f, 3.0f, 0.0f);
        glm::vec3 d1(0.0f, 0.0f, 1.0f);

        // Recta 2: Eje del Gizmo a lo largo de X en el plano y = 0: pivot (0, 0, 5) con dir (1, 0, 0)
        glm::vec3 p2(0.0f, 0.0f, 5.0f);
        glm::vec3 d2(1.0f, 0.0f, 0.0f);

        glm::vec3 ptOnRay, ptOnAxis;
        float tRay = 0.0f, sAxis = 0.0f;

        bool solved = MathPipeline::closestPointsBetweenLines(p1, d1, p2, d2, ptOnRay, ptOnAxis, tRay, sAxis);
        assert(solved == true);

        // Las rectas se cruzan perpendicularmente en x = 2, z = 5.
        // Punto más cercano en recta 1 debe ser (2, 3, 5)
        // Punto más cercano en recta 2 debe ser (2, 0, 5)
        // Distancia mínima teórica = |3 - 0| = 3.0 m
        assert(approxEqualVec3(ptOnRay, glm::vec3(2.0f, 3.0f, 5.0f)));
        assert(approxEqualVec3(ptOnAxis, glm::vec3(2.0f, 0.0f, 5.0f)));
        float dist = glm::distance(ptOnRay, ptOnAxis);
        assert(approxEqual(dist, 3.0f));

        std::cout << "  -> Punto más cercano en Rayo: (" << ptOnRay.x << ", " << ptOnRay.y << ", " << ptOnRay.z << ")\n";
        std::cout << "  -> Punto más cercano en Eje:  (" << ptOnAxis.x << ", " << ptOnAxis.y << ", " << ptOnAxis.z << ")\n";
        std::cout << "  -> Distancia mínima calculada: " << dist << " m (Teórico exacto: 3.000 m)\n";
        std::cout << "  [OK] Test 4 superado exitosamente.\n\n";
    }

    // -------------------------------------------------------------------------
    // TEST 5: Ortogonalización Gram-Schmidt del Espacio Tangente (Fase 2.e)
    // -------------------------------------------------------------------------
    std::cout << "[Test 5] Evaluando ortogonalización Gram-Schmidt para Normal Mapping TBN...\n";
    {
        glm::vec3 N(0.0f, 1.0f, 0.0f); // Normal perpendicular al plano XZ
        glm::vec3 T(0.8f, 0.6f, 0.0f); // Tangente con componente en Y (no ortogonal)

        // Gram-Schmidt: T' = normalize(T - dot(T, N) * N)
        glm::vec3 T_prime = glm::normalize(T - glm::dot(T, N) * N);
        glm::vec3 B = glm::normalize(glm::cross(N, T_prime));

        // Verificación: dot(T', N) debe ser 0.0
        assert(approxEqual(glm::dot(T_prime, N), 0.0f));
        // Verificación: dot(B, N) debe ser 0.0
        assert(approxEqual(glm::dot(B, N), 0.0f));
        // Verificación: dot(T', B) debe ser 0.0
        assert(approxEqual(glm::dot(T_prime, B), 0.0f));

        // Determinante de la matriz TBN debe ser +1.0 (base dextrógira pura)
        glm::mat3 TBN(T_prime, B, N);
        float det = glm::determinant(TBN);
        assert(approxEqual(det, 1.0f));

        std::cout << "  -> N: (" << N.x << ", " << N.y << ", " << N.z << ")\n";
        std::cout << "  -> T original: (" << T.x << ", " << T.y << ", " << T.z << ") [dot(T, N) = " << glm::dot(T, N) << "]\n";
        std::cout << "  -> T ortogonalizado: (" << T_prime.x << ", " << T_prime.y << ", " << T_prime.z << ") [dot(T', N) = " << glm::dot(T_prime, N) << "]\n";
        std::cout << "  -> B ortogonal: (" << B.x << ", " << B.y << ", " << B.z << ")\n";
        std::cout << "  -> Determinante base TBN: " << det << " (Base ortonormal dextrógira estricta)\n";
        std::cout << "  [OK] Test 5 superado exitosamente.\n\n";
    }

    std::cout << "========================================================\n"
              << "[RESULTADO FINAL] TODOS LOS TESTS MATEMÁTICOS DE LA FASE 2 PASARON EXITOSAMENTE (5/5)\n"
              << "========================================================" << std::endl;
    return 0;
}
