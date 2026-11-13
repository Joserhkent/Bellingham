#include "Inspector.h"
#include "../core/CubeMesh.h"
#include "../core/MathPipeline.h"

#include <imgui.h>
#include <backends/imgui_impl_glfw.h>
#include <backends/imgui_impl_opengl3.h>
#include <iomanip>
#include <sstream>

Inspector::Inspector()
    : selectedVertexIndex(6), // Seleccionar por defecto esquina frontal superior derecha (0.5, 0.5, 0.5)
      customVertex(0.5f, 0.5f, 0.5f),
      useCustomVertex(false)
{
}

Inspector::~Inspector()
{
}

void Inspector::init(GLFWwindow* window)
{
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    (void)io;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    // Estilo visual moderno de alto contraste
    ImGui::StyleColorsDark();

    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 8.0f;
    style.FrameRounding = 5.0f;
    style.PopupRounding = 5.0f;
    style.ScrollbarRounding = 5.0f;
    style.GrabRounding = 5.0f;
    style.ItemSpacing = ImVec2(8, 6);
    style.FramePadding = ImVec2(8, 4);

    // Colores de botones destacados
    style.Colors[ImGuiCol_Button] = ImVec4(0.20f, 0.45f, 0.70f, 1.0f);
    style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.30f, 0.55f, 0.85f, 1.0f);
    style.Colors[ImGuiCol_ButtonActive] = ImVec4(0.15f, 0.35f, 0.60f, 1.0f);

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330 core");
}

void Inspector::beginFrame()
{
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
}

void Inspector::drawMatrixTable(const char* label, const glm::mat4& mat)
{
    if (ImGui::TreeNode(label))
    {
        if (ImGui::BeginTable(label, 4, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchSame))
        {
            // GLM es column-major: mat[col][row]
            for (int row = 0; row < 4; ++row)
            {
                ImGui::TableNextRow();
                for (int col = 0; col < 4; ++col)
                {
                    ImGui::TableSetColumnIndex(col);
                    ImGui::Text("%8.4f", mat[col][row]);
                }
            }
            ImGui::EndTable();
        }
        ImGui::TreePop();
    }
}

