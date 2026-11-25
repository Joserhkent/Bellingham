cmake_minimum_required(VERSION 3.15)
project(grafiK LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

add_compile_definitions(GLFW_INCLUDE_NONE)

find_package(PkgConfig REQUIRED)
find_package(Threads REQUIRED)
find_package(glfw3 3.3 REQUIRED)
find_package(glm REQUIRED)
find_package(assimp REQUIRED)
find_package(nlohmann_json 3.10 REQUIRED)
find_package(CURL REQUIRED)
pkg_check_modules(IMGUI REQUIRED imgui)

find_path(ESPEAKNG_INCLUDE_DIR espeak-ng/speak_lib.h REQUIRED)
find_library(ESPEAKNG_LIBRARY NAMES espeak-ng REQUIRED)

# --- whisper.cpp (STT local, submódulo fijado en v1.9.5) -----------------------
if(NOT EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/external/whisper.cpp/CMakeLists.txt)
    message(FATAL_ERROR "Falta external/whisper.cpp. Ejecute: git submodule update --init --recursive")
endif()
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(WHISPER_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(WHISPER_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(WHISPER_BUILD_SERVER OFF CACHE BOOL "" FORCE)
set(WHISPER_ALL_WARNINGS OFF CACHE BOOL "" FORCE)
add_subdirectory(external/whisper.cpp EXCLUDE_FROM_ALL)

set(GRAFIK_WARNINGS -Wall -Wextra)

# --- Núcleo del motor (compartido por la aplicación, las pruebas y las herramientas) ---
add_library(grafik_core STATIC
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
    ${ESPEAKNG_INCLUDE_DIR}
)
target_compile_definitions(grafik_core PUBLIC GRAFIK_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(grafik_core PUBLIC
    glfw
    glm::glm
    assimp
    nlohmann_json::nlohmann_json
    CURL::libcurl
    whisper
    ${ESPEAKNG_LIBRARY}
    Threads::Threads
    GL
    ${CMAKE_DL_LIBS}
    m
)
target_compile_options(grafik_core PRIVATE $<$<COMPILE_LANGUAGE:CXX>:${GRAFIK_WARNINGS}>)

# --- Aplicación principal ---------------------------------------------------------
add_executable(grafiK
    src/main.cpp
    src/app/CaptureTour.cpp
    src/app/GameHUD.cpp
    src/app/InputController.cpp
    src/app/SceneRenderer.cpp
    src/app/TeamControl.cpp
    src/ui/Inspector.cpp
    src/ui/VoicePanel.cpp
    external/imgui/imgui_impl_glfw.cpp
    external/imgui/imgui_impl_opengl3.cpp
)
target_include_directories(grafiK PRIVATE ${IMGUI_INCLUDE_DIRS} /usr/include/imgui/backends)
target_link_libraries(grafiK PRIVATE grafik_core ${IMGUI_LIBRARIES})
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
    target_compile_options(${name} PRIVATE ${GRAFIK_WARNINGS} -UNDEBUG)   # los assert() deben ejecutarse también en Release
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
