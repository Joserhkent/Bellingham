#include <imgui.h>
// Gemelo digital del pabellón de Informática (Facultad UNT): render OpenGL 3.3, simulación de evacuación
// con paso fijo, y consola multimodal de voz (Whisper + Claude/reglas + espeak-ng + visemas).
// Aquí solo quedan el arranque y el bucle; entrada, HUD y pases de dibujo están en src/app.
#include "app/AppState.h"
#include "app/CaptureTour.h"
#include "app/CommandEval.h"
#include "app/GameHUD.h"
#include "app/InputController.h"
#include "app/SceneRenderer.h"
#include "app/SocialChat.h"
#include "app/TeamControl.h"
#include "app/VoiceBench.h"
#include "core/AABBRenderer.h"
#include "core/CubeMesh.h"
#include "core/Frustum.h"
#include "core/Model.h"
#include "core/ParticleSystem.h"
#include "core/Platform.h"
#include "core/TextureGenerator.h"
#include "core/Transform.h"
#include "ui/VoicePanel.h"
#include "voice/VoiceContext.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <map>
#include <memory>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb/stb_image_write.h>

using namespace app;

int main(int argc, char** argv)
{
    std::cout.setf(std::ios::unitbuf);   // registro inmediato aunque stdout se redirija a archivo
    CaptureTour tour;
    VoiceBench bench;
    for (int i = 1; i + 1 < argc; ++i)
        if (std::string(argv[i]) == "--capture") { tour.active = true; tour.dir = argv[i + 1]; }
        else if (std::string(argv[i]) == "--bench-voz") { bench.active = true; bench.path = argv[i + 1]; }
    glfwSetErrorCallback(glfw_error_callback);
    grafik::enterProjectRoot();
    if (!grafik::initGlfw())
    {
        std::cerr << "Error critico: no se pudo inicializar GLFW.\n";
        return -1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES, 4);
    GLFWwindow* window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "Gemelo Digital UNT - Pabellon de Informatica", nullptr, nullptr);
    if (!window)
    {
        std::cerr << "Error critico: no se pudo crear la ventana.\n";
        glfwTerminate();
        return -1;
    }
    g_Window = window;
    glfwMakeContextCurrent(window);
    glfwSwapInterval(std::getenv("GRAFIK_NO_VSYNC") ? 0 : 1);   // GRAFIK_NO_VSYNC=1 para perfilar sin esperar al monitor
    const int version = gladLoadGL(reinterpret_cast<GLADloadfunc>(glfwGetProcAddress));
    if (!version)
    {
        std::cerr << "Error critico: no se pudo inicializar GLAD.\n";
        return -1;
    }
    std::cout << "[GL] " << GLAD_VERSION_MAJOR(version) << "." << GLAD_VERSION_MINOR(version) << " | " << glGetString(GL_RENDERER) << "\n";

    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetWindowFocusCallback(window, window_focus_callback);
    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetMouseButtonCallback(window, mouse_button_callback);
    glfwSetScrollCallback(window, scroll_callback);
    glfwSetKeyCallback(window, key_callback);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_MULTISAMPLE);

    {
        Inspector inspector;
        inspector.init(window);

        Shader modelShader("shaders/model.vert", "shaders/model.frag");
        Shader glassShader("shaders/glass.vert", "shaders/glass.frag");
        Shader lineShader("shaders/line.vert", "shaders/line.frag");
        Shader shadowDepthShader("shaders/shadow_depth.vert", "shaders/shadow_depth.frag");
        ShadowMap shadowMap(2048, 2048);
        if (!shadowMap.init()) std::cerr << "[Sombras] No se pudo crear el mapa de sombras\n";

        const unsigned int floorTex = TextureGenerator::createCheckerboard(512, 512, 32, glm::vec3(0.82f, 0.83f, 0.86f), glm::vec3(0.68f, 0.69f, 0.72f));
        const unsigned int specGridTex = TextureGenerator::createSpecularGrid(512, 512, 32);
        const unsigned int tileNormalMap = TextureGenerator::createTileNormalMap(512, 512, 32);
        const unsigned int roughnessMap = TextureGenerator::createRoughnessMap(512, 512, 32);

        CubeMesh cubeMesh;
        Model buildingModel("assets/models/pabellon_informatica_p3.obj");
        AABBRenderer aabbRenderer;

        std::vector<Entity*> entities;
        Entity buildingEntity(0, "Pabellon de Informatica UNT", &buildingModel);
        buildingEntity.setInitialTransform(Transform(glm::vec3(0.0f)));
        buildingEntity.tintColor = glm::vec3(0.92f, 0.94f, 0.98f);
        buildingEntity.material.ambient = glm::vec3(0.20f);
        buildingEntity.material.diffuse = glm::vec3(0.85f);
        buildingEntity.material.specular = glm::vec3(0.35f);
        buildingEntity.material.shininess = 32.0f;
        entities.push_back(&buildingEntity);

        const glm::vec3 labFanPivot(7.22f, 11.4045f, -17.95f);
        Model labFanRotorModel("assets/models/lab_c_rotor.obj");
        Entity labFanRotor(2, "Aspas del ventilador del Lab C", &labFanRotorModel);
        labFanRotor.setInitialTransform(Transform(labFanPivot));
        labFanRotor.material = buildingEntity.material;
        int labFanSpeed = 0;
        bool labFanKeyWasDown = false;

        // Cubo de calibración (normal map + rugosidad + especular) en la explanada; hijo del edificio en el grafo de escena
        Entity calibrationCube(1, "Cubo de calibracion", &cubeMesh, AABB(glm::vec3(-0.5f), glm::vec3(0.5f)));
        calibrationCube.setInitialTransform(Transform(glm::vec3(43.0f, 0.5f, 15.0f), glm::vec3(15.0f, 25.0f, 0.0f), glm::vec3(0.8f)));
        calibrationCube.material.ambient = glm::vec3(0.30f);
        calibrationCube.material.diffuse = glm::vec3(0.80f);
        calibrationCube.material.specular = glm::vec3(1.0f);
        calibrationCube.material.shininess = 128.0f;
        calibrationCube.material.diffuseMap = floorTex;
        calibrationCube.material.hasDiffuseMap = true;
        calibrationCube.material.specularMap = specGridTex;
        calibrationCube.material.hasSpecularMap = true;
        calibrationCube.material.normalMap = tileNormalMap;
        calibrationCube.material.hasNormalMap = true;
        calibrationCube.material.roughnessMap = roughnessMap;
        calibrationCube.material.hasRoughnessMap = true;
        entities.push_back(&calibrationCube);
        buildingEntity.addChild(&calibrationCube);
        g_Entities = entities;
        g_pBuildingEntity = &buildingEntity;

        g_PlayerCollision.loadColliders("assets/data/wall_colliders.json");
        DoorSystem doorSystem;
        doorSystem.init("assets/data/doors.json", "assets/data/rooms.json");
        g_pDoors = &doorSystem;
        loadSeats("assets/data/seats_v2.json");
        ParticleSystem particleSystem;
        particleSystem.init(1500);

        dirLight.direction = glm::normalize(glm::vec3(std::cos(glm::radians(130.0f)), -1.2f, std::sin(glm::radians(130.0f))));
        auto addPoint = [](glm::vec3 pos, glm::vec3 col) { PointLight L; L.position = pos; L.color = col; L.radius = 28.0f; pointLights.push_back(L); };
        addPoint(glm::vec3(43.0f, 2.6f, -6.0f), glm::vec3(1.0f, 0.92f, 0.82f));
        addPoint(glm::vec3(43.0f, 6.6f, -6.0f), glm::vec3(0.92f, 0.96f, 1.0f));
        addPoint(glm::vec3(22.0f, 10.6f, -11.0f), glm::vec3(1.0f, 0.88f, 0.72f));
        addPoint(glm::vec3(64.0f, 10.6f, -11.0f), glm::vec3(0.88f, 0.95f, 1.0f));
        spotLight.color = glm::vec3(1.0f, 0.98f, 0.92f);
        spotLight.cutOff = 15.0f;          // grados (antes se pasaba un coseno y el cono quedaba mal)
        spotLight.outerCutOff = 22.0f;
        spotLight.linear = 0.045f;
        spotLight.quadratic = 0.0075f;
        spotLight.diffuseIntensity = 4.2f;
        spotLight.specularIntensity = 2.5f;

        // Navegación (malla de Blender), simulación y voz
        NavMesh nav;
        if (!nav.load("assets/data/navigation_graph.json", "assets/data/rooms.json"))
        {
            std::cerr << "Error critico: no se pudo cargar la malla de navegacion\n";
            return -1;
        }
        g_pNav = &nav;
        doorSystem.update(0.0f, camera.Position, camera.Front, g_PlayerCollision);

        // Luminarias de emergencia: 4 por piso sobre celdas de pasillo
        std::vector<glm::vec3> emergencyLightPos;
        for (int f = 1; f <= 3; ++f)
            for (float x : { 8.0f, 30.0f, 56.0f, 78.0f })
            {
                const int n = nav.nearestNode(glm::vec3(x, NavMesh::floorElevation(f), -6.0f), 12.0f, true);
                if (n >= 0 && !nav.roomAt(nav.nodePosition(n))) emergencyLightPos.push_back(nav.nodePosition(n) + glm::vec3(0.0f, 2.6f, 0.0f));
            }

        const auto team = defaultTeam();
        CrowdSimulator sim;
        sim.setDoorSystem(&doorSystem);
        sim.init(&nav, team);
        g_pSim = &sim;
        InspectorSim simUi;
        g_pDisplay = &simUi;
        simUi.edit = ScenarioParams::defaults(ScenarioType::Normal);
        simUi.edit.agentCount = 40;
        sim.loadScenario(simUi.edit);

        std::vector<Avatar> avatars;
        for (const auto& t : team)
        {
            avatars.emplace_back(t.name, t.color, t.speed, 0.0f);
            avatars.back().isPlaceholder = false;
        }
        g_pAvatars = &avatars;
        auto mapTeam = [&]() {
            g_teamAgent.clear();
            for (const auto& t : team) g_teamAgent.push_back(sim.findAgentByKey(t.key));
            for (size_t i = 0; i < avatars.size(); ++i)
            {
                avatars[i].transform.Position = sim.agents()[g_teamAgent[i]].position;
                if (avatars[i].isSitting) standUpSafely(avatars[i]);
            }
            simUi.teamAgent = g_teamAgent;
        };
        mapTeam();
        // Punto de partida para revisar el pasadizo del segundo piso.
        const glm::vec3 corridorStart(16.2f, 4.0f, -10.8f);
        const int corridorAgent = sim.findAgentByKey("joserh");
        if (corridorAgent >= 0)
        {
            sim.setManualPosition(corridorAgent, corridorStart, 0.0f);
            sim.agents()[corridorAgent].distanceTravelled = 0.0f;
            avatars.front().transform.Position = corridorStart;
        }
        // Puertas según quién ocupa cada ambiente en este escenario (aula en clase cerrada, aula libre abierta o no)
        auto applyDoorOccupancy = [&]() {
            std::map<std::string, int> occ;
            for (const auto& a : sim.agents()) if (!a.homeRoom.empty()) ++occ[a.homeRoom];
            doorSystem.applyOccupancy(occ, sim.params().seed);
        };
        applyDoorOccupancy();

        VoiceContext voiceCtx;
        voiceCtx.build(nav, teamNames(team));
        InspectRequest inspect;
        CommandExecutor executor(nav, sim, voiceCtx, lights, inspect);
        executor.onDoorLock = [&](const std::string& portal, bool locked) { doorSystem.setPortalLocked(portal, locked); };
        g_onObstaclesChanged = [&] { executor.rebuildObstacleBlocks(); };
        VoicePipeline voice(voiceCtx, executor);
        voice.init();
        g_pVoice = &voice;
        VoicePanel voicePanel;

        // Arranque: seguimiento en tercera persona del líder
        switchActiveAvatar(0);
        setManualControl(true);
        cursorCaptured = false;
        setCursorMode(window, false);

        CullStatistics cullStats;
        bool enableBlackoutUi = false, enableGamma = true;
        float sceneVisibility = 1.0f;
        float lastFrame = static_cast<float>(glfwGetTime());
        float inspectRadius = 0.0f;
        glm::vec3 inspectTarget(0.0f);

        // Encuadre del viewport cenital: extensión real de la malla
        glm::vec3 navMin(1e9f), navMax(-1e9f);
        for (size_t i = 0; i < nav.nodeCount(); ++i)
        {
            navMin = glm::min(navMin, nav.nodePosition(static_cast<int>(i)));
            navMax = glm::max(navMax, nav.nodePosition(static_cast<int>(i)));
        }
        const glm::vec3 navCenter = (navMin + navMax) * 0.5f;
        const glm::vec2 navHalf = glm::vec2(navMax.x - navMin.x, navMax.z - navMin.z) * 0.5f + glm::vec2(3.0f);

        const bool profile = std::getenv("GRAFIK_PROFILE") != nullptr;
        std::map<std::string, double> prof;
        int profFrames = 0;
        auto profMark = [&](const char* name, double& last) {
            if (!profile) return;
            glFinish();
            const double t = glfwGetTime() * 1000.0;
            prof[name] += t - last;
            last = t;
        };
        while (!glfwWindowShouldClose(window))
        {
            double profT = glfwGetTime() * 1000.0;
            const float now = static_cast<float>(glfwGetTime());
            const float rawDt = now - lastFrame;
            deltaTime = std::min(rawDt, 0.1f);
            lastFrame = now;
            if (rawDt > 0.004f && rawDt < 0.25f) g_fpsAvg = g_fpsAvg <= 0.0f ? 1.0f / rawDt : glm::mix(g_fpsAvg, 1.0f / rawDt, 0.05f);
            glfwPollEvents();
            processInput(window);
            profMark("a_eventos_entrada", profT);

            // --- Solicitudes de la interfaz
            if (simUi.requestLoad)
            {
                simUi.requestLoad = false;
                if (g_manualControl) setManualControl(false);
                sim.loadScenario(simUi.edit);
                executor.onScenarioReset();
                lights.blackout = false;
                lights.emergencyLights = false;
                mapTeam();
                applyDoorOccupancy();   // también desbloquea las puertas
                notify(std::string("Escenario cargado: ") + scenarioLabel(simUi.edit.type));
            }
            if (simUi.requestAlarm) { simUi.requestAlarm = false; sim.triggerAlarm(); }
            if (simUi.requestExport)
            {
                simUi.requestExport = false;
                const std::string dir = std::string("results/app_") + scenarioId(sim.params().type) + "_" + std::to_string(sim.params().seed);
                simUi.exportStatus = sim.metrics().exportTo(dir, sim.agents(), sim.simTime(), sim.alarmTime())
                                         ? "Metricas exportadas en " + dir : "No se pudo exportar en " + dir;
            }

            // --- Simulación (paso fijo independiente del render) y títeres visuales
            profMark("b_solicitudes", profT);
            sim.update(deltaTime);
            profMark("c_sim_update", profT);
            const float alpha = sim.interpolationAlpha();
            for (size_t i = 0; i < avatars.size(); ++i)
            {
                const CrowdAgent& a = sim.agents()[g_teamAgent[i]];
                const bool manual = g_manualControl && static_cast<int>(i) == activeAvatar();
                if (!manual) avatars[i].driveFromAgent(a.renderPosition(alpha), a.velocity, a.state == AgentState::Warn, deltaTime);
            }
            profMark("d_titeres", profT);
            // Puertas: solo para quien las cruza (su ruta A* pasa por el vano). El integrante en control manual
            // no las abre por pasar cerca: usa [E], como en el edificio real.
            std::vector<DoorTraffic> traffic;
            traffic.reserve(sim.agents().size());
            for (const auto& a : sim.agents())
            {
                if (!a.isActive() || a.isManual) continue;
                DoorTraffic t;
                t.position = a.position;
                for (size_t w = a.waypoint; w < a.path.waypoints.size() && t.ahead.size() < 6; ++w) t.ahead.push_back(a.path.waypoints[w]);
                traffic.push_back(std::move(t));
            }
            doorSystem.autoOpenForAgents(traffic, deltaTime, sim.alarmActive());   // en emergencia no se cierran

            profMark("simulacion", profT);
            // --- Voz (hilo principal: validación y ejecución contra el motor)
            voice.update(activeAgentKey());
            if (bench.active && bench.step(rawDt * 1000.0, voice)) glfwSetWindowShouldClose(window, GLFW_TRUE);
            // Vida social de los integrantes: saludos, conversaciones con voz y labios, voz de alarma
            {
                static SocialChat social;
                std::vector<SocialMember> grupo;
                for (size_t i = 0; i < avatars.size(); ++i)
                {
                    const CrowdAgent& a = sim.agents()[g_teamAgent[i]];
                    const bool manual = g_manualControl && static_cast<int>(i) == activeAvatar();
                    SocialMember m;
                    m.avatar = &avatars[i];
                    m.key = team[i].key;
                    m.name = team[i].name;
                    m.position = manual ? avatars[i].transform.Position : a.position;
                    m.velocity = manual ? glm::vec3(0.0f) : a.velocity;
                    m.available = a.isActive() && !avatars[i].inSitTransition();
                    grupo.push_back(m);
                }
                const auto subtitulo = [](const std::string& s) { notify(s, 3.5f); };
                if (g_requestChat)
                {
                    g_requestChat = false;
                    if (sim.alarmActive()) notify("Durante la alarma no se conversa: hay que evacuar", 2.5f);
                    else if (!social.startWithNearest(activeAvatar(), grupo, &voice.tts(), subtitulo))
                        notify("No hay otro integrante cerca para conversar (acercate a menos de 4 m)", 2.5f);
                }
                social.update(deltaTime, grupo, &voice.tts(), sim.alarmActive(), subtitulo);
            }
            const std::string speaker = voice.speakingAgent();
            const MorphWeights mw = voice.visemeWeights();
            for (size_t i = 0; i < avatars.size(); ++i)
            {
                const bool talking = !speaker.empty() && team[i].key == speaker;
                for (int k = 0; k < 7; ++k) avatars[i].setViseme(kMorphNames[k], talking ? mw[k] : 0.0f);
            }
            if (inspect.pending)
            {
                inspect.pending = false;
                if (g_manualControl) setManualControl(false);
                camera.mode = CameraMode::INSPECCION;
                camera.IsOrthographic = false;
                inspectTarget = inspect.target + glm::vec3(0.0f, 1.0f, 0.0f);
                inspectRadius = inspect.radius;
                camera.setInspection(inspectTarget, inspectRadius);
                setNavMode(window, NavMode::Idle);
                hideRoof = true;   // permite ver el interior del ambiente inspeccionado
            }

            // --- Estado de emergencia e iluminación
            emergency.active = sim.alarmActive() && !sim.finished();
            emergency.state = emergency.active ? EmergencyState::EVACUACION : EmergencyState::NORMAL;
            const bool powerOut = sim.hazards().powerOut && sim.alarmActive();
            const bool blackout = lights.blackout || powerOut || enableBlackoutUi;
            // Las luminarias de emergencia se encienden solas al faltar la energía durante una alarma
            const bool emergencyOn = lights.emergencyLights || (blackout && sim.alarmActive());
            spotLight.enabled = lights.flashlight;
            sceneVisibility = blackout ? (emergencyOn ? 0.35f : 0.12f) : 1.0f;

            // --- Cámara
            if (camera.mode == CameraMode::SEGUIMIENTO && activeAvatar() >= 0)
            {
                auto obs = [&](const Ray& r, float& t, glm::vec3& p) { return buildingEntity.intersectRay(r, t, p, true); };
                camera.updateFollow(avatars[activeAvatar()].transform.Position, camera.desiredFollowDistance, 2.0f, obs, deltaTime);
            }
            else if (camera.mode == CameraMode::INSPECCION && inspectRadius > 0.0f && selectedEntityIndex < 0)
            {
                if (inspect.agentIndex >= 0) inspectTarget = sim.agents()[inspect.agentIndex].position + glm::vec3(0, 1.0f, 0);
                camera.updateOrbital(inspectTarget, inspectRadius);
            }
            else if (camera.mode == CameraMode::ORBITAL && selectedEntityIndex >= 0)
                camera.updateOrbital(entities[selectedEntityIndex]->transform.Position, camera.orbitDistance);
            else if (camera.mode == CameraMode::INSPECCION && selectedEntityIndex >= 0)
                camera.setInspection(entities[selectedEntityIndex]->transform.Position, 6.0f);
            if (lights.flashlight)
            {
                spotLight.position = camera.Position;
                spotLight.direction = camera.Front;
            }
            if (autoRotate && selectedEntityIndex >= 0)
                entities[selectedEntityIndex]->transform.Rotation.y = normalizeAngle(entities[selectedEntityIndex]->transform.Rotation.y + autoRotateSpeed * deltaTime);
            for (auto* e : entities)
            {
                e->material.hasNormalMap = enableNormalMapping && e->material.normalMap != 0;
                e->material.hasRoughnessMap = enableRoughnessMapping && e->material.roughnessMap != 0;
            }

            int winW, winH, fbW, fbH;
            glfwGetWindowSize(window, &winW, &winH);
            glfwGetFramebufferSize(window, &fbW, &fbH);
            const float aspect = fbH > 0 ? static_cast<float>(fbW) / static_cast<float>(fbH) : 1.0f;

            // Desfases de vista (no físicos): balanceo de cabeza y sacudida del sismo
            glm::vec3 viewOffset(0.0f);
            if (navMode == NavMode::FPS && g_bobPhase > 0.0f) viewOffset.y += std::sin(g_bobPhase) * 0.025f;
            if (sim.hazards().shaking)
            {
                const float A = sim.params().shakeAmplitude;
                viewOffset += A * glm::vec3(std::sin(now * 23.0f), 0.5f * std::sin(now * 31.0f + 1.3f), std::sin(now * 17.0f + 0.7f));
            }
            camera.Position += viewOffset;
            const glm::mat4 view = camera.getViewMatrix();
            camera.Position -= viewOffset;
            const glm::mat4 projection = camera.getProjectionMatrix(aspect);
            const glm::mat4 lightSpace = shadowMap.computeLightSpaceMatrixRect(dirLight.direction, glm::vec3(43.0f, 6.0f, -5.0f), -55.0f, 55.0f, -30.0f, 30.0f);

            // Puertas: el rayo de interacción sale del integrante controlado o de la cámara
            glm::vec3 eye = camera.Position, look = camera.Front;
            if (camera.mode == CameraMode::SEGUIMIENTO && activeAvatar() >= 0)
            {
                const Avatar& av = avatars[activeAvatar()];
                eye = av.transform.Position + glm::vec3(0.0f, 1.4f, 0.0f);
                const float r = glm::radians(av.transform.Rotation.y);
                look = glm::vec3(-std::sin(r), 0.0f, -std::cos(r));
            }
            {
                std::vector<glm::vec3> people, others;
                for (const auto& av : avatars) people.push_back(av.transform.Position);
                others.reserve(sim.agents().size());
                for (const auto& a : sim.agents()) if (a.isActive()) others.push_back(a.position);
                doorSystem.setBodies(std::move(people), std::move(others));
            }
            doorSystem.update(deltaTime, eye, look, g_PlayerCollision);

            const bool labFanKeyDown = glfwGetKey(window, GLFW_KEY_F5) == GLFW_PRESS;
            const int labUser = activeAvatar();
            if (labFanKeyDown && !labFanKeyWasDown && g_manualControl && labUser >= 0 &&
                !ImGui::GetIO().WantCaptureKeyboard)
            {
                const glm::vec3 position = avatars[labUser].transform.Position;
                const glm::vec2 switchOffset(position.x - 5.17f, position.z + 17.95f);
                if (std::abs(position.y - 8.0f) < 1.0f && glm::length(switchOffset) < 1.6f)
                {
                    labFanSpeed = (labFanSpeed + 1) % 4;
                    std::cout << "[Ventilador Lab C] Velocidad " << labFanSpeed << '\n';
                }
            }
            labFanKeyWasDown = labFanKeyDown;
            constexpr float fanDegreesPerSecond[] = {0.0f, 360.0f, 660.0f, 960.0f};
            labFanRotor.transform.Rotation.y = normalizeAngle(labFanRotor.transform.Rotation.y +
                fanDegreesPerSecond[labFanSpeed] * deltaTime);
            const auto& hz = sim.hazards();
            glm::vec3 particleOrigin = hz.fireActive ? hz.fireOrigin + glm::vec3(0, 1.0f, 0)
                                                     : (!hz.debris.empty() ? hz.debris.front().position : glm::vec3(43.0f, 8.2f, -11.0f));
            particleSystem.update(deltaTime, hz.fireActive || hz.shaking, particleOrigin);

            profMark("voz+camara+puertas", profT);
            // --- Pase 1: sombras
            if (shadowMap.enabled)
                renderShadowPass(entities, avatars, sim, doorSystem, shadowMap, shadowDepthShader, lightSpace, fbW, fbH);

            profMark("pase_sombras", profT);
            // --- Pase 2: escena principal
            glViewport(0, 0, fbW, fbH);
            const glm::vec3 clear = blackout ? glm::vec3(0.02f, 0.02f, 0.03f) : glm::vec3(0.08f, 0.10f, 0.14f);
            glClearColor(clear.r, clear.g, clear.b, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            modelShader.use();
            modelShader.setMat4("view", view);
            modelShader.setMat4("projection", projection);
            modelShader.setVec3("viewPos", camera.Position + viewOffset);
            setLightingUniforms(modelShader, shadowMap, lightSpace, blackout, emergencyOn, emergencyLightPos, hz, now, fbW, fbH);
            shadowMap.bindForReading(GL_TEXTURE2);
            modelShader.setInt("shadowMap", 2);
            modelShader.setBool("u_HasAnimation", false);
            modelShader.setBool("u_NormalMapsOff", !enableNormalMapping);
            modelShader.setBool("u_RoughnessMapsOff", !enableRoughnessMapping);
            const Frustum frustum = Frustum::createFrustumFromMatrix(projection * view);
            cullStats = CullStatistics();
            for (auto* e : entities)
            {
                cullStats.processedCPU++;
                if (!enableFrustumCulling || frustum.isBoxVisible(e->getWorldAABB())) { e->draw(modelShader); cullStats.sentToGPU++; }
                else cullStats.culledEntities++;
            }
            for (size_t i = 0; i < avatars.size(); ++i)
                if (sim.agents()[g_teamAgent[i]].state != AgentState::Evacuated) avatars[i].draw(modelShader);
            if (showCrowd) { sim.animateCrowd(deltaTime); sim.draw(modelShader, false); }
            labFanRotor.draw(modelShader);
            sim.drawHazards(modelShader);
            doorSystem.draw(modelShader);
            glassShader.use();
            glassShader.setMat4("view", view);
            glassShader.setMat4("projection", projection);
            glassShader.setVec3("viewPos", camera.Position + viewOffset);
            doorSystem.drawGlass(glassShader, camera.Position + viewOffset);
            particleSystem.draw(view, projection);

            profMark("pase_principal", profT);
            if (showNav) nav.draw(view, projection, lineShader, sim.activePaths(), showNavCells);
            if (showAABB)
            {
                lineShader.use();
                lineShader.setMat4("view", view);
                lineShader.setMat4("projection", projection);
                for (size_t i = 0; i < entities.size(); ++i)
                    aabbRenderer.draw(entities[i]->getWorldAABB(), lineShader,
                                      static_cast<int>(i) == selectedEntityIndex ? glm::vec3(1.0f, 0.85f, 0.2f) : glm::vec3(0.2f, 0.7f, 0.9f));
            }
            if ((showNormals || showTangents) && selectedEntityIndex >= 0)
                drawEntityNormalsAndTangents(entities[selectedEntityIndex], view, projection, lineShader, showNormals, showTangents);
            if (lastRayHit && g_pickHit.valid)
            {
                const auto& h = g_pickHit;   // triángulo impactado resaltado
                glDisable(GL_DEPTH_TEST);
                drawLines({ h.worldVertices[0], h.worldVertices[1], h.worldVertices[1], h.worldVertices[2], h.worldVertices[2], h.worldVertices[0],
                            lastHitPoint, lastHitPoint + h.worldNormal * 0.5f }, glm::vec3(1.0f, 0.2f, 0.9f), view, projection, lineShader);
                glEnable(GL_DEPTH_TEST);
            }
            if (selectedEntityIndex >= 0 && gizmo.type != GizmoType::None)
                gizmo.draw(view, projection, entities[selectedEntityIndex]->transform.Position, lineShader);

            profMark("depuracion", profT);
            // --- Pase 3: vista cenital
            if (showSecondaryViewport)
                renderOverview(entities, avatars, sim, nav, modelShader, lineShader, view, projection, navCenter, navHalf, fbW, fbH);

            profMark("vista_cenital", profT);
            // --- Pase 4: interfaz
            inspector.beginFrame();
            const glm::mat4 vp = projection * view;
            for (size_t i = 0; i < avatars.size(); ++i)
            {
                const CrowdAgent& a = sim.agents()[g_teamAgent[i]];
                if (a.state == AgentState::Evacuated) continue;
                std::string label = a.name.substr(0, a.name.find(' ')) + " - " + agentStateName(a.state);
                if (team[i].key == speaker) label += "  (hablando)";
                drawLabel(avatars[i].transform.Position + glm::vec3(0, 1.95f, 0), label, a.color, vp, winW, winH);
            }
            if (showGameHUD) renderGameHUD(winW, winH, sim, simUi);
            if (showGameHUD && !showVoice) renderSubtitles(winW, winH);
            if (showHelp) renderHelp(winW, winH);
            if (showVoice)
            {
                std::vector<VoicePanel::Member> members;
                for (size_t i = 0; i < avatars.size(); ++i)
                {
                    const CrowdAgent& a = sim.agents()[g_teamAgent[i]];
                    members.push_back({ avatars[i].name, team[i].key, a.color, agentStateName(a.state), team[i].key == speaker });
                }
                const int pick = voicePanel.render(voice, members, activeAvatar(), &showVoice);
                if (pick >= 0 && pick != activeAvatar()) switchActiveAvatar(pick);
            }
            if (showInspector)
            {
                bool showNavUi = showNav;
                inspector.render(entities, selectedEntityIndex, camera, view, projection, winW, winH, currentMouseX, currentMouseY,
                                 lastRay, lastRayHit, lastHitDistance, lastHitPoint, autoRotate, autoRotateSpeed, showAABB, cursorCaptured,
                                 lightingModel, dirLight, pointLights, spotLight, shadowMap, emergency, &nav, &avatars, &simUi,
                                 &flySpeedScale, navMode == NavMode::FPS ? "Primera persona" : "Orbita / vuelo", &showNavUi, &gizmo,
                                 &showSecondaryViewport, &showNormals, &showTangents, &enableNormalMapping, &enableRoughnessMapping,
                                 &enableFrustumCulling, &cullStats, &enableBlackoutUi, &enableGamma, &sceneVisibility, &sim);
                showNav = showNavUi;
            }
            inspector.endFrame();
            profMark("interfaz", profT);
            if (profile && ++profFrames == 30)
            {
                std::cout << "[Perfil t=" << glfwGetTime() << " s, ms/frame]";
                for (auto& [k, v] : prof) { std::cout << " " << k << "=" << v / profFrames; v = 0.0; }
                std::cout << "\n";
                profFrames = 0;
            }

            if (tour.active) tour.update(window, sim, nav, simUi, voice, view, projection, winW, winH, fbW, fbH);
            glfwSwapBuffers(window);
        }

        voice.cancel();
        g_pVoice = nullptr;
        g_onObstaclesChanged = nullptr;   // captura el ejecutor local
        glDeleteTextures(1, &floorTex);
        glDeleteTextures(1, &specGridTex);
        glDeleteTextures(1, &tileNormalMap);
        glDeleteTextures(1, &roughnessMap);
        shadowMap.cleanUp();
        nav.releaseGL();
        sim.releaseGL();
        g_Entities.clear();
        g_pBuildingEntity = nullptr;
        g_pDisplay = nullptr;
        g_pAvatars = nullptr;
        g_pSim = nullptr;
        g_pNav = nullptr;
        g_pDoors = nullptr;
        Avatar::cleanupStaticBuffers();
        gizmo.cleanup();
        inspector.shutdown();
    }
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
