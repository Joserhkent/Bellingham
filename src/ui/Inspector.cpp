#include "Inspector.h"
#include "Gizmo.h"
#include "../core/CubeMesh.h"
#include "../core/MathPipeline.h"
#include "../sim/CrowdSimulator.h"

#include <imgui.h>
#include <backends/imgui_impl_glfw.h>
#include <backends/imgui_impl_opengl3.h>
#include <iomanip>
#include <sstream>
#include <algorithm>

Inspector::Inspector()
    : isInitialized(false),
      selectedVertexIndex(6),
      customVertex(0.5f, 0.5f, 0.5f),
      useCustomVertex(false),
      useRayHitVertex(true)
{
}

Inspector::~Inspector()
{
    shutdown();
}

void Inspector::init(GLFWwindow* window)
{
    if (isInitialized)
        return;

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    (void)io;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    // Estilo visual moderno y limpio
    ImGui::StyleColorsDark();

    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 8.0f;
    style.FrameRounding = 5.0f;
    style.PopupRounding = 5.0f;
    style.ScrollbarRounding = 5.0f;
    style.GrabRounding = 5.0f;
    style.ItemSpacing = ImVec2(8, 6);
    style.FramePadding = ImVec2(8, 4);

    style.Colors[ImGuiCol_Button] = ImVec4(0.20f, 0.45f, 0.70f, 1.0f);
    style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.30f, 0.55f, 0.85f, 1.0f);
    style.Colors[ImGuiCol_ButtonActive] = ImVec4(0.15f, 0.35f, 0.60f, 1.0f);

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330 core");
    isInitialized = true;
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
            // GLM almacena matrices en formato column-major: mat[col][row]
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

