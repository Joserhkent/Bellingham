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
                       NavMesh* nav,
                       std::vector<Avatar>* avatars,
                       InspectorSim* simCtx,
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
    ImGui::SetNextWindowPos(ImVec2(16, 60), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(540, 640), ImGuiCond_FirstUseEver);

    if (ImGui::Begin("Inspector grafico  [F2]", nullptr, ImGuiWindowFlags_None))
    {
        // =========================================================================
        // 1. SISTEMA DE CÁMARAS Y NAVEGACIÓN (FASE 2.b)
        // =========================================================================
        ImGui::SeparatorText("1. Sistema de Cámaras y Navegación");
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

        // Si la cámara está en modo seguimiento, selector del integrante a seguir
        if (camera.mode == CameraMode::SEGUIMIENTO && avatars && !avatars->empty())
        {
            int followIdx = std::clamp(camera.followAvatarIndex, 0, static_cast<int>(avatars->size()) - 1);
            if (ImGui::BeginCombo("Integrante seguido", (*avatars)[followIdx].name.c_str()))
            {
                for (int i = 0; i < static_cast<int>(avatars->size()); ++i)
                {
                    if (ImGui::Selectable((*avatars)[i].name.c_str(), followIdx == i))
                    {
                        camera.followAvatarIndex = i;
                        camera.currentFollowDistance = camera.desiredFollowDistance = 3.5f;
                    }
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
        ImGui::SeparatorText("2. Visualizaciones y Viewports");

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
            ImGui::SeparatorText("3. Gizmos Propios 3D de Transformación");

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
        ImGui::SeparatorText("4. Shaders: Normal Mapping y Rugosidad");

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
            // Triángulo exacto impactado: la entidad cuyo último impacto coincide con el punto reportado
            for (const Entity* e : entities)
            {
                if (!e || !e->lastHit.valid) continue;
                const auto& h = e->lastHit;
                const glm::vec3 p = h.barycentric.x * h.worldVertices[0] + h.barycentric.y * h.worldVertices[1] + h.barycentric.z * h.worldVertices[2];
                if (glm::distance(p, lastHitPoint) > 0.05f) continue;
                ImGui::Text("Entidad: %s | malla %d | triangulo #%d", e->name.c_str(), h.mesh, h.triangle);
                ImGui::Text("Baricentricas (w0, w1, w2): (%.3f, %.3f, %.3f)", h.barycentric.x, h.barycentric.y, h.barycentric.z);
                for (int k = 0; k < 3; ++k)
                    ImGui::Text("  v%d = (%.2f, %.2f, %.2f)", k, h.worldVertices[k].x, h.worldVertices[k].y, h.worldVertices[k].z);
                ImGui::Text("Normal de cara: (%.3f, %.3f, %.3f)", h.worldNormal.x, h.worldNormal.y, h.worldNormal.z);
                ImGui::TextDisabled("Verificacion: w0*v0 + w1*v1 + w2*v2 = (%.2f, %.2f, %.2f)", p.x, p.y, p.z);
                if (nav) ImGui::TextDisabled("Ubicacion: %s", nav->describeLocation(lastHitPoint).c_str());
                break;
            }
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
                if (selected->model && ImGui::TreeNodeEx("Aceleración Espacial BVH", ImGuiTreeNodeFlags_DefaultOpen))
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
        ImGui::SeparatorText("6. Inspector de Vértices y Pipeline Gráfico");

        glm::mat4 activeModel = glm::mat4(1.0f);
        Entity* selectedEntity = nullptr;
        if (selectedEntityIndex >= 0 && selectedEntityIndex < static_cast<int>(entities.size()))
        {
            selectedEntity = entities[selectedEntityIndex];
            activeModel = selectedEntity->getWorldMatrix();   // incluye la jerarquía (grafo de escena)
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
        ImGui::SeparatorText("7. Iluminación, Sombras y Emergencia");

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

        if (simCtx && ImGui::TreeNode("Salida de color (AgX / gamma)"))
        {
            ImGui::RadioButton("AgX (igual que Blender)", &simCtx->toneMap, 1);
            ImGui::SameLine();
            ImGui::RadioButton("Gamma 2.2", &simCtx->toneMap, 0);
            ImGui::SliderFloat("Exposicion (EV)", &simCtx->exposureEV, -2.0f, 3.0f, "%+.1f");
            ImGui::TextWrapped("Texturas sRGB se linealizan; colores de material (glTF baseColorFactor) ya son lineales. "
                               "La luz se calcula en lineal y AgX la lleva a la pantalla como el visor de Blender.");
            ImGui::TreePop();
        }

        if (ImGui::TreeNode("Linterna (luz focal)"))
        {
            ImGui::Checkbox("Encendida", &spotLight.enabled);
            ImGui::SliderFloat("Cono interior (grados)", &spotLight.cutOff, 5.0f, 40.0f, "%.1f");
            ImGui::SliderFloat("Cono exterior (grados)", &spotLight.outerCutOff, spotLight.cutOff + 0.5f, 60.0f, "%.1f");
            ImGui::SliderFloat("Intensidad", &spotLight.diffuseIntensity, 0.0f, 8.0f, "%.1f");
            ImGui::TextDisabled("El shader aplica cos(radians(angulo)): los angulos se pasan en grados.");
            ImGui::TreePop();
        }
        ImGui::SliderFloat("Frecuencia estrobo de alarma", &emergency.strobeFrequency, 0.2f, 2.0f, "%.1f Hz");
        ImGui::TextDisabled("La alarma y el apagon se controlan desde la seccion 8 (escenarios) o por voz.");

        // =========================================================================
        // 8. ESCENARIOS, MULTITUD Y MÉTRICAS (SECCIÓN 8 DEL ENUNCIADO)
        // =========================================================================
        if (crowdSim && simCtx)
        {
            ImGui::Spacing();
            ImGui::SeparatorText("8. Escenarios de emergencia y multitud (fuerzas sociales + A*)");
            auto& p = simCtx->edit;
            int type = static_cast<int>(p.type);
            const char* types[] = { "Normal (sin emergencia)", "Incendio con perdida de visibilidad", "Sismo con rutas bloqueadas",
                                    "Congestion con obstaculos dinamicos" };
            if (ImGui::Combo("Escenario", &type, types, IM_ARRAYSIZE(types)))
            {
                const uint32_t seed = p.seed;
                p = ScenarioParams::defaults(static_cast<ScenarioType>(type));
                p.seed = seed;
            }
            int seed = static_cast<int>(p.seed);
            if (ImGui::InputInt("Semilla", &seed)) p.seed = static_cast<uint32_t>(std::max(0, seed));
            ImGui::SliderInt("Agentes de fondo", &p.agentCount, 0, 300);
            ImGui::SliderFloat("Fraccion movilidad reducida", &p.reducedMobilityFraction, 0.0f, 0.3f, "%.2f");
            ImGui::SliderFloat("Velocidad media (m/s)", &p.speedMean, 0.8f, 1.6f, "%.2f");
            ImGui::SliderFloat("Tiempo de reaccion medio (s)", &p.preMovementMean, 0.0f, 60.0f, "%.1f");
            ImGui::Checkbox("Alarma al cargar", &p.startAlarmImmediately);
            if (p.type == ScenarioType::Fire && ImGui::TreeNodeEx("Incendio", ImGuiTreeNodeFlags_DefaultOpen))
            {
                if (nav && ImGui::BeginCombo("Ambiente de origen", p.fireRoom.c_str()))
                {
                    for (const auto& r : nav->rooms())
                        if (ImGui::Selectable((r.id + "  " + r.name).c_str(), r.id == p.fireRoom)) p.fireRoom = r.id;
                    ImGui::EndCombo();
                }
                ImGui::SliderFloat("Crecimiento del fuego (m/s)", &p.fireSpreadRate, 0.0f, 0.2f, "%.3f");
                ImGui::SliderFloat("Radio maximo del fuego (m)", &p.fireMaxRadius, 1.0f, 12.0f, "%.1f");
                ImGui::SliderFloat("Frente de humo (m/s)", &p.smokeSpreadRate, 0.05f, 1.5f, "%.2f");
                ImGui::SliderFloat("Radio maximo del humo (m)", &p.smokeMaxRadius, 5.0f, 80.0f, "%.0f");
                ImGui::SliderFloat("Invasion vertical (1/s)", &p.smokeVerticalSpread, 0.0f, 0.1f, "%.3f");
                ImGui::SliderFloat("Factor de velocidad en humo", &p.smokeSpeedFactor, 0.2f, 1.0f, "%.2f");
                ImGui::SliderFloat("Dosis de incapacitacion", &p.incapacitationDose, 20.0f, 400.0f, "%.0f");
                ImGui::TreePop();
            }
            if (p.type == ScenarioType::Earthquake && ImGui::TreeNodeEx("Sismo", ImGuiTreeNodeFlags_DefaultOpen))
            {
                ImGui::SliderFloat("Duracion de la sacudida (s)", &p.shakeDuration, 0.0f, 60.0f, "%.0f");
                ImGui::SliderFloat("Amplitud de camara (m)", &p.shakeAmplitude, 0.0f, 0.3f, "%.2f");
                ImGui::Combo("Escalera bloqueada", &p.blockedStair, "Principal\0Posterior\0Aleatoria\0");
                ImGui::SliderInt("Focos de escombros", &p.debrisCount, 0, 20);
                ImGui::SliderFloat("Radio de escombros (m)", &p.debrisRadius, 0.5f, 3.0f, "%.1f");
                ImGui::Checkbox("Corte de energia", &p.powerOutage);
                ImGui::TreePop();
            }
            if (p.type == ScenarioType::Congestion && ImGui::TreeNodeEx("Congestion", ImGuiTreeNodeFlags_DefaultOpen))
            {
                ImGui::SliderInt("Obstaculos moviles", &p.dynamicObstacleCount, 0, 12);
                ImGui::SliderFloat("Velocidad obstaculos (m/s)", &p.obstacleSpeed, 0.1f, 1.5f, "%.2f");
                ImGui::SliderFloat("Peso de densidad en A*", &p.densityCostWeight, 0.0f, 2.0f, "%.2f");
                if (nav && ImGui::BeginCombo("Salida cerrada", p.closedExit.empty() ? "(ninguna)" : p.closedExit.c_str()))
                {
                    if (ImGui::Selectable("(ninguna)", p.closedExit.empty())) p.closedExit.clear();
                    for (const auto& e : nav->exits())
                        if (ImGui::Selectable(e.name.c_str(), e.id == p.closedExit)) p.closedExit = e.id;
                    ImGui::EndCombo();
                }
                ImGui::TreePop();
            }
            float hz = 1.0f / std::max(p.fixedDt, 1e-3f);
            if (ImGui::SliderFloat("Paso fijo de simulacion (Hz)", &hz, 20.0f, 200.0f, "%.0f")) p.fixedDt = 1.0f / hz;
            ImGui::SliderFloat("Tiempo maximo (s)", &p.maxSimTime, 60.0f, 1800.0f, "%.0f");

            if (ImGui::Button("Cargar escenario", ImVec2(150, 0))) simCtx->requestLoad = true;
            ImGui::SameLine();
            ImGui::BeginDisabled(crowdSim->alarmActive());
            if (ImGui::Button("Disparar alarma", ImVec2(130, 0))) simCtx->requestAlarm = true;
            ImGui::EndDisabled();
            ImGui::SameLine();
            if (ImGui::Button("Exportar metricas")) simCtx->requestExport = true;
            if (ImGui::Button("Guardar parametros")) p.save("results/escenario_" + std::string(scenarioId(p.type)) + ".json");
            ImGui::SameLine();
            if (ImGui::Button("Leer parametros")) ScenarioParams::load("results/escenario_" + std::string(scenarioId(p.type)) + ".json", p);
            if (!simCtx->exportStatus.empty()) ImGui::TextDisabled("%s", simCtx->exportStatus.c_str());

            bool paused = crowdSim->paused();
            if (ImGui::Checkbox("Pausa", &paused)) crowdSim->setPaused(paused);
            ImGui::SameLine();
            ImGui::SetNextItemWidth(160);
            ImGui::SliderFloat("Escala de tiempo", &crowdSim->timeScale, 0.1f, 8.0f, "%.1fx");

            const auto st = crowdSim->stats();
            const float t = crowdSim->alarmActive() ? crowdSim->simTime() - crowdSim->alarmTime() : 0.0f;
            ImGui::Text("Escenario activo: %s | t_sim %.1f s | desde alarma %.1f s", scenarioLabel(crowdSim->params().type),
                        crowdSim->simTime(), t);
            const float prog = st.total ? static_cast<float>(st.evacuated) / static_cast<float>(st.total) : 0.0f;
            ImGui::ProgressBar(prog, ImVec2(-1, 0), (std::to_string(st.evacuated) + " / " + std::to_string(st.total) + " evacuados").c_str());
            ImGui::Text("Reaccionando %d | Evacuando %d | Esperando ruta %d | Incapacitados %d", st.warned, st.evacuating, st.waiting,
                        st.incapacitated);
            ImGui::Text("Velocidad media %.2f m/s | Densidad max %.0f p/m2 | Celdas congestionadas %d", st.meanSpeed, st.maxDensity,
                        st.congestedCells);
            ImGui::Text("Contactos agente-agente %d | agente-muro %d | Replanificaciones %d", st.agentContacts, st.wallContacts, st.replans);
            if (nav)
                ImGui::TextDisabled("Malla: %zu celdas, %zu aristas, %zu ambientes, %zu salidas | escalera principal %s, posterior %s",
                                    nav->nodeCount(), nav->edgeCount(), nav->rooms().size(), nav->exits().size(),
                                    nav->isStairBlocked(0) ? "BLOQUEADA" : "libre", nav->isStairBlocked(1) ? "BLOQUEADA" : "libre");

            // Integrantes: estado de la máquina de estados y ruta
            if (ImGui::BeginTable("Integrantes", 4, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg))
            {
                ImGui::TableSetupColumn("Integrante");
                ImGui::TableSetupColumn("Estado", ImGuiTableColumnFlags_WidthFixed, 80);
                ImGui::TableSetupColumn("Ubicacion");
                ImGui::TableSetupColumn("Ruta", ImGuiTableColumnFlags_WidthFixed, 90);
                ImGui::TableHeadersRow();
                for (const auto& a : crowdSim->agents())
                {
                    if (!a.isTeamMember) continue;
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0);
                    ImGui::ColorButton("##c", ImVec4(a.color.r, a.color.g, a.color.b, 1), ImGuiColorEditFlags_NoTooltip, ImVec2(10, 10));
                    ImGui::SameLine();
                    ImGui::TextUnformatted(a.name.c_str());
                    ImGui::TableSetColumnIndex(1); ImGui::TextUnformatted(agentStateName(a.state));
                    ImGui::TableSetColumnIndex(2); ImGui::TextUnformatted(nav ? nav->describeLocation(a.position).c_str() : "");
                    ImGui::TableSetColumnIndex(3);
                    if (a.path.found()) ImGui::Text("%.0f m, %zu wp", a.path.length, a.path.waypoints.size() - std::min(a.waypoint, a.path.waypoints.size()));
                    else ImGui::TextDisabled("-");
                }
                ImGui::EndTable();
            }

            // Agentes de mayor riesgo (dosis de humo acumulada)
            std::vector<const CrowdAgent*> risk;
            for (const auto& a : crowdSim->agents()) if (a.isActive() && a.riskScore > 1.0f) risk.push_back(&a);
            std::sort(risk.begin(), risk.end(), [](const CrowdAgent* x, const CrowdAgent* y) { return x->riskScore > y->riskScore; });
            if (!risk.empty() && ImGui::TreeNode("Agentes en mayor riesgo"))
            {
                for (size_t i = 0; i < std::min<size_t>(5, risk.size()); ++i)
                    ImGui::Text("%s (%s): riesgo %.0f, dosis %.1f, %s", risk[i]->name.c_str(),
                                risk[i]->mobility == MobilityProfile::REDUCED ? "movilidad reducida" : "normal", risk[i]->riskScore,
                                risk[i]->smokeExposure, agentStateName(risk[i]->state));
                ImGui::TreePop();
            }

            if (ImGui::TreeNode("Parametros del modelo de fuerzas sociales"))
            {
                ImGui::SliderFloat("tau (s)", &crowdSim->sfm.tau, 0.2f, 1.0f, "%.2f");
                ImGui::SliderFloat("A social (N)", &crowdSim->sfm.A, 200.0f, 4000.0f, "%.0f");
                ImGui::SliderFloat("B social (m)", &crowdSim->sfm.B, 0.02f, 0.5f, "%.2f");
                ImGui::SliderFloat("lambda (anisotropia)", &crowdSim->sfm.lambda, 0.0f, 1.0f, "%.2f");
                ImGui::TextDisabled("Helbing, Farkas y Vicsek (2000); paso fijo %.0f Hz con acumulador", 1.0f / crowdSim->params().fixedDt);
                ImGui::TreePop();
            }
        }

        // Visemas y clips (prueba manual de los morph targets del modelo de cada integrante)
        if (avatars && !avatars->empty() && ImGui::TreeNode("Visemas y clips de animacion"))
        {
            static int sel = 0;
            sel = std::clamp(sel, 0, static_cast<int>(avatars->size()) - 1);
            if (ImGui::BeginCombo("Integrante", (*avatars)[sel].name.c_str()))
            {
                for (int i = 0; i < static_cast<int>(avatars->size()); ++i)
                    if (ImGui::Selectable((*avatars)[i].name.c_str(), sel == i)) sel = i;
                ImGui::EndCombo();
            }
            auto& av = (*avatars)[sel];
            if (ImGui::Button("Idle")) av.setAnimationState(AvatarAnimState::Idle);
            ImGui::SameLine();
            if (ImGui::Button("Walk")) av.setAnimationState(AvatarAnimState::Walk);
            ImGui::SameLine();
            if (ImGui::Button("Turn")) av.setAnimationState(AvatarAnimState::Turn);
            ImGui::SameLine();
            if (ImGui::Button("Alerta")) av.setAnimationState(AvatarAnimState::Alert);
            static float w[7] = {};
            const char* names[7] = { "viseme_A", "viseme_E", "viseme_I", "viseme_O", "viseme_U", "viseme_MBP", "viseme_FV" };
            for (int v = 0; v < 7; ++v)
                if (ImGui::SliderFloat(names[v], &w[v], 0.0f, 1.0f)) av.setViseme(names[v], w[v]);
            if (ImGui::Button("Visemas a 0")) { for (float& x : w) x = 0.0f; av.resetVisemes(); }
            ImGui::TextDisabled("Durante el habla los pesos los fija la consola de voz (pista de fonemas).");
            ImGui::TreePop();
        }

        // =========================================================================
        // 9. PROCEDENCIA DEL MODELO
        // =========================================================================
        ImGui::Spacing();
        ImGui::SeparatorText("9. Procedencia del modelo del edificio");
        ImGui::TextWrapped("Geometria, ambientes, puertas, asientos, colisionadores y malla de navegacion exportados desde el "
                           "modelo de Blender del equipo (tools/blender/Facultad_UNT). La aplicacion solo los lee.");
        if (nav)
            ImGui::BulletText("navigation_graph.json: %zu celdas de %.2f m, %zu aristas", nav->nodeCount(), nav->cellSize(), nav->edgeCount());
        ImGui::BulletText("Validacion de rutas contra route_tests.json: ver tests/test_navmesh.cpp");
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
