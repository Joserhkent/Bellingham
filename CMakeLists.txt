cmake_minimum_required(VERSION 3.15)
project(grafiK LANGUAGES CXX C)
if(WIN32)
    enable_language(RC)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

if(MINGW)
    add_link_options(-static -Wl,--stack,8388608)   # .exe sin DLL de GCC; pila de 8 MB como en Linux
endif()

find_package(Threads REQUIRED)
include(cmake/Dependencias.cmake)

# --- whisper.cpp (STT local, submódulo fijado en v1.9.5) -----------------------
if(NOT EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/external/whisper.cpp/CMakeLists.txt)
    message(FATAL_ERROR "Falta external/whisper.cpp. Ejecute: git submodule update --init --recursive")
endif()
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
# Portable: no atar el binario a la CPU donde se compila (necesario si se reparte el ejecutable)
option(GRAFIK_PORTABLE "Binario repartible a otros equipos (AVX2 en vez de -march=native)" ${WIN32})
if(GRAFIK_PORTABLE)
    set(GGML_NATIVE OFF CACHE BOOL "" FORCE)
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "AMD64|x86_64")
        foreach(f SSE42 AVX AVX2 BMI2 FMA F16C)
            set(GGML_${f} ON CACHE BOOL "" FORCE)
        endforeach()
    endif()
endif()
if(WIN32)
    set(GGML_OPENMP OFF CACHE BOOL "" FORCE)