void Inspector::render(Transform& transform,
                       Camera& camera,
                       const glm::mat4& model,
                       const glm::mat4& view,
                       const glm::mat4& projection,
                       int windowWidth,
                       int windowHeight,
                       bool& autoRotate,
                       float& autoRotateSpeed,
                       bool cursorCaptured)
{
    ImGui::SetNextWindowPos(ImVec2(10, 10), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(500, 700), ImGuiCond_FirstUseEver);

    if (ImGui::Begin("Inspector Gráfico & Demostración Matemática", nullptr, ImGuiWindowFlags_None))
    {
        // 1. Estado de Entrada y Atajos
        ImGui::SeparatorText("Estado de Navegación");
        if (cursorCaptured)
        {
            ImGui::TextColored(ImVec4(0.3f, 1.0f, 0.4f, 1.0f), "Modo CÁMARA LIBRE (Mouse Bloqueado)");
            ImGui::TextDisabled("Presiona [TAB] para liberar el cursor.");
        }
        else
        {
            ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.2f, 1.0f), "Modo INTERACTIVO (Cursor Libre)");
            ImGui::TextDisabled("Mantén Click Derecho para rotar cámara con el ratón.");
            ImGui::TextDisabled("O presiona [TAB] para alternar modo libre.");
        }
        ImGui::TextDisabled("Teclas de vuelo: W, A, S, D | Espacio: Subir | Shift: Bajar");

        // 2. Botones de Control Rápido del Modelo
        ImGui::Spacing();
        ImGui::SeparatorText("Acciones Rápidas del Modelo");

        // Botón grande para alternar giro automático
        if (autoRotate)
        {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.75f, 0.25f, 0.20f, 1.0f));
            if (ImGui::Button("Detener Giro Automático (P)", ImVec2(-1, 32)))
            {
                autoRotate = false;
            }
            ImGui::PopStyleColor();
        }
        else
        {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.20f, 0.65f, 0.30f, 1.0f));
            if (ImGui::Button("Iniciar Giro Automático (P)", ImVec2(-1, 32)))
            {
                autoRotate = true;
            }
            ImGui::PopStyleColor();
        }

        // Botones de rotación manual
        ImGui::Text("Rotación Manual:");
        if (ImGui::Button("Rotar X -15°")) transform.Rotation.x -= 15.0f;
        ImGui::SameLine();
        if (ImGui::Button("Rotar X +15°")) transform.Rotation.x += 15.0f;
        ImGui::SameLine();
        if (ImGui::Button("Rotar Y -15°")) transform.Rotation.y -= 15.0f;
        ImGui::SameLine();
        if (ImGui::Button("Rotar Y +15°")) transform.Rotation.y += 15.0f;

        // Botones de escala
        ImGui::Text("Escala del Cubo:");
        if (ImGui::Button("Escala - (0.8x)")) transform.Scale *= 0.8f;
        ImGui::SameLine();
        if (ImGui::Button("Escala + (1.25x)")) transform.Scale *= 1.25f;
        ImGui::SameLine();
        if (ImGui::Button("Restablecer Modelo (R)"))
        {
            transform.reset();
            autoRotate = false;
        }

        // Sliders directos de Transformación
        ImGui::Spacing();
        ImGui::SeparatorText("Parámetros de la Matriz Model (M)");
        ImGui::DragFloat3("Posición (X, Y, Z)", &transform.Position.x, 0.05f);
        ImGui::SliderFloat3("Rotación (Euler °)", &transform.Rotation.x, 0.0f, 360.0f);
        ImGui::DragFloat3("Escala (X, Y, Z)", &transform.Scale.x, 0.05f, 0.1f, 10.0f);

        // 3. Control de Cámara y Proyección
        ImGui::Spacing();
        ImGui::SeparatorText("Cámara y Proyección (V y P)");
        ImGui::Text("Posición Cámara: (%.2f, %.2f, %.2f)", camera.Position.x, camera.Position.y, camera.Position.z);
        ImGui::Text("Yaw: %.1f° | Pitch: %.1f° | FOV: %.1f°", camera.Yaw, camera.Pitch, camera.FOV);

        if (ImGui::Button("Cámara Frente"))
        {
            camera.Position = glm::vec3(0.0f, 0.0f, 4.0f);
            camera.Yaw = -90.0f;
            camera.Pitch = 0.0f;
        }
        ImGui::SameLine();
        if (ImGui::Button("Cámara Cenital (Arriba)"))
        {
            camera.Position = glm::vec3(0.0f, 5.0f, 0.01f);
            camera.Yaw = -90.0f;
            camera.Pitch = -89.0f;
        }
        ImGui::SameLine();
        if (ImGui::Button("Cámara Isométrica"))
        {
            camera.Position = glm::vec3(3.0f, 3.0f, 3.0f);
            camera.Yaw = -135.0f;
            camera.Pitch = -30.0f;
        }

        bool isOrtho = camera.IsOrthographic;
        if (ImGui::Checkbox("Alternar Proyección Ortográfica", &isOrtho))
        {
            camera.IsOrthographic = isOrtho;
        }

        // 4. Matrices del Pipeline Gráfico
        ImGui::Spacing();
        ImGui::SeparatorText("Matrices del Pipeline Gráfico");
        drawMatrixTable("Matriz Model (M) [Local -> Mundo]", model);
        drawMatrixTable("Matriz View (V) [Mundo -> Vista]", view);
        drawMatrixTable("Matriz Projection (P) [Vista -> Clip]", projection);

        glm::mat4 mvp = projection * view * model;
        drawMatrixTable("Matriz MVP combinada (P * V * M)", mvp);

        // 5. Trazabilidad Matemática de Vértice
        ImGui::Spacing();
        ImGui::SeparatorText("Trazabilidad Matemática de Vértice");

        const auto& uniqueVertices = CubeMesh::getUniqueVertices();
        const char* vertexNames[] = {
            "0: Esquina (-0.5, -0.5, -0.5) [Izq-Abajo-Atrás]",
            "1: Esquina ( 0.5, -0.5, -0.5) [Der-Abajo-Atrás]",
            "2: Esquina ( 0.5,  0.5, -0.5) [Der-Arriba-Atrás]",
            "3: Esquina (-0.5,  0.5, -0.5) [Izq-Arriba-Atrás]",
            "4: Esquina (-0.5, -0.5,  0.5) [Izq-Abajo-Frente]",
            "5: Esquina ( 0.5, -0.5,  0.5) [Der-Abajo-Frente]",
            "6: Esquina ( 0.5,  0.5,  0.5) [Der-Arriba-Frente]",
            "7: Esquina (-0.5,  0.5,  0.5) [Izq-Arriba-Frente]"
        };

        ImGui::Checkbox("Ingresar vértice local manual", &useCustomVertex);
        glm::vec3 activeLocalVertex;
        if (useCustomVertex)
        {
            ImGui::DragFloat3("p_local (X, Y, Z)", &customVertex.x, 0.05f);
            activeLocalVertex = customVertex;
        }
        else
        {
            ImGui::Combo("Vértice de referencia", &selectedVertexIndex, vertexNames, IM_ARRAYSIZE(vertexNames));
            activeLocalVertex = uniqueVertices[selectedVertexIndex];
        }

        // Fórmulas matemáticas reales
        VertexPipelineData stages = MathPipeline::computeStages(
            activeLocalVertex, model, view, projection, windowWidth, windowHeight);

        ImGui::BulletText("1. Coord. Local (p_local):");
        ImGui::Indent();
        ImGui::Text("(%.4f, %.4f, %.4f, w: %.1f)", stages.p_local.x, stages.p_local.y, stages.p_local.z, stages.p_local.w);
        ImGui::Unindent();

        ImGui::BulletText("2. Coord. Mundo (p_mundo = M * p_local):");
        ImGui::Indent();
        ImGui::Text("(%.4f, %.4f, %.4f, w: %.1f)", stages.p_world.x, stages.p_world.y, stages.p_world.z, stages.p_world.w);
        ImGui::Unindent();

        ImGui::BulletText("3. Coord. Vista (p_vista = V * p_mundo):");
        ImGui::Indent();
        ImGui::Text("(%.4f, %.4f, %.4f, w: %.1f)", stages.p_view.x, stages.p_view.y, stages.p_view.z, stages.p_view.w);
        ImGui::Unindent();

        ImGui::BulletText("4. Coord. Clip (p_clip = P * p_vista):");
        ImGui::Indent();
        ImGui::Text("(%.4f, %.4f, %.4f, w: %.4f)", stages.p_clip.x, stages.p_clip.y, stages.p_clip.z, stages.p_clip.w);
        ImGui::Unindent();

        ImGui::BulletText("5. Coord. NDC (p_ndc = p_clip / w_clip):");
        ImGui::Indent();
        ImGui::Text("(%.4f, %.4f, %.4f)", stages.p_ndc.x, stages.p_ndc.y, stages.p_ndc.z);
        if (stages.isInsideFrustum)
        {
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.4f, 1.0f), "[EN FRUSTUM]");
        }
        else
        {
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), "[RECORTADO]");
        }
        ImGui::Unindent();

        ImGui::BulletText("6. Coord. Ventana (p_ventana):");
        ImGui::Indent();
        ImGui::Text("X: %.1f px | Y: %.1f px | Profundidad Z: %.4f",
                    stages.p_window.x, stages.p_window.y, stages.p_window.z);
        ImGui::Unindent();
    }
    ImGui::End();
}

void Inspector::endFrame()
{
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

void Inspector::shutdown()
{
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
}
