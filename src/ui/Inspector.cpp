#include "Inspector.h"
#include "../core/CubeMesh.h"
#include "../core/MathPipeline.h"

#include <imgui.h>
#include <backends/imgui_impl_glfw.h>
#include <backends/imgui_impl_opengl3.h>
#include <iomanip>
#include <sstream>

Inspector::Inspector()
    : selectedVertexIndex(0),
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

    // Estilo moderno oscuro
    ImGui::StyleColorsDark();

    // Personalización de colores para legibilidad técnica
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 6.0f;
    style.FrameRounding = 4.0f;
    style.PopupRounding = 4.0f;
    style.ScrollbarRounding = 4.0f;
    style.GrabRounding = 4.0f;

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
            // GLM almacena matrices en orden column-major: mat[col][row]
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
    ImGui::SetNextWindowSize(ImVec2(480, 680), ImGuiCond_FirstUseEver);

    if (ImGui::Begin("Inspector Gráfico & Demostración Matemática"))
    {
        // 1. Estado y Control de Cámara / Interacción
        ImGui::SeparatorText("Modo de Interacción");
        if (cursorCaptured)
        {
            ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.4f, 1.0f), "Modo CÁMARA LIBRE (Mouse capturado)");
            ImGui::TextDisabled("Presiona [TAB] para liberar el cursor e interactuar con la UI.");
            ImGui::TextDisabled("WASD: Mover | Espacio/Shift: Subir/Bajar | Mouse: Mirar");
        }
        else
        {
            ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f), "Modo INSPECTOR (Cursor libre)");
            ImGui::TextDisabled("Presiona [TAB] para capturar el mouse y volar con la cámara.");
        }

        // 2. Transformaciones del Objeto 3D
        ImGui::Spacing();
        ImGui::SeparatorText("Transformación del Modelo (p_mundo = M * p_local)");
        ImGui::DragFloat3("Traslación (X, Y, Z)", &transform.Position.x, 0.05f);
        ImGui::SliderFloat3("Rotación (°)", &transform.Rotation.x, 0.0f, 360.0f);
        ImGui::DragFloat3("Escala", &transform.Scale.x, 0.05f, 0.05f, 10.0f);

        ImGui::Checkbox("Auto-rotar cubo", &autoRotate);
        if (autoRotate)
        {
            ImGui::SameLine();
            ImGui::SliderFloat("Velocidad", &autoRotateSpeed, 10.0f, 180.0f, "%.0f °/s");
        }

        if (ImGui::Button("Restablecer Transformación"))
        {
            transform.reset();
        }

        // 3. Control de Cámara
        ImGui::Spacing();
        ImGui::SeparatorText("Cámara y Proyección");
        ImGui::Text("Posición Cámara: (%.2f, %.2f, %.2f)", camera.Position.x, camera.Position.y, camera.Position.z);
        ImGui::Text("Yaw: %.1f° | Pitch: %.1f°", camera.Yaw, camera.Pitch);
        ImGui::SliderFloat("FOV (°)", &camera.FOV, 10.0f, 90.0f);

        bool isOrtho = camera.IsOrthographic;
        if (ImGui::Checkbox("Proyección Ortográfica", &isOrtho))
        {
            camera.IsOrthographic = isOrtho;
        }
        if (camera.IsOrthographic)
        {
            ImGui::SliderFloat("Tamaño Ortográfico", &camera.OrthoSize, 1.0f, 10.0f);
        }

        // 4. Matrices de Transformación (Model, View, Projection)
        ImGui::Spacing();
        ImGui::SeparatorText("Matrices del Pipeline Gráfico");
        drawMatrixTable("Matriz Model (M) [Local -> Mundo]", model);
        drawMatrixTable("Matriz View (V) [Mundo -> Vista]", view);
        drawMatrixTable("Matriz Projection (P) [Vista -> Clip]", projection);

        glm::mat4 mvp = projection * view * model;
        drawMatrixTable("Matriz MVP combinada (P * V * M)", mvp);

        // 5. Inspector de Vértice Paso a Paso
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

        ImGui::Checkbox("Ingresar vértice local personalizado", &useCustomVertex);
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

        // Cálculo en tiempo real con fórmulas reales del motor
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
            ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.4f, 1.0f), "[DENTRO DEL FRUSTUM]");
        }
        else
        {
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), "[FUERA / RECORTE]");
        }
        ImGui::Unindent();

        ImGui::BulletText("6. Coord. Ventana / Pantalla (p_ventana):");
        ImGui::Indent();
        ImGui::Text("X (pixels): %.2f px  |  Y (pixels): %.2f px  |  Z (profundidad [0,1]): %.4f",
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