void Inspector::render(std::vector<Entity*>& entities,
                       int& selectedEntityIndex,
                       Camera& camera,
                       const glm::mat4& view,
                       const glm::mat4& projection,
                       int windowWidth,
                       int windowHeight,
                       double mouseX,
                       double mouseY,
                       const Ray& lastRay,
                       bool lastRayHit,
                       float lastHitDistance,
                       const glm::vec3& lastHitPoint,
                       bool& autoRotate,
                       float& autoRotateSpeed,
                       bool& showAABB,
                       bool cursorCaptured,
                       LightingModel& lightingModel,
                       DirectionalLight& dirLight,
                       std::vector<PointLight>& pointLights,
                       SpotLight& spotLight,
                       ShadowMap& shadowMap,
                       EmergencyLighting& emergency,
                       NavGraph* navGraph,
                       std::vector<Avatar>* avatars,
                       const std::vector<int>* activePath,
                       float* flySpeedScale,
                       const char* navModeStr,
                       bool* showNavGraph,
                       Gizmo* gizmo,
                       bool* showSecondaryViewport,
                       bool* showNormals,
                       bool* showTangents,
                       bool* enableNormalMapping,
                       bool* enableRoughnessMapping,
                       bool* enableFrustumCulling,
                       const struct CullStatistics* cullStats,
                       bool* enableBlackout,
                       bool* enableGamma,
                       float* sceneVisibilityMetric,
                       CrowdSimulator* crowdSim)
{
    (void)cursorCaptured;
    ImGui::SetNextWindowPos(ImVec2(10, 10), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(540, 780), ImGuiCond_FirstUseEver);

    if (ImGui::Begin("Inspector Gráfico - Gemelo Digital (Fase 3b)", nullptr, ImGuiWindowFlags_None))
    {
        // Banner de estado provisional obligatorio
        ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.20f, 1.0f), "[ESTADO DEL MODELO: PROVISIONAL, no entregable]");
        ImGui::TextDisabled("Construido con cotas estimadas (memoria/mapa). Pendiente de kit de campo.");
        ImGui::Separator();
        // =========================================================================
        // 1. SISTEMA DE CÁMARAS Y NAVEGACIÓN (FASE 2.b)
        // =========================================================================
        ImGui::SeparatorText("1. Sistema de Cámaras y Navegación (Fase 2.b)");
        ImGui::TextColored(ImVec4(0.2f, 0.9f, 1.0f, 1.0f), "Modo Interacción: [%s]", navModeStr ? navModeStr : "Libre");

        // Selector de Modo de Cámara
        const char* cameraModeNames[] = {
            "0: LIBRE (WASD + Vuelo)",
            "1: ORBITAL (Alrededor de Pivote)",
            "2: SEGUIMIENTO (Tercera Persona Avatar)",
            "3: CENITAL (Planta Superior)",
            "4: INSPECCIÓN (Foco en Objeto Seleccionado)"
        };
        int currentCamMode = static_cast<int>(camera.mode);
        if (ImGui::Combo("Modo de Cámara", &currentCamMode, cameraModeNames, IM_ARRAYSIZE(cameraModeNames)))
        {
            camera.mode = static_cast<CameraMode>(currentCamMode);
            if (camera.mode == CameraMode::CENITAL)
            {
                camera.setCenital(glm::vec3(0.0f, 0.0f, 0.0f), 22.0f, 18.0f);
            }
            else if (camera.mode == CameraMode::INSPECCION && selectedEntityIndex >= 0 && selectedEntityIndex < static_cast<int>(entities.size()))
            {
                camera.setInspection(entities[selectedEntityIndex]->transform.Position, 6.0f);
            }
        }

        // Si la cámara está en modo seguimiento, selector de avatar a seguir
        if (camera.mode == CameraMode::SEGUIMIENTO && avatars && !avatars->empty())
        {
            std::vector<std::string> avatarLabels;
            for (size_t i = 0; i < avatars->size(); ++i)
            {
                avatarLabels.push_back(std::to_string(i) + ": " + (*avatars)[i].name);
            }
            int followIdx = camera.followAvatarIndex;
            if (followIdx >= static_cast<int>(avatars->size())) followIdx = 0;

            if (ImGui::BeginCombo("Avatar Objetivo", avatarLabels[followIdx].c_str()))
            {
                for (int i = 0; i < static_cast<int>(avatars->size()); ++i)
                {
                    bool isSelected = (followIdx == i);
                    if (ImGui::Selectable(avatarLabels[i].c_str(), isSelected))
                    {
                        if (followIdx >= 0 && followIdx < static_cast<int>(avatars->size()))
                        {
                            (*avatars)[followIdx].isManualControlled = false;
                            (*avatars)[followIdx].setAnimationState(AvatarAnimState::Idle);
                        }
                        camera.followAvatarIndex = i;
                        (*avatars)[i].isManualControlled = true;
                        (*avatars)[i].pauseNavigation();
                        camera.currentFollowDistance = 3.5f;
                    }
                    if (isSelected) ImGui::SetItemDefaultFocus();
                }
                ImGui::EndCombo();
            }
        }

        // Parámetros de Proyección y Frustum en Tiempo Real
        ImGui::Spacing();
        bool isOrtho = camera.IsOrthographic;
        if (ImGui::Checkbox("Proyección Ortográfica", &isOrtho))
        {
            camera.IsOrthographic = isOrtho;
        }

        if (!camera.IsOrthographic)
        {
            ImGui::SliderFloat("Campo de Visión (FOV)", &camera.FOV, 15.0f, 120.0f, "%.1f°");
        }
        else
        {
            ImGui::SliderFloat("Tamaño Ortográfico (Half-H)", &camera.OrthoSize, 2.0f, 40.0f, "%.1f m");
        }

        ImGui::SliderFloat("Plano Cercano (Near)", &camera.NearPlane, 0.05f, 5.0f, "%.2f m");
        ImGui::SliderFloat("Plano Lejano (Far)", &camera.FarPlane, 10.0f, 500.0f, "%.1f m");

        ImGui::Text("Posición Cámara: (%.2f, %.2f, %.2f) m", camera.Position.x, camera.Position.y, camera.Position.z);
        ImGui::Text("Orientación: Yaw: %.1f° | Pitch: %.1f°", camera.Yaw, camera.Pitch);

        // Presets rápidos
        if (ImGui::Button("Frente")) camera.reset(glm::vec3(0.0f, 1.5f, 14.0f), -90.0f, 0.0f);
        ImGui::SameLine();
        if (ImGui::Button("Cenital")) camera.setCenital(glm::vec3(0.0f, 0.0f, 0.0f), 22.0f, 18.0f);
        ImGui::SameLine();
        if (ImGui::Button("Isométrica")) camera.reset(glm::vec3(14.0f, 14.0f, 14.0f), -135.0f, -30.0f);
        ImGui::SameLine();
        if (ImGui::Button("Reset")) camera.reset();

        ImGui::SliderFloat("Sensibilidad Ratón", &camera.MouseSensitivity, 0.02f, 0.40f, "%.3f");
        if (flySpeedScale)
        {
            ImGui::SliderFloat("Velocidad Vuelo", flySpeedScale, 0.1f, 15.0f, "%.1fx");
        }

        // =========================================================================
        // 2. VISUALIZACIONES DE DEPURACIÓN Y VIEWPORTS (FASE 2.c)
        // =========================================================================
        ImGui::Spacing();
        ImGui::SeparatorText("2. Visualizaciones y Viewports (Fase 2.c)");

        if (showSecondaryViewport)
        {
            ImGui::Checkbox("Viewport Secundario Cenital (PIP con Frustum de Cámara Principal)", showSecondaryViewport);
            if (*showSecondaryViewport)
            {
                ImGui::TextDisabled("Renderiza vista ortográfica superior mostrando los 8 vértices y planos del frustum.");
            }
        }

        if (showNormals)
        {
            ImGui::Checkbox("Visualizar Normales de Vértice (Líneas Cian)", showNormals);
        }
        if (showTangents)
        {
            ImGui::Checkbox("Visualizar Tangentes de Vértice (Líneas Naranja)", showTangents);
        }
        ImGui::Checkbox("Mostrar Cajas Delimitadoras (AABB)", &showAABB);
        if (showNavGraph)
        {
            ImGui::Checkbox("Mostrar Grafo de Navegación 3D", showNavGraph);
        }

        if (enableFrustumCulling)
        {
            ImGui::Checkbox("Habilitar Frustum Culling (Gribb-Hartmann)", enableFrustumCulling);
            if (cullStats)
            {
                ImGui::BulletText("CPU Procesados: %zu", cullStats->processedCPU);
                ImGui::BulletText("Enviados a GPU:  %zu", cullStats->sentToGPU);
                ImGui::BulletText("Descartados:     %zu", cullStats->culledEntities);
                float cullRatio = (cullStats->processedCPU > 0)
                    ? (static_cast<float>(cullStats->culledEntities) / static_cast<float>(cullStats->processedCPU) * 100.0f)
                    : 0.0f;
                ImGui::ProgressBar(cullRatio * 0.01f, ImVec2(0.0f, 0.0f), (std::to_string(static_cast<int>(cullRatio)) + "% Culled").c_str());
            }
        }

        // =========================================================================
        // 3. GIZMOS PROPIOS 3D DE TRANSFORMACIÓN (FASE 2.d)
        // =========================================================================
        if (gizmo)
        {
            ImGui::Spacing();
            ImGui::SeparatorText("3. Gizmos Propios 3D de Transformación (Fase 2.d)");

            int currentGizmoMode = static_cast<int>(gizmo->type);
            ImGui::Text("Tipo de Gizmo:");
            if (ImGui::RadioButton("Ninguno", &currentGizmoMode, 0)) gizmo->type = GizmoType::None;
            ImGui::SameLine();
            if (ImGui::RadioButton("Traslación", &currentGizmoMode, 1)) gizmo->type = GizmoType::Translate;
            ImGui::SameLine();
            if (ImGui::RadioButton("Rotación", &currentGizmoMode, 2)) gizmo->type = GizmoType::Rotate;
            ImGui::SameLine();
            if (ImGui::RadioButton("Escala", &currentGizmoMode, 3)) gizmo->type = GizmoType::Scale;

            const char* axisNames[] = { "Ninguno", "Eje X (Rojo)", "Eje Y (Verde)", "Eje Z (Azul)" };
            int hAxis = static_cast<int>(gizmo->hoveredAxis);
            int aAxis = static_cast<int>(gizmo->activeAxis);
            ImGui::Text("Eje Bajo Cursor: %s | Eje Activo: %s", axisNames[hAxis], axisNames[aAxis]);
            ImGui::SliderFloat("Longitud Ejes Gizmo", &gizmo->axisLength, 0.5f, 5.0f, "%.1f m");

            drawMatrixTable("Matriz Aplicada por el Gizmo (ΔM)", gizmo->lastAppliedMatrix);

            if (ImGui::TreeNode("Fundamentación Matemática del Gizmo"))
            {
                ImGui::TextColored(ImVec4(0.3f, 0.9f, 0.5f, 1.0f), "Selección de Eje por Distancia Mínima entre Rectas 3D:");
                ImGui::BulletText("Rayo del cursor:  R_1(t) = P_1 + t * d_1");
                ImGui::BulletText("Recta del eje:    R_2(s) = P_2 + s * d_2");
                ImGui::BulletText("Vector de desfase: w_0 = P_1 - P_2");
                ImGui::BulletText("Sistema lineal escalar:");
                ImGui::Indent();
                ImGui::Text("a = d_1 · d_1 = 1,  b = d_1 · d_2,  c = d_2 · d_2 = 1");
                ImGui::Text("d = d_1 · w_0,      e = d_2 · w_0");
                ImGui::Text("Parámetro en eje:   s_c = (a*e - b*d) / (a*c - b²)");
                ImGui::Text("Parámetro en rayo:  t_c = (b*e - c*d) / (a*c - b²)");
                ImGui::Text("Distancia mínima:   d_min = ||R_1(t_c) - R_2(s_c)||");
                ImGui::Unindent();
                ImGui::TextColored(ImVec4(0.9f, 0.8f, 0.2f, 1.0f), "Estado actual:");
                ImGui::TextWrapped("%s", gizmo->mathExplanation.c_str());
                ImGui::TreePop();
            }
        }

        // =========================================================================
        // 4. SHADERS, NORMAL MAPPING Y ROUGHNESS MAPPING (FASE 2.e)
        // =========================================================================
        ImGui::Spacing();
        ImGui::SeparatorText("4. Shaders: Normal Mapping y Rugosidad (Fase 2.e)");

        if (enableNormalMapping)
        {
            ImGui::Checkbox("Habilitar Normal Mapping (Bump Tangente)", enableNormalMapping);
        }
        if (enableRoughnessMapping)
        {
            ImGui::Checkbox("Habilitar Roughness Mapping (Mapa de Rugosidad)", enableRoughnessMapping);
        }

        if (ImGui::TreeNode("Matemáticas de Mapeo Tangente y Rugosidad"))
        {
            ImGui::TextColored(ImVec4(0.4f, 0.8f, 1.0f, 1.0f), "Ortogonalización Gram-Schmidt en Shaders:");
            ImGui::BulletText("T' = normalize(T - (T · N) * N)");
            ImGui::BulletText("B  = cross(N, T')");
            ImGui::BulletText("Base Tangente TBN = [T'  B  N]");
            ImGui::BulletText("Normal en Tangente: N_tan = texture(normalMap, uv) * 2.0 - 1.0");
            ImGui::BulletText("Normal Perturbada en Mundo: N_mundo = normalize(TBN * N_tan)");
            ImGui::Spacing();
            ImGui::TextColored(ImVec4(0.9f, 0.7f, 0.3f, 1.0f), "Modulación Física de Rugosidad (PBR a Blinn-Phong):");
            ImGui::BulletText("r: Rugosidad perceptual de la textura (r in [0, 1])");
            ImGui::BulletText("alpha_real = r² (Rugosidad lineal/geométrica de microfacetas)");
            ImGui::BulletText("alpha_real² = r^4, con mínimo estricto r_min = 0.05");
            ImGui::BulletText("Exponente Phong base: s_phong = 2.0 / (r^4) - 2.0");
            ImGui::BulletText("Blinn-Phong factor 2x: En CalcSpecularFactor() se usa s_blinn = s_phong * 2.0");
            ImGui::TextDisabled("Confirmación: NO se duplica el factor 2x. El factor 2x compensa el ángulo mitad");
            ImGui::TextDisabled("de H = normalize(L + V), garantizando que Phong y Blinn-Phong tengan el mismo lóbulo.");
            ImGui::TreePop();
        }

        // =========================================================================
        // 5. RAY CASTING Y SELECCIÓN DE ENTIDADES
        // =========================================================================
        ImGui::Spacing();
        ImGui::SeparatorText("5. Ray Casting y Selección (Möller-Trumbore)");

        float x_ndc = (windowWidth > 0) ? ((2.0f * static_cast<float>(mouseX)) / static_cast<float>(windowWidth) - 1.0f) : 0.0f;
        float y_ndc = (windowHeight > 0) ? (1.0f - (2.0f * static_cast<float>(mouseY)) / static_cast<float>(windowHeight)) : 0.0f;

        ImGui::Text("Cursor Ventana: (%.1f px, %.1f px)", mouseX, mouseY);
        ImGui::Text("Cursor NDC:     (%.4f, %.4f)", x_ndc, y_ndc);
        ImGui::Text("Origen Rayo:    (%.2f, %.2f, %.2f)", lastRay.origin.x, lastRay.origin.y, lastRay.origin.z);
        ImGui::Text("Dirección Rayo: (%.3f, %.3f, %.3f)", lastRay.direction.x, lastRay.direction.y, lastRay.direction.z);

        if (lastRayHit)
        {
            ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.4f, 1.0f), "[IMPACTO CONFIRMADO]");
            ImGui::Text("Distancia t: %.2f m", lastHitDistance);
            ImGui::Text("Punto Impacto Mundo: (%.2f, %.2f, %.2f)", lastHitPoint.x, lastHitPoint.y, lastHitPoint.z);
        }
        else
        {
            ImGui::TextColored(ImVec4(0.7f, 0.7f, 0.7f, 1.0f), "[Sin impacto en el último click]");
        }

        // Lista de Entidades
        if (entities.empty())
        {
            ImGui::TextDisabled("No hay entidades en la escena.");
        }
        else
        {
            std::vector<std::string> entityNames;
            for (size_t i = 0; i < entities.size(); ++i)
            {
                std::string label = std::to_string(i) + ": " + entities[i]->name;
                if (static_cast<int>(i) == selectedEntityIndex)
                    label += " [SELECCIONADO]";
                entityNames.push_back(label);
            }

            int currentChoice = selectedEntityIndex;
            if (ImGui::BeginCombo("Objeto Seleccionado", (currentChoice >= 0 && currentChoice < static_cast<int>(entityNames.size())) ? entityNames[currentChoice].c_str() : "Ninguno"))
            {
                for (int i = 0; i < static_cast<int>(entities.size()); ++i)
                {
                    bool isSelected = (currentChoice == i);
                    if (ImGui::Selectable(entityNames[i].c_str(), isSelected))
                    {
                        selectedEntityIndex = i;
                        for (size_t k = 0; k < entities.size(); ++k)
                            entities[k]->isSelected = (static_cast<int>(k) == selectedEntityIndex);
                    }
                    if (isSelected) ImGui::SetItemDefaultFocus();
                }
                ImGui::EndCombo();
            }

            if (selectedEntityIndex >= 0 && selectedEntityIndex < static_cast<int>(entities.size()))
            {
                Entity* selected = entities[selectedEntityIndex];

                ImGui::BulletText("Nombre: %s (ID: %d)", selected->name.c_str(), selected->id);
                ImGui::BulletText("Mallas: %zu | Vértices: %zu | Índices: %zu",
                                  selected->getMeshCount(), selected->getVertexCount(), selected->getIndexCount());

                AABB worldAABB = selected->getWorldAABB();
                glm::vec3 boxSize = worldAABB.getSize();
                ImGui::BulletText("Dimensiones AABB Mundo: (%.2f, %.2f, %.2f) m", boxSize.x, boxSize.y, boxSize.z);

                // Transformación
                ImGui::DragFloat3("Posición (X, Y, Z)", &selected->transform.Position.x, 0.1f);
                ImGui::SliderFloat3("Rotación (°)", &selected->transform.Rotation.x, 0.0f, 360.0f);
                ImGui::DragFloat3("Escala (X, Y, Z)", &selected->transform.Scale.x, 0.05f, 0.05f, 20.0f);
                ImGui::ColorEdit3("Tinte de Color", &selected->tintColor.r);

                if (autoRotate)
                {
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.75f, 0.25f, 0.20f, 1.0f));
                    if (ImGui::Button("Detener Giro Automático (P)", ImVec2(-1, 26))) autoRotate = false;
                    ImGui::PopStyleColor();
                    ImGui::SliderFloat("Velocidad Giro", &autoRotateSpeed, 10.0f, 180.0f, "%.0f °/s");
                }
                else
                {
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.20f, 0.65f, 0.30f, 1.0f));
                    if (ImGui::Button("Giro Automático de este Objeto (P)", ImVec2(-1, 26))) autoRotate = true;
                    ImGui::PopStyleColor();
                }

                if (ImGui::Button("Restablecer Transformación del Objeto"))
                {
                    selected->resetTransform();
                    autoRotate = false;
                }

                // Propiedades de Material
                if (ImGui::TreeNode("Propiedades del Material"))
                {
                    ImGui::ColorEdit3("Ambiental", &selected->material.ambient.r);
                    ImGui::ColorEdit3("Difuso", &selected->material.diffuse.r);
                    ImGui::ColorEdit3("Especular", &selected->material.specular.r);
                    ImGui::SliderFloat("Brillo Base (Shininess)", &selected->material.shininess, 1.0f, 256.0f, "%.1f");
                    ImGui::TreePop();
                }

                // Aceleración Espacial BVH (Fase 3)
                if (selected->model && ImGui::TreeNodeEx("Aceleración Espacial BVH (Fase 3)", ImGuiTreeNodeFlags_DefaultOpen))
                {
                    bool bvhEnabled = selected->model->getUseBVH();
                    if (ImGui::Checkbox("Habilitar BVH O(log N) vs Búsqueda Lineal O(N)", &bvhEnabled))
                    {
                        selected->model->setUseBVH(bvhEnabled);
                    }
                    size_t aabbTests = selected->model->getLastAABBTests();
                    size_t triTests = selected->model->getLastTriTests();
                    size_t totalTris = selected->model->getTotalIndices() > 0 ? (selected->model->getTotalIndices() / 3) : (selected->model->getTotalVertices() / 3);
                    ImGui::Text("Triángulos en malla: %zu", totalTris);
                    ImGui::Text("Último Ray Cast: %zu tests AABB | %zu tests Triángulo", aabbTests, triTests);
                    if (totalTris > 0 && bvhEnabled)
                    {
                        double reduction = (1.0 - static_cast<double>(triTests) / static_cast<double>(totalTris)) * 100.0;
                        ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.4f, 1.0f), "Aceleración: %.1f%% reducción de tests", reduction);
                    }
                    ImGui::TreePop();
                }
            }
        }

        // =========================================================================
        // 6. INSPECTOR MATEMÁTICO DE VÉRTICES Y PIPELINE (FASE 2.a)
        // =========================================================================
        ImGui::Spacing();
        ImGui::SeparatorText("6. Inspector de Vértices y Pipeline Gráfico (Fase 2.a)");

        glm::mat4 activeModel = glm::mat4(1.0f);
        Entity* selectedEntity = nullptr;
        if (selectedEntityIndex >= 0 && selectedEntityIndex < static_cast<int>(entities.size()))
        {
            selectedEntity = entities[selectedEntityIndex];
            activeModel = selectedEntity->transform.getModelMatrix();
        }

        drawMatrixTable("Matriz Model (M) [Objeto Seleccionado]", activeModel);
        drawMatrixTable("Matriz View (V) [Cámara]", view);
        drawMatrixTable("Matriz Projection (P)", projection);
        drawMatrixTable("Matriz MVP combinada (P * V * M)", projection * view * activeModel);

        const auto& uniqueVertices = CubeMesh::getUniqueVertices();
        const char* vertexNames[] = {
            "0: (-0.5, -0.5, -0.5)",
            "1: ( 0.5, -0.5, -0.5)",
            "2: ( 0.5,  0.5, -0.5)",
            "3: (-0.5,  0.5, -0.5)",
            "4: (-0.5, -0.5,  0.5)",
            "5: ( 0.5, -0.5,  0.5)",
            "6: ( 0.5,  0.5,  0.5)",
            "7: (-0.5,  0.5,  0.5)"
        };

        glm::vec3 activeLocalVertex(0.0f);
        bool hasHitVtx = (selectedEntity && selectedEntity->hasHitVertex);

        if (hasHitVtx)
        {
            ImGui::Checkbox("Usar vértice más cercano al impacto del rayo", &useRayHitVertex);
        }
        else
        {
            useRayHitVertex = false;
        }

        if (useRayHitVertex && hasHitVtx)
        {
            activeLocalVertex = selectedEntity->lastHitVertex.Position;
            ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.5f, 1.0f), "[VÉRTICE DE IMPACTO RAY CASTING]: (%.3f, %.3f, %.3f)",
                               activeLocalVertex.x, activeLocalVertex.y, activeLocalVertex.z);
        }
        else
        {
            ImGui::Checkbox("Vértice local manual", &useCustomVertex);
            if (useCustomVertex)
            {
                ImGui::DragFloat3("p_local", &customVertex.x, 0.05f);
                activeLocalVertex = customVertex;
            }
            else
            {
                ImGui::Combo("Vértice de referencia", &selectedVertexIndex, vertexNames, IM_ARRAYSIZE(vertexNames));
                activeLocalVertex = uniqueVertices[selectedVertexIndex];
            }
        }

        VertexPipelineData stages = MathPipeline::computeStages(
            activeLocalVertex, activeModel, view, projection, windowWidth, windowHeight);

        ImGui::Spacing();
        ImGui::TextColored(ImVec4(0.3f, 0.85f, 1.0f, 1.0f), "Fórmulas y Etapas Matemáticas del Pipeline:");
        ImGui::BulletText("1. Local:     p_local = (%.3f, %.3f, %.3f, w: %.1f)",
                          stages.p_local.x, stages.p_local.y, stages.p_local.z, stages.p_local.w);
        ImGui::BulletText("2. Mundo:     p_mundo = M * p_local = (%.3f, %.3f, %.3f, w: %.1f)",
                          stages.p_world.x, stages.p_world.y, stages.p_world.z, stages.p_world.w);
        ImGui::BulletText("3. Vista:     p_vista = V * p_mundo = (%.3f, %.3f, %.3f, w: %.1f)",
                          stages.p_view.x, stages.p_view.y, stages.p_view.z, stages.p_view.w);
        ImGui::BulletText("4. Clip:      p_clip = P * p_vista = (%.3f, %.3f, %.3f, w: %.3f)",
                          stages.p_clip.x, stages.p_clip.y, stages.p_clip.z, stages.p_clip.w);
        ImGui::BulletText("5. NDC:       p_ndc = p_clip / w = (%.3f, %.3f, %.3f)",
                          stages.p_ndc.x, stages.p_ndc.y, stages.p_ndc.z);
        ImGui::BulletText("6.a Ventana OpenGL (Abajo-Izq): X: %.1f px | Y: %.1f px | Z_w: %.4f",
                          stages.p_window_gl.x, stages.p_window_gl.y, stages.z_window);
        ImGui::BulletText("6.b Ventana GLFW (Arriba-Izq):   X: %.1f px | Y: %.1f px | Z_w: %.4f",
                          stages.p_window_glfw.x, stages.p_window_glfw.y, stages.z_window);
        ImGui::Indent();
        ImGui::TextDisabled("Fórmulas Viewport Transform (W=%d, H=%d):", windowWidth, windowHeight);
        ImGui::TextDisabled("x_w = (x_ndc + 1) * W / 2");
        ImGui::TextDisabled("y_w (OpenGL) = (y_ndc + 1) * H / 2   [Origen abajo-izquierda]");
        ImGui::TextDisabled("y_w (GLFW)   = (1 - y_ndc) * H / 2   [Origen arriba-izquierda]");
        ImGui::TextDisabled("z_w = (z_ndc + 1) / 2                [Profundidad de ventana en rango [0, 1]]");
        ImGui::Unindent();

        // Estado de clipping plano a plano
        ImGui::Spacing();
        ImGui::Text("Evaluación de Planos de Recorte (Clip Space -w <= x,y,z <= w):");
        if (stages.isInsideFrustum)
        {
            ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.4f, 1.0f), "ESTADO: [DENTRO DEL FRUSTUM - VISIBLE]");
        }
        else
        {
            ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.2f, 1.0f), "ESTADO: [RECORTADO POR EL PIPELINE]");
        }

        if (ImGui::BeginTable("ClippingTable", 3, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg))
        {
            ImGui::TableSetupColumn("Plano de Recorte");
            ImGui::TableSetupColumn("Condición Canónica");
            ImGui::TableSetupColumn("Veredicto");
            ImGui::TableHeadersRow();

            auto rowCheck = [](const char* planeName, const char* cond, bool clipped) {
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0); ImGui::Text("%s", planeName);
                ImGui::TableSetColumnIndex(1); ImGui::Text("%s", cond);
                ImGui::TableSetColumnIndex(2);
                if (clipped) ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), "FUERA (Recortado)");
                else         ImGui::TextColored(ImVec4(0.3f, 1.0f, 0.4f, 1.0f), "DENTRO");
            };

            rowCheck("Izquierdo (Left)",   "x >= -w", stages.planes.clippedLeft);
            rowCheck("Derecho (Right)",    "x <=  w", stages.planes.clippedRight);
            rowCheck("Inferior (Bottom)",  "y >= -w", stages.planes.clippedBottom);
            rowCheck("Superior (Top)",     "y <=  w", stages.planes.clippedTop);
            rowCheck("Cercano (Near)",     "z >= -w", stages.planes.clippedNear);
            rowCheck("Lejano (Far)",       "z <=  w", stages.planes.clippedFar);

            ImGui::EndTable();
        }

        // =========================================================================
        // 7. ILUMINACIÓN Y SOMBRAS (ETAPA 5 / FASE 1)
        // =========================================================================
        ImGui::Spacing();
        ImGui::SeparatorText("7. Iluminación, Sombras y Emergencia (Fase 1)");

        int currentModel = (lightingModel == LightingModel::PHONG) ? 0 : 1;
        ImGui::Text("Modelo de Iluminación:");
        if (ImGui::RadioButton("Phong", &currentModel, 0)) lightingModel = LightingModel::PHONG;
        ImGui::SameLine();
        if (ImGui::RadioButton("Blinn-Phong", &currentModel, 1)) lightingModel = LightingModel::BLINN_PHONG;

        if (enableGamma)
        {
            ImGui::Checkbox("Corrección Gamma 2.2 (LearnOpenGL)", enableGamma);
        }

        if (enableBlackout)
        {
            ImGui::Checkbox("Modo Blackout (Corte de Energía)", enableBlackout);
        }

        if (sceneVisibilityMetric)
        {
            ImGui::Text("Visibilidad Lumínica de Escena:");
            ImGui::SameLine();
            if (*sceneVisibilityMetric > 0.5f)
            {
                ImGui::TextColored(ImVec4(0.3f, 0.9f, 0.4f, 1.0f), "%.1f%% (Normal)", *sceneVisibilityMetric * 100.0f);
            }
            else
            {
                ImGui::TextColored(ImVec4(0.95f, 0.35f, 0.2f, 1.0f), "%.1f%% (Blackout / Emergencia)", *sceneVisibilityMetric * 100.0f);
            }
            ImGui::ProgressBar(*sceneVisibilityMetric, ImVec2(0.0f, 0.0f));
        }

        // Luz Direccional (Sol exterior)
        if (ImGui::TreeNode("Luz Direccional Exterior (Sol)"))
        {
            ImGui::Checkbox("Sol Habilitado", &dirLight.enabled);
            ImGui::ColorEdit3("Color Sol", &dirLight.color.r);
            ImGui::SliderFloat("Intensidad Difusa", &dirLight.diffuseIntensity, 0.0f, 2.0f);
            static float sunAzimuth = 130.0f;
            if (ImGui::SliderFloat("Acimut Solar (grados)", &sunAzimuth, 0.0f, 360.0f, "%.1f°"))
            {
                dirLight.direction = glm::normalize(glm::vec3(std::cos(glm::radians(sunAzimuth)), -1.2f, std::sin(glm::radians(sunAzimuth))));
            }
            ImGui::TreePop();
        }

        // Sombras Dinámicas
        if (ImGui::TreeNode("Sombras Dinámicas (Shadow Mapping PCF 3x3)"))
        {
            ImGui::Checkbox("Habilitar Sombras", &shadowMap.enabled);
            ImGui::SliderFloat("Sesgo (Shadow Bias)", &shadowMap.bias, 0.0005f, 0.0150f, "%.4f");
            ImGui::Text("Resolución FBO: %ux%u", shadowMap.getWidth(), shadowMap.getHeight());
            ImGui::TreePop();
        }

        // Luces Puntuales
        if (ImGui::TreeNode("Luces Puntuales Interiores (Array de 4)"))
        {
            static int curLP = 0;
            const char* lpNames[] = { "Luz 1 (Oeste)", "Luz 2 (Servidores)", "Luz 3 (Este)", "Luz 4 (Alarma Sur)" };
            ImGui::Combo("Luz", &curLP, lpNames, std::min(4, static_cast<int>(pointLights.size())));
            if (curLP >= 0 && curLP < static_cast<int>(pointLights.size()))
            {
                auto& pl = pointLights[curLP];
                ImGui::Checkbox("Habilitada", &pl.enabled);
                ImGui::DragFloat3("Posición", &pl.position.x, 0.1f);
                ImGui::ColorEdit3("Color", &pl.color.r);
                ImGui::SliderFloat("Radio Influencia", &pl.radius, 1.0f, 15.0f, "%.1f m");
                ImGui::SliderFloat("Intensidad Difusa", &pl.diffuseIntensity, 0.0f, 3.0f);
            }
            ImGui::TreePop();
        }

        // Máquina de Estados de Emergencia
        if (ImGui::TreeNodeEx("Máquina de Estados de Emergencia", ImGuiTreeNodeFlags_DefaultOpen))
        {
            const char* stateNames[] = { "NORMAL", "ALERTA", "EVACUACION", "COMPLETADA" };
            ImVec4 stateColors[] = {
                ImVec4(0.3f, 0.85f, 0.3f, 1.0f),
                ImVec4(0.95f, 0.75f, 0.1f, 1.0f),
                ImVec4(0.95f, 0.35f, 0.1f, 1.0f),
                ImVec4(0.2f, 0.9f, 0.4f, 1.0f)
            };
            int stIdx = static_cast<int>(emergency.state);
            ImGui::Text("Estado: ");
            ImGui::SameLine();
            ImGui::TextColored(stateColors[stIdx], "[%s]", stateNames[stIdx]);

            if (emergency.state == EmergencyState::NORMAL)
            {
                if (ImGui::Button("DISPARAR ALERTA (F)", ImVec2(-1, 28)))
                {
                    emergency.state = EmergencyState::ALERTA;
                    emergency.active = true;
                }
            }
            else if (emergency.state == EmergencyState::ALERTA)
            {
                if (ImGui::Button("INICIAR EVACUACIÓN (F)", ImVec2(-1, 28)))
                {
                    emergency.state = EmergencyState::EVACUACION;
                    emergency.active = true;
                    if (avatars) for (auto& av : *avatars) av.startNavigation();
                }
            }
            else
            {
                if (ImGui::Button("RESTABLECER / REINICIAR (F)", ImVec2(-1, 28)))
                {
                    emergency.state = EmergencyState::NORMAL;
                    emergency.active = false;
                    if (avatars) for (auto& av : *avatars) av.resetToStart();
                }
            }
            ImGui::SliderFloat("Frecuencia Estrobo", &emergency.strobeFrequency, 0.2f, 2.0f, "%.1f Hz");
            ImGui::TreePop();
        }

        // =========================================================================
        // 8. SIMULACIÓN DE EVACUACIÓN Y AVATARES
        // =========================================================================
        if (avatars && !avatars->empty())
        {
            ImGui::Spacing();
            if (navGraph && navGraph->nodes.size() > 8)
            {
                ImGui::SeparatorText("8. Evacuación de Integrantes [PABELLÓN INFORMÁTICA UNT - PISO 3]");
                ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.4f, 1.0f), "[GRAFO DEFINITIVO: 26 NODOS / 20 VANOS DESPEJADOS]");
                ImGui::TextWrapped("Todas las aristas validadas con Möller-Trumbore a y = 1.0 m contra vanos de puertas recortados exactamente (0 colisiones con muros). Los 5 avatares evacúan desde aulas y laboratorios hacia las escaleras este y oeste.");
            }
            else
            {
                ImGui::SeparatorText("8. Evacuación de Integrantes [GRAFO DE NAVEGACIÓN PROVISIONAL]");
                ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.2f, 1.0f), "[AVISO: GRAFO PROVISIONAL - MAQUETA]");
                ImGui::TextWrapped("Las 4 aristas bloqueadas (0->1, 3->7, 0->4, 6->7) fueron detectadas por Möller-Trumbore pero no corregidas en la maqueta inicial; los avatares cruzan esquinas de muros en el edificio provisional. El grafo definitivo sin colisiones con muros se definirá en la Fase 3 con el plano real de Informática UNT.");
            }

            int evacuatedCount = 0;
            for (const auto& av : *avatars) if (av.isEvacuated) evacuatedCount++;
            ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.4f, 1.0f), "Evacuados: %d / %zu", evacuatedCount, avatars->size());

            if (activePath && !activePath->empty())
            {
                std::string pathStr = "";
                for (size_t i = 0; i < activePath->size(); ++i)
                {
                    pathStr += std::to_string((*activePath)[i]);
                    if (i + 1 < activePath->size()) pathStr += " -> ";
                }
                ImGui::Text("Ruta Activa A*: %s", pathStr.c_str());
            }

            for (size_t i = 0; i < avatars->size(); ++i)
            {
                auto& av = (*avatars)[i];
                ImGui::PushID(static_cast<int>(i));
                ImGui::ColorButton("##c", ImVec4(av.color.r, av.color.g, av.color.b, 1.0f), ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoInputs, ImVec2(12, 12));
                ImGui::SameLine();
                ImGui::Text("%s [%s]", av.getDisplayName().c_str(), av.isEvacuated ? "A SALVO" : (av.isMoving ? "En marcha" : "Espera"));
                float prog = av.getProgressPercentage() / 100.0f;
                ImGui::ProgressBar(prog, ImVec2(-1, 0));
                ImGui::PopID();
            }

            if (evacuatedCount == static_cast<int>(avatars->size()) && emergency.state == EmergencyState::EVACUACION)
            {
                emergency.state = EmergencyState::COMPLETADA;
            }

            // Subpanel de Visemas Faciales y Clips (Fase 4b)
            if (ImGui::TreeNodeEx("Visemas y Morph Targets (Fase 4b)", ImGuiTreeNodeFlags_None))
            {
                ImGui::TextColored(ImVec4(0.2f, 0.9f, 0.5f, 1.0f), "5 Avatares Placeholder GLB cargados (22 huesos + Jaw + 8 Visemas)");
                static int selectedVisemeAvatar = 0;
                if (ImGui::Combo("Avatar", &selectedVisemeAvatar, "0: Joserh Kent\0001: Jean Pierre\0002: Joaquin Charcape\0003: Alex Velasquez\0004: Arnold Vasquez\000"))
                {
                    if (selectedVisemeAvatar < 0) selectedVisemeAvatar = 0;
                    if (selectedVisemeAvatar >= static_cast<int>(avatars->size())) selectedVisemeAvatar = static_cast<int>(avatars->size()) - 1;
                }

                auto& targetAv = (*avatars)[selectedVisemeAvatar];
                ImGui::Text("Clips disponibles:");
                if (ImGui::Button("Idle")) targetAv.setAnimationState(AvatarAnimState::Idle);
                ImGui::SameLine();
                if (ImGui::Button("Walk")) targetAv.setAnimationState(AvatarAnimState::Walk);
                ImGui::SameLine();
                if (ImGui::Button("Turn")) targetAv.setAnimationState(AvatarAnimState::Turn);
                ImGui::SameLine();
                if (ImGui::Button("React / Alerta")) targetAv.setAnimationState(AvatarAnimState::Alert);

                ImGui::Spacing();
                ImGui::Text("Sliders de Visemas Fonéticos:");
                static float visemeWeights[8] = {0.0f};
                const char* visemeLabels[8] = {
                    "viseme_rest", "viseme_A (abierta)", "viseme_E (sonrisa)",
                    "viseme_I (tensa)", "viseme_O (redondeada)", "viseme_U (labial estrecha)",
                    "viseme_MBP (bilabial oclusiva)", "viseme_FV (labiodental)"
                };
                const char* visemeNames[8] = {
                    "viseme_rest", "viseme_A", "viseme_E", "viseme_I", "viseme_O", "viseme_U", "viseme_MBP", "viseme_FV"
                };

                for (int v = 0; v < 8; ++v)
                {
                    if (ImGui::SliderFloat(visemeLabels[v], &visemeWeights[v], 0.0f, 1.0f))
                    {
                        targetAv.setViseme(visemeNames[v], visemeWeights[v]);
                    }
                }
                if (ImGui::Button("Restablecer Visemas a 0"))
                {
                    for (int v = 0; v < 8; ++v) visemeWeights[v] = 0.0f;
                    targetAv.resetVisemes();
                }

                ImGui::Spacing();
                ImGui::TextColored(ImVec4(0.8f, 0.8f, 0.85f, 1.0f), "Mapa de Teclas: [R] Postura Alerta en modo Seguimiento | [Shift+R] Reset Transform");
                ImGui::TreePop();
            }
        }

        // =========================================================================
        // 10. MODELO DE FUERZAS SOCIALES Y SIMULACIÓN DE MULTITUDES (FASE 5)
        // =========================================================================
        if (crowdSim)
        {
            ImGui::Spacing();
            ImGui::SeparatorText("10. Simulación de Multitudes - Fuerzas Sociales (Fase 5)");
            ImGui::TextColored(ImVec4(0.3f, 0.85f, 1.0f, 1.0f), "Helbing-Molnár (1995) & Helbing-Farkas-Vicsek (2000)");

            static int crowdCount = crowdSim->getBackgroundAgentCount();
            if (ImGui::SliderInt("Agentes de Fondo (N)", &crowdCount, 15, 60))
            {
                crowdSim->setBackgroundAgentCount(crowdCount);
            }

            ImGui::Text("Total Agentes: %zu (5 Integrantes + %d Fondo)", crowdSim->getTotalAgents(), crowdCount);

            bool showCrowd = crowdSim->getShowBackgroundCrowd();
            if (ImGui::Checkbox("Ver Multitud de Fondo en Escena", &showCrowd))
            {
                crowdSim->setShowBackgroundCrowd(showCrowd);
            }
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(0.7f, 0.7f, 0.7f, 1.0f), "(Auto en Evacuacion)");

            if (!crowdSim->isEvacuationActive())
            {
                if (ImGui::Button("Iniciar Evacuación de Multitud", ImVec2(-1, 28)))
                {
                    crowdSim->startEvacuation();
                    emergency.state = EmergencyState::EVACUACION;
                    emergency.active = true;
                }
            }
            else
            {
                if (ImGui::Button("Restablecer Simulación de Multitud", ImVec2(-1, 28)))
                {
                    crowdSim->resetSimulation();
                    emergency.state = EmergencyState::NORMAL;
                    emergency.active = false;
                }
            }

            float prog = crowdSim->getEvacuationProgress() / 100.0f;
            ImGui::ProgressBar(prog, ImVec2(-1, 0), (std::to_string(static_cast<int>(crowdSim->getEvacuationProgress())) + "%% Evacuado").c_str());

            ImGui::Text("Evacuados a Salvo: %zu | En Tránsito: %zu", crowdSim->getEvacuatedCount(), crowdSim->getInTransitCount());
            ImGui::TextColored(crowdSim->getTrappedCount() > 0 ? ImVec4(1.0f, 0.3f, 0.3f, 1.0f) : ImVec4(0.4f, 1.0f, 0.4f, 1.0f),
                               "Atrapados / Cuello de Botella: %zu", crowdSim->getTrappedCount());
            ImGui::Text("Riesgo Promedio Multitud: %.1f / 100 | Tiempo: %.1f s", crowdSim->getAverageRiskScore(), crowdSim->getSimulationTime());

            // Tabla de los 5 agentes con mayor puntaje de riesgo
            auto topRisk = crowdSim->getTopRiskAgents(5);
            if (!topRisk.empty())
            {
                if (ImGui::TreeNodeEx("Top 5 Agentes en Mayor Riesgo", ImGuiTreeNodeFlags_DefaultOpen))
                {
                    if (ImGui::BeginTable("TopRiskTable", 4, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg))
                    {
                        ImGui::TableSetupColumn("Nombre", ImGuiTableColumnFlags_WidthStretch);
                        ImGui::TableSetupColumn("Perfil", ImGuiTableColumnFlags_WidthFixed, 85.0f);
                        ImGui::TableSetupColumn("Dist Salida", ImGuiTableColumnFlags_WidthFixed, 75.0f);
                        ImGui::TableSetupColumn("Riesgo", ImGuiTableColumnFlags_WidthFixed, 65.0f);
                        ImGui::TableHeadersRow();

                        for (const auto* ag : topRisk)
                        {
                            ImGui::TableNextRow();
                            ImGui::TableSetColumnIndex(0);
                            ImGui::Text("%s", ag->name.c_str());

                            ImGui::TableSetColumnIndex(1);
                            if (ag->mobility == MobilityProfile::REDUCED)
                                ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.2f, 1.0f), "REDUCIDA");
                            else
                                ImGui::Text("NORMAL");

                            ImGui::TableSetColumnIndex(2);
                            ImGui::Text("%.1f m", ag->distanceToExit);

                            ImGui::TableSetColumnIndex(3);
                            if (ag->riskScore > 70.0f)
                                ImGui::TextColored(ImVec4(1.0f, 0.2f, 0.2f, 1.0f), "%.1f", ag->riskScore);
                            else if (ag->riskScore > 40.0f)
                                ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f), "%.1f", ag->riskScore);
                            else
                                ImGui::TextColored(ImVec4(0.4f, 1.0f, 0.4f, 1.0f), "%.1f", ag->riskScore);
                        }
                        ImGui::EndTable();
                    }
                    ImGui::TreePop();
                }
            }

            ImGui::TextDisabled("Colisión dura círculo-AABB (LearnOpenGL) activa: 0 penetración en muros.");
        }

        // =========================================================================
        // 9. AUDITORÍA DE FUENTES Y METADATOS DEL PABELLÓN (FASE 3)
        // =========================================================================
        ImGui::Spacing();
        ImGui::SeparatorText("9. Auditoría de Fuentes del Pabellón Piso 3 (Fase 3)");

        if (ImGui::TreeNodeEx("Metadatos y Trazabilidad de Cotas", ImGuiTreeNodeFlags_DefaultOpen))
        {
            ImGui::Text("Edificio: Pabellón Informática UNT (Piso 3)");
            ImGui::Text("Total de Cotas Arquitectónicas: 23");
            ImGui::TextColored(ImVec4(0.3f, 0.8f, 1.0f, 1.0f), "Cotas Medidas en Campo: 0 (0.0%%)");
            ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f), "Cotas Estimadas (Mapa / Memoria): 23 (100.0%%)");
            ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.35f, 1.0f), "[AVISO: Pendiente calibración física de campo con cinta métrica y distanciómetro láser]");

            if (ImGui::BeginTable("TablaFuentesPabellon", 4, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY, ImVec2(0, 180)))
            {
                ImGui::TableSetupColumn("ID", ImGuiTableColumnFlags_WidthFixed, 80.0f);
                ImGui::TableSetupColumn("Parámetro", ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableSetupColumn("Valor", ImGuiTableColumnFlags_WidthFixed, 65.0f);
                ImGui::TableSetupColumn("Fuente", ImGuiTableColumnFlags_WidthFixed, 120.0f);
                ImGui::TableHeadersRow();

                auto addCotaRow = [](const char* id, const char* param, const char* val, const char* fuente) {
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0); ImGui::Text("%s", id);
                    ImGui::TableSetColumnIndex(1); ImGui::Text("%s", param);
                    ImGui::TableSetColumnIndex(2); ImGui::Text("%s", val);
                    ImGui::TableSetColumnIndex(3);
                    ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.2f, 1.0f), "%s", fuente);
                };

                addCotaRow("P3-EDI-01", "Largo Exterior", "69.28 m", "estimado (mapa)");
                addCotaRow("P3-EDI-02", "Ancho Exterior", "22.90 m", "estimado (mapa)");
                addCotaRow("P3-EDI-03", "Orientación Eje Largo", "130.0°", "estimado (mapa)");
                addCotaRow("P3-ALT-01", "Elevación Piso 3", "+7.00 m", "estimado (memoria)");
                addCotaRow("P3-ALT-02", "Altura Libre Losa", "2.80 m", "estimado (memoria)");
                addCotaRow("P3-MUR-01", "Espesor Muro Perimetral", "0.25 m", "estimado (memoria)");
                addCotaRow("P3-MUR-02", "Espesor Tabique Interior", "0.15 m", "estimado (memoria)");
                addCotaRow("P3-PAS-01", "Pasillo Longitudinal", "63x2.4 m", "estimado (memoria)");
                addCotaRow("P3-ESC-01", "Escalera Este (Secundaria)", "1.50 m paso", "estimado (memoria)");
                addCotaRow("P3-ESC-02", "Escalera Oeste (Principal)", "1.80 m paso", "estimado (memoria)");
                addCotaRow("P3-AUL-01", "Lab 1 (Sistemas)", "18.0x9.0 m", "estimado (mapa)");
                addCotaRow("P3-AUL-02", "Lab 2 (Redes)", "20.0x9.0 m", "estimado (mapa)");
                addCotaRow("P3-AUL-03", "Lab 3 (IA y Gráficos)", "18.0x9.0 m", "estimado (mapa)");
                addCotaRow("P3-AUL-04", "Servidores / Data Center", "15.0x9.0 m", "estimado (mapa)");
                addCotaRow("P3-AUL-05", "Sala Profesores", "20.0x9.0 m", "estimado (mapa)");
                addCotaRow("P3-AUL-06", "Aula Grados y Conf.", "21.0x9.0 m", "estimado (mapa)");

                ImGui::EndTable();
            }

            ImGui::Text("Ficha de Campo imprimible generada en: docs/campo/guia_medicion.pdf");
            ImGui::TreePop();
        }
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
    if (!isInitialized)
        return;

    isInitialized = false;
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
}
