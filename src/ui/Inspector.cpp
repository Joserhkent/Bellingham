#include "Inspector.h"
#include "../core/CubeMesh.h"
#include "../core/MathPipeline.h"

#include <imgui.h>
#include <backends/imgui_impl_glfw.h>
#include <backends/imgui_impl_opengl3.h>
#include <iomanip>
#include <sstream>

Inspector::Inspector()
    : isInitialized(false),
      selectedVertexIndex(6),
      customVertex(0.5f, 0.5f, 0.5f),
      useCustomVertex(false)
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
                       bool* showNavGraph)
{
    (void)cursorCaptured;
    ImGui::SetNextWindowPos(ImVec2(10, 10), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(520, 750), ImGuiCond_FirstUseEver);

    if (ImGui::Begin("Inspector Gráfico - Gemelo Digital", nullptr, ImGuiWindowFlags_None))
    {
        // 1. Estado y Modo de Navegación
        ImGui::SeparatorText("Sistema de Navegación 3D (Etapa 6)");
        ImGui::TextColored(ImVec4(0.2f, 0.9f, 1.0f, 1.0f), "Modo Actual: [%s]", navModeStr ? navModeStr : "Idle");
        ImGui::TextDisabled("Clic Izq: Seleccionar | Arrastrar Izq: Orbitar | Mantener Der: Mirar | Central: Pan | Rueda: Zoom");
        ImGui::SliderFloat("Sensibilidad Ratón (°/px)", &camera.MouseSensitivity, 0.02f, 0.40f, "%.3f");
        if (flySpeedScale)
        {
            ImGui::SliderFloat("Escala Velocidad Vuelo", flySpeedScale, 0.1f, 20.0f, "%.1fx");
        }

        // 2. Información del Ray Casting
        ImGui::Spacing();
        ImGui::SeparatorText("Ray Casting (Selección por Cursor)");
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

        ImGui::Checkbox("Mostrar Cajas Delimitadoras (AABB) en 3D", &showAABB);

        // 3. Gestión y Selección de Objetos en la Escena
        ImGui::Spacing();
        ImGui::SeparatorText("Objetos de la Escena");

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
            if (ImGui::BeginCombo("Seleccionar Objeto", (currentChoice >= 0 && currentChoice < static_cast<int>(entityNames.size())) ? entityNames[currentChoice].c_str() : "Ninguno"))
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
                    if (isSelected)
                        ImGui::SetItemDefaultFocus();
                }
                ImGui::EndCombo();
            }

            // Datos del objeto seleccionado actualmente
            if (selectedEntityIndex >= 0 && selectedEntityIndex < static_cast<int>(entities.size()))
            {
                Entity* selected = entities[selectedEntityIndex];

                ImGui::BulletText("Nombre: %s (ID: %d)", selected->name.c_str(), selected->id);
                ImGui::BulletText("Mallas: %zu | Vértices: %zu | Índices: %zu",
                                  selected->getMeshCount(), selected->getVertexCount(), selected->getIndexCount());

                AABB worldAABB = selected->getWorldAABB();
                glm::vec3 boxSize = worldAABB.getSize();
                ImGui::BulletText("Dimensiones AABB Mundo: (%.2f, %.2f, %.2f) m", boxSize.x, boxSize.y, boxSize.z);
                ImGui::Indent();
                ImGui::TextDisabled("Min: (%.2f, %.2f, %.2f) | Max: (%.2f, %.2f, %.2f)",
                                    worldAABB.min.x, worldAABB.min.y, worldAABB.min.z,
                                    worldAABB.max.x, worldAABB.max.y, worldAABB.max.z);
                ImGui::Unindent();

                // Controles de Transformación de la Entidad Seleccionada
                ImGui::Spacing();
                ImGui::SeparatorText("Transformación del Objeto Seleccionado");
                ImGui::DragFloat3("Posición (X, Y, Z)", &selected->transform.Position.x, 0.1f);
                ImGui::SliderFloat3("Rotación (°)", &selected->transform.Rotation.x, 0.0f, 360.0f);
                ImGui::DragFloat3("Escala (X, Y, Z)", &selected->transform.Scale.x, 0.05f, 0.05f, 20.0f);
                ImGui::ColorEdit3("Tinte de Color", &selected->tintColor.r);

                // Botones rápidos para el objeto seleccionado
                if (autoRotate)
                {
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.75f, 0.25f, 0.20f, 1.0f));
                    if (ImGui::Button("Detener Giro Automático (P)", ImVec2(-1, 28)))
                    {
                        autoRotate = false;
                    }
                    ImGui::PopStyleColor();
                }
                else
                {
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.20f, 0.65f, 0.30f, 1.0f));
                    if (ImGui::Button("Giro Automático de este Objeto (P)", ImVec2(-1, 28)))
                    {
                        autoRotate = true;
                    }
                    ImGui::PopStyleColor();
                }

                if (autoRotate)
                {
                    ImGui::SliderFloat("Velocidad Giro", &autoRotateSpeed, 10.0f, 180.0f, "%.0f °/s");
                }

                if (ImGui::Button("Restablecer Transformación del Objeto"))
                {
                    selected->resetTransform();
                    autoRotate = false;
                }

                // Propiedades de Material del Objeto Seleccionado
                if (ImGui::TreeNode("Propiedades del Material"))
                {
                    ImGui::ColorEdit3("Ambiental", &selected->material.ambient.r);
                    ImGui::ColorEdit3("Difuso", &selected->material.diffuse.r);
                    ImGui::ColorEdit3("Especular", &selected->material.specular.r);
                    ImGui::SliderFloat("Brillo (Shininess)", &selected->material.shininess, 1.0f, 256.0f, "%.1f");
                    ImGui::TreePop();
                }
            }
        }

        // =========================================================================
        // 4. SISTEMA DE ILUMINACIÓN, SOMBRAS Y MATERIALES (ETAPA 5)
        // =========================================================================
        ImGui::Spacing();
        ImGui::SeparatorText("Iluminación y Sombras (Etapa 5)");

        // Selector de Modelo de Iluminación
        int currentModel = (lightingModel == LightingModel::PHONG) ? 0 : 1;
        ImGui::Text("Modelo de Iluminación:");
        if (ImGui::RadioButton("Phong", &currentModel, 0))
        {
            lightingModel = LightingModel::PHONG;
        }
        ImGui::SameLine();
        if (ImGui::RadioButton("Blinn-Phong", &currentModel, 1))
        {
            lightingModel = LightingModel::BLINN_PHONG;
        }

        if (lightingModel == LightingModel::PHONG)
        {
            ImGui::TextColored(ImVec4(0.4f, 0.8f, 1.0f, 1.0f), "Phong: R = reflect(-L, N) | I_spec = (R · V)^shininess");
        }
        else
        {
            ImGui::TextColored(ImVec4(0.4f, 1.0f, 0.6f, 1.0f), "Blinn-Phong: H = (L + V) / ||L + V|| | I_spec = (N · H)^(2*shininess)");
        }

        // Luz Direccional (Sol / Global)
        if (ImGui::TreeNode("Luz Direccional (Sol)"))
        {
            ImGui::Checkbox("Habilitada##Dir", &dirLight.enabled);
            ImGui::SliderFloat3("Dirección", &dirLight.direction.x, -1.0f, 1.0f);
            ImGui::ColorEdit3("Color##Dir", &dirLight.color.r);
            ImGui::SliderFloat("Intensidad Ambiental##Dir", &dirLight.ambientIntensity, 0.0f, 1.0f);
            ImGui::SliderFloat("Intensidad Difusa##Dir", &dirLight.diffuseIntensity, 0.0f, 2.0f);
            ImGui::SliderFloat("Intensidad Especular##Dir", &dirLight.specularIntensity, 0.0f, 2.0f);
            ImGui::TreePop();
        }

        // Luces Puntuales Interiores (Array con atenuación calibrada para 25 m)
        if (ImGui::TreeNode("Luces Puntuales Interiores (Array)"))
        {
            static int currentLightIdx = 0;
            if (currentLightIdx >= static_cast<int>(pointLights.size())) currentLightIdx = 0;

            const char* lightNames[] = {
                "Luz 1 (Sala 1 - Oeste)",
                "Luz 2 (Sala 2 - Servidores)",
                "Luz 3 (Sala 3 - Este)",
                "Luz 4 (Pasillo Sur - Alarma)"
            };
            int count = std::min(static_cast<int>(pointLights.size()), 4);
            ImGui::Combo("Seleccionar Luz", &currentLightIdx, lightNames, count);

            if (currentLightIdx >= 0 && currentLightIdx < static_cast<int>(pointLights.size()))
            {
                auto& pLight = pointLights[currentLightIdx];
                ImGui::Checkbox("Habilitada##Point", &pLight.enabled);
                ImGui::DragFloat3("Posición##Point", &pLight.position.x, 0.1f);
                ImGui::ColorEdit3("Color##Point", &pLight.color.r);
                ImGui::SliderFloat("Radio Influencia (m)##Point", &pLight.radius, 1.0f, 15.0f, "%.1f m");
                ImGui::SliderFloat("Intensidad Difusa##Point", &pLight.diffuseIntensity, 0.0f, 3.0f);
                ImGui::SliderFloat("Intensidad Especular##Point", &pLight.specularIntensity, 0.0f, 3.0f);
                ImGui::Text("Atenuación: 1.0 / (%.2f + %.3fd + %.4fd²) [Alcance ~25 m (1%% a 25 m)]",
                            pLight.constant, pLight.linear, pLight.quadratic);
                ImGui::TextDisabled("Atenuación suave por ventana (cuarto orden) confinada al radio");
            }
            ImGui::TreePop();
        }

        // Luz Focal (Spotlight)
        if (ImGui::TreeNode("Luz Focal (Spotlight / Linterna)"))
        {
            ImGui::Checkbox("Habilitada##Spot", &spotLight.enabled);
            ImGui::DragFloat3("Posición##Spot", &spotLight.position.x, 0.1f);
            ImGui::SliderFloat3("Dirección##Spot", &spotLight.direction.x, -1.0f, 1.0f);
            ImGui::ColorEdit3("Color##Spot", &spotLight.color.r);
            ImGui::SliderFloat("Ángulo Interior (CutOff)", &spotLight.cutOff, 1.0f, 45.0f, "%.1f°");
            ImGui::SliderFloat("Ángulo Exterior (OuterCutOff)", &spotLight.outerCutOff, spotLight.cutOff + 0.1f, 60.0f, "%.1f°");
            ImGui::SliderFloat("Intensidad Difusa##Spot", &spotLight.diffuseIntensity, 0.0f, 3.0f);
            ImGui::TreePop();
        }

        // Sombras Dinámicas (Shadow Mapping)
        if (ImGui::TreeNode("Sombras Dinámicas (Shadow Mapping)"))
        {
            ImGui::Checkbox("Habilitar Sombras", &shadowMap.enabled);
            ImGui::SliderFloat("Sesgo (Shadow Bias)", &shadowMap.bias, 0.0005f, 0.0150f, "%.4f");
            ImGui::Text("Resolución FBO Profundidad: %ux%u", shadowMap.getWidth(), shadowMap.getHeight());
            ImGui::Text("Filtro Suavizado: PCF 3x3 (Percentage Closer Filtering)");
            ImGui::TreePop();
        }

        // Máquina de Estados de Emergencia
        if (ImGui::TreeNodeEx("Máquina de Estados de Emergencia (Gemelo Digital)", ImGuiTreeNodeFlags_DefaultOpen))
        {
            const char* stateNames[] = { "NORMAL", "ALERTA", "EVACUACION", "COMPLETADA" };
            ImVec4 stateColors[] = {
                ImVec4(0.3f, 0.85f, 0.3f, 1.0f),  // Normal (verde)
                ImVec4(0.95f, 0.75f, 0.1f, 1.0f), // Alerta (amarillo/ámbar)
                ImVec4(0.95f, 0.35f, 0.1f, 1.0f), // Evacuación (naranja)
                ImVec4(0.2f, 0.9f, 0.4f, 1.0f)    // Completada (verde esmeralda)
            };
            int stIdx = static_cast<int>(emergency.state);
            ImGui::Text("Estado Actual: ");
            ImGui::SameLine();
            ImGui::TextColored(stateColors[stIdx], "[%s]", stateNames[stIdx]);
            ImGui::TextDisabled("Transición cíclica con tecla [F]: Normal -> Alerta -> Evacuación -> Normal");

            if (emergency.state == EmergencyState::NORMAL)
            {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.85f, 0.65f, 0.15f, 1.0f));
                if (ImGui::Button("DISPARAR ALERTA (F)", ImVec2(-1, 30)))
                {
                    emergency.state = EmergencyState::ALERTA;
                    emergency.active = true;
                }
                ImGui::PopStyleColor();
            }
            else if (emergency.state == EmergencyState::ALERTA)
            {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.95f, 0.35f, 0.15f, 1.0f));
                if (ImGui::Button("INICIAR EVACUACIÓN (F)", ImVec2(-1, 30)))
                {
                    emergency.state = EmergencyState::EVACUACION;
                    emergency.active = true;
                    if (avatars)
                    {
                        for (auto& av : *avatars) av.startNavigation();
                    }
                }
                ImGui::PopStyleColor();
            }
            else if (emergency.state == EmergencyState::EVACUACION)
            {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.3f, 0.5f, 0.8f, 1.0f));
                if (ImGui::Button("RESTABLECER A NORMAL (F)", ImVec2(-1, 30)))
                {
                    emergency.state = EmergencyState::NORMAL;
                    emergency.active = false;
                    if (avatars)
                    {
                        for (auto& av : *avatars) av.resetToStart();
                    }
                }
                ImGui::PopStyleColor();
            }
            else // COMPLETADA
            {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.2f, 0.7f, 0.3f, 1.0f));
                if (ImGui::Button("REINICIAR SIMULACIÓN", ImVec2(-1, 30)))
                {
                    emergency.state = EmergencyState::NORMAL;
                    emergency.active = false;
                    if (avatars)
                    {
                        for (auto& av : *avatars) av.resetToStart();
                    }
                }
                ImGui::PopStyleColor();
            }

            ImGui::ColorEdit3("Color Estroboscópico", &emergency.color.r);
            ImGui::SliderFloat("Frecuencia Estroboscópica", &emergency.strobeFrequency, 0.2f, 2.0f, "%.1f Hz");
            ImGui::SliderFloat("Intensidad de Alarma", &emergency.intensity, 0.5f, 3.0f, "%.2f");
            ImGui::TreePop();
        }

        // =========================================================================
        // 5. SIMULACIÓN DE EVACUACIÓN Y GRAFO DE NAVEGACIÓN A* (ETAPA 6 / FASE 1)
        // =========================================================================
        if (navGraph)
        {
            ImGui::Spacing();
            ImGui::SeparatorText("Simulación de Evacuación y Grafo A* (Fase 1)");

            if (showNavGraph)
            {
                ImGui::Checkbox("Mostrar Grafo de Navegación 3D (Líneas)", showNavGraph);
                ImGui::TextDisabled("Colores: Verde = Ruta óptima | Rojo = Bloqueada | Gris = Libre");
            }

            bool rutaBBlocked = (navGraph->nodes.size() > 5 && navGraph->nodes[5].isBlocked);
            if (rutaBBlocked)
            {
                ImGui::TextColored(ImVec4(0.95f, 0.25f, 0.20f, 1.0f), "[BLOQUEO DINÁMICO] Corredor Sur (Ruta B) bloqueado por el obstáculo (gálibo < 0.70 m)");
            }
            else
            {
                ImGui::TextColored(ImVec4(0.25f, 0.95f, 0.35f, 1.0f), "[RUTAS DESPEJADAS] Ambos corredores están habilitados con gálibo suficiente");
            }

            if (activePath && !activePath->empty())
            {
                std::string pathStr = "";
                for (size_t i = 0; i < activePath->size(); ++i)
                {
                    pathStr += std::to_string((*activePath)[i]);
                    if (i + 1 < activePath->size()) pathStr += " -> ";
                }
                ImGui::Text("Ruta Óptima Calculada (A*): %s", pathStr.c_str());
            }
            else
            {
                ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), "No se encontró ruta transitable hacia la salida.");
            }

            // Simulación de Multitud (N Avatares)
            if (avatars && !avatars->empty())
            {
                int evacuatedCount = 0;
                for (const auto& av : *avatars)
                {
                    if (av.isEvacuated) evacuatedCount++;
                }

                ImGui::Spacing();
                ImGui::SeparatorText("Simulación de Multitud (Evacuación de 5 Integrantes)");
                ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.4f, 1.0f), "Evacuados: %d / %zu", evacuatedCount, avatars->size());

                for (size_t i = 0; i < avatars->size(); ++i)
                {
                    auto& av = (*avatars)[i];
                    ImGui::PushID(static_cast<int>(i));
                    ImGui::ColorButton("##c", ImVec4(av.color.r, av.color.g, av.color.b, 1.0f), ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoInputs, ImVec2(14, 14));
                    ImGui::SameLine();
                    if (ImGui::TreeNode(av.name.c_str()))
                    {
                        ImGui::Text("Destino Asignado: %s (Nodo %d)", av.exitName.c_str(), av.goalNodeId);
                        ImGui::Text("Velocidad: %.1f m/s | Retardo reacción: %.2f s", av.speed, av.reactionDelay);
                        ImGui::Text("Estado: %s", av.isEvacuated ? "EVACUADO (A salvo)" : (av.isMoving ? "En ruta de evacuación" : "En espera / Standby"));
                        float prog = av.getProgressPercentage() / 100.0f;
                        ImGui::ProgressBar(prog, ImVec2(-1, 0));
                        ImGui::TreePop();
                    }
                    ImGui::PopID();
                }

                if (evacuatedCount == static_cast<int>(avatars->size()) && emergency.state == EmergencyState::EVACUACION)
                {
                    emergency.state = EmergencyState::COMPLETADA;
                }
            }
        }

        // =========================================================================
        // 5. Cámara y Proyecciones
        // =========================================================================
        ImGui::Spacing();
        ImGui::SeparatorText("Cámara y Modos de Vista");
        ImGui::Text("Posición Cámara: (%.2f, %.2f, %.2f)", camera.Position.x, camera.Position.y, camera.Position.z);
        ImGui::Text("Yaw: %.1f° | Pitch: %.1f° | FOV: %.1f°", camera.Yaw, camera.Pitch, camera.FOV);

        if (ImGui::Button("Frente")) camera.reset(glm::vec3(0.0f, 1.5f, 12.0f), -90.0f, 0.0f);
        ImGui::SameLine();
        if (ImGui::Button("Cenital")) camera.reset(glm::vec3(0.0f, 18.0f, 0.01f), -90.0f, -89.0f);
        ImGui::SameLine();
        if (ImGui::Button("Isométrica")) camera.reset(glm::vec3(12.0f, 12.0f, 12.0f), -135.0f, -30.0f);

        bool isOrtho = camera.IsOrthographic;
        if (ImGui::Checkbox("Proyección Ortográfica", &isOrtho))
        {
            camera.IsOrthographic = isOrtho;
        }

        // 5. Matrices del Pipeline Gráfico
        ImGui::Spacing();
        ImGui::SeparatorText("Matrices del Pipeline Gráfico");

        glm::mat4 activeModel = glm::mat4(1.0f);
        if (selectedEntityIndex >= 0 && selectedEntityIndex < static_cast<int>(entities.size()))
        {
            activeModel = entities[selectedEntityIndex]->transform.getModelMatrix();
        }

        drawMatrixTable("Matriz Model (M) [Objeto Seleccionado]", activeModel);
        drawMatrixTable("Matriz View (V) [Cámara]", view);
        drawMatrixTable("Matriz Projection (P)", projection);
        drawMatrixTable("Matriz MVP combinada (P * V * M)", projection * view * activeModel);

        // 6. Inspector Matemático de Vértice
        ImGui::Spacing();
        ImGui::SeparatorText("Trazabilidad Matemática de Vértice");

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

        ImGui::Checkbox("Vértice local manual", &useCustomVertex);
        glm::vec3 activeLocalVertex;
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

        VertexPipelineData stages = MathPipeline::computeStages(
            activeLocalVertex, activeModel, view, projection, windowWidth, windowHeight);

        ImGui::BulletText("1. Local:   (%.3f, %.3f, %.3f, w: %.1f)", stages.p_local.x, stages.p_local.y, stages.p_local.z, stages.p_local.w);
        ImGui::BulletText("2. Mundo:   (%.3f, %.3f, %.3f, w: %.1f)", stages.p_world.x, stages.p_world.y, stages.p_world.z, stages.p_world.w);
        ImGui::BulletText("3. Vista:   (%.3f, %.3f, %.3f, w: %.1f)", stages.p_view.x, stages.p_view.y, stages.p_view.z, stages.p_view.w);
        ImGui::BulletText("4. Clip:    (%.3f, %.3f, %.3f, w: %.3f)", stages.p_clip.x, stages.p_clip.y, stages.p_clip.z, stages.p_clip.w);
        ImGui::BulletText("5. NDC:     (%.3f, %.3f, %.3f) %s", stages.p_ndc.x, stages.p_ndc.y, stages.p_ndc.z, stages.isInsideFrustum ? "[FRUSTUM OK]" : "[RECORTADO]");
        ImGui::BulletText("6. Ventana: X: %.1f px | Y: %.1f px | Z: %.4f", stages.p_window.x, stages.p_window.y, stages.p_window.z);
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