endif()
set(WHISPER_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(WHISPER_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(WHISPER_BUILD_SERVER OFF CACHE BOOL "" FORCE)
set(WHISPER_ALL_WARNINGS OFF CACHE BOOL "" FORCE)
add_subdirectory(external/whisper.cpp EXCLUDE_FROM_ALL)

# Definiciones solo para el código propio (después de las dependencias: GLFW no las admite)
add_compile_definitions(GLFW_INCLUDE_NONE)
if(WIN32)
    add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS _WIN32_WINNT=0x0A00)
endif()

if(MSVC)
    add_compile_options(/utf-8 $<$<COMPILE_LANGUAGE:CXX>:/EHsc> $<$<COMPILE_LANGUAGE:CXX>:/bigobj>)
    set(GRAFIK_WARNINGS /W3)
    set(GRAFIK_ASSERTS /UNDEBUG)
else()
    set(GRAFIK_WARNINGS -Wall -Wextra)
    set(GRAFIK_ASSERTS -UNDEBUG)
endif()

# --- Núcleo del motor (compartido por la aplicación, las pruebas y las herramientas) ---
add_library(grafik_core STATIC
    src/core/Platform.cpp
    src/core/Shader.cpp
    src/core/Camera.cpp
    src/core/Transform.cpp
    src/core/CubeMesh.cpp
    src/core/CapsuleMesh.cpp
    src/core/Mesh.cpp
    src/core/BVH.cpp
    src/core/Model.cpp
    src/core/Entity.cpp
    src/core/AABBRenderer.cpp
    src/core/ShadowMap.cpp
    src/core/TextureGenerator.cpp
    src/core/stb_image.cpp
    src/core/DoorSystem.cpp
    src/core/ParticleSystem.cpp
    src/nav/NavMesh.cpp
    src/nav/Avatar.cpp
    src/nav/SeatApproach.cpp
    src/anim/Bone.cpp
    src/anim/Animation.cpp
    src/anim/Animator.cpp
    src/anim/HumanoidRig.cpp
    src/anim/FaceVisemes.cpp
    src/sim/SocialForce.cpp
    src/sim/CrowdSimulator.cpp
    src/sim/CrowdRenderer.cpp
    src/sim/Scenario.cpp
    src/sim/MetricsRecorder.cpp
    src/voice/miniaudio_impl.cpp
    src/voice/AudioCapture.cpp
    src/voice/SpeechToText.cpp
    src/voice/TextToSpeech.cpp
    src/voice/Visemes.cpp
    src/voice/CommandSchema.cpp
    src/voice/RuleInterpreter.cpp
    src/voice/LlmInterpreter.cpp
    src/voice/CommandValidator.cpp
    src/voice/InteractionLog.cpp
    src/voice/VoicePipeline.cpp
    src/voice/AudioUtil.cpp
    src/voice/VoiceContext.cpp
    src/app/CommandEval.cpp
    src/app/CommandExecutor.cpp
    src/ui/Gizmo.cpp
    external/glad/src/gl.c
)
target_include_directories(grafik_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/external/glad/include
    ${CMAKE_CURRENT_SOURCE_DIR}/external/miniaudio
    ${CMAKE_CURRENT_SOURCE_DIR}/external/whisper.cpp/include
)
target_include_directories(grafik_core SYSTEM PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/external/stb)
target_compile_definitions(grafik_core PUBLIC GRAFIK_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(grafik_core PUBLIC
    glfw
    glm::glm
    assimp::assimp
    nlohmann_json::nlohmann_json
    CURL::libcurl
    whisper
    grafik_espeak
    Threads::Threads
    ${CMAKE_DL_LIBS}
)
if(WIN32)
    target_link_libraries(grafik_core PUBLIC sapi ole32)
endif()

if(UNIX AND NOT APPLE)
    target_link_libraries(grafik_core PUBLIC GL m)
elseif(APPLE)
    target_link_libraries(grafik_core PUBLIC "-framework OpenGL")
elseif(WIN32)
    target_link_libraries(grafik_core PUBLIC opengl32)
endif()
target_compile_options(grafik_core PRIVATE $<$<COMPILE_LANGUAGE:CXX>:${GRAFIK_WARNINGS}>)

# --- Aplicación principal ---------------------------------------------------------
add_executable(grafiK
    src/main.cpp
    src/app/CaptureTour.cpp
    src/app/GameHUD.cpp
    src/app/InputController.cpp
    src/app/SceneRenderer.cpp
    src/app/SocialChat.cpp
    src/app/TeamControl.cpp
    src/ui/Inspector.cpp
    src/ui/VoicePanel.cpp
    external/imgui/imgui_impl_glfw.cpp
    external/imgui/imgui_impl_opengl3.cpp
)
target_link_libraries(grafiK PRIVATE grafik_core grafik_imgui)
if(WIN32)
    target_sources(grafiK PRIVATE cmake/grafik.rc)
    if(MSVC)
        # grafik.rc ya incrusta el manifiesto UTF-8.
        target_link_options(grafiK PRIVATE /MANIFEST:NO)
    endif()
endif()
target_compile_options(grafiK PRIVATE ${GRAFIK_WARNINGS})

# --- Pruebas automatizadas --------------------------------------------------------
enable_testing()
set(GRAFIK_TESTS
    test_raycast:tests/test_raycast_precision.cpp
    test_navmode:tests/test_navmode.cpp
    test_pipeline_math:tests/test_pipeline_math.cpp
    test_bvh_performance:tests/test_bvh_performance.cpp
    test_stair_locomotion:tests/test_stair_locomotion.cpp
    test_skeletal_animation:tests/test_skeletal_animation.cpp
    test_placeholder_loading:tests/test_placeholder_loading.cpp
    test_social_forces:tests/test_social_forces.cpp
    test_navmesh:tests/test_navmesh.cpp
    test_voice_commands:tests/test_voice_commands.cpp
    test_compound_commands:tests/test_compound_commands.cpp
    test_visemes:tests/test_visemes.cpp
    test_scenarios:tests/test_scenarios.cpp
    test_avatar_pose:tests/test_avatar_pose.cpp
    test_control_y_separacion:tests/test_control_y_separacion.cpp
)
foreach(entry ${GRAFIK_TESTS})
    string(REPLACE ":" ";" parts ${entry})
    list(GET parts 0 name)
    list(GET parts 1 src)
    add_executable(${name} ${src})
    target_link_libraries(${name} PRIVATE grafik_core)
    target_compile_options(${name} PRIVATE ${GRAFIK_WARNINGS} ${GRAFIK_ASSERTS})   # los assert() deben ejecutarse también en Release
    add_test(NAME ${name} COMMAND ${name} WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
endforeach()

# --- Herramientas: capturas y experimentos reproducibles ---------------------------
add_executable(generate_screenshots tests/generate_screenshots.cpp)
target_link_libraries(generate_screenshots PRIVATE grafik_core)

add_executable(run_experiments tools/experiments/run_experiments.cpp)
target_link_libraries(run_experiments PRIVATE grafik_core)

add_executable(voice_eval tools/experiments/voice_eval.cpp)
target_link_libraries(voice_eval PRIVATE grafik_core)

add_executable(viseme_sheet tools/experiments/viseme_sheet.cpp)
target_link_libraries(viseme_sheet PRIVATE grafik_core)

add_executable(avatar_sheet tools/experiments/avatar_sheet.cpp)
target_link_libraries(avatar_sheet PRIVATE grafik_core)

add_executable(sim_diag tools/experiments/sim_diag.cpp)
target_link_libraries(sim_diag PRIVATE grafik_core)

add_executable(door_check tools/experiments/door_check.cpp)
target_link_libraries(door_check PRIVATE grafik_core)
