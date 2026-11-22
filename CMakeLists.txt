cmake_minimum_required(VERSION 3.15)
project(grafiK LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)

add_compile_definitions(GLFW_INCLUDE_NONE)

# Localizar dependencias del sistema
find_package(PkgConfig REQUIRED)
find_package(glfw3 3.3 REQUIRED)
find_package(glm REQUIRED)
find_package(assimp REQUIRED)
pkg_check_modules(IMGUI REQUIRED imgui)

# Archivos fuente del motor y de la interfaz
set(SOURCES
    src/main.cpp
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
    src/core/VoiceSystem.cpp
    src/nav/NavGraph.cpp
    src/nav/Avatar.cpp
    src/anim/Bone.cpp
    src/anim/Animation.cpp
    src/anim/Animator.cpp
    src/anim/HumanoidRig.cpp
    src/sim/SocialForce.cpp
    src/sim/CrowdSimulator.cpp
    src/ui/Inspector.cpp
    src/ui/Gizmo.cpp
    external/glad/src/gl.c
    external/imgui/imgui_impl_glfw.cpp
    external/imgui/imgui_impl_opengl3.cpp
)

add_executable(grafiK ${SOURCES})

# Advertencias estrictas del compilador para asegurar calidad de código
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-Wall -Wextra)
endif()

target_include_directories(grafiK PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/external/glad/include
    ${IMGUI_INCLUDE_DIRS}
    /usr/include/imgui/backends
)

target_link_libraries(grafiK PRIVATE
    glfw
    glm::glm
    assimp
    ${IMGUI_LIBRARIES}
    GL
    ${CMAKE_DL_LIBS}
)

# Test unitario de precisión de Ray Casting
add_executable(test_raycast
    tests/test_raycast_precision.cpp
    src/core/Shader.cpp
    src/core/Transform.cpp
    src/core/CubeMesh.cpp
    src/core/CapsuleMesh.cpp
    src/core/Mesh.cpp
    src/core/BVH.cpp
    src/core/Model.cpp
    src/core/Entity.cpp
    src/anim/Bone.cpp
    src/anim/Animation.cpp
    src/anim/HumanoidRig.cpp
    src/core/stb_image.cpp
    src/core/DoorSystem.cpp
    src/core/ParticleSystem.cpp
    src/nav/NavGraph.cpp
    external/glad/src/gl.c
)
target_include_directories(test_raycast PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/external/glad/include
)
target_link_libraries(test_raycast PRIVATE
    glfw
    glm::glm
    assimp
    GL
    ${CMAKE_DL_LIBS}
)

# Test unitario automatizado para controles del ratón NavMode (Fase 1 / Requisito 12)
add_executable(test_navmode
    tests/test_navmode.cpp
    src/core/Camera.cpp
)
target_include_directories(test_navmode PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)
target_link_libraries(test_navmode PRIVATE
    glm::glm
)

# Test unitario de matemáticas de pipeline, clipping, frustum y gizmos (Fase 2)
add_executable(test_pipeline_math
    tests/test_pipeline_math.cpp
)
target_include_directories(test_pipeline_math PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)
target_link_libraries(test_pipeline_math PRIVATE
    glm::glm
)

# Test unitario de rendimiento y auditoría de BVH (Fase 3)
add_executable(test_bvh_performance
    tests/test_bvh_performance.cpp
    src/core/BVH.cpp
    src/core/Mesh.cpp
    src/core/Model.cpp
    src/anim/Bone.cpp
    src/anim/Animation.cpp
    src/anim/HumanoidRig.cpp
    src/core/Shader.cpp
    src/core/stb_image.cpp
    src/core/DoorSystem.cpp
    external/glad/src/gl.c
)
target_include_directories(test_bvh_performance PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/external/glad/include
)
target_link_libraries(test_bvh_performance PRIVATE
    glfw
    glm::glm
    assimp
    GL
    ${CMAKE_DL_LIBS}
)

# Test unitario headless de suelo y locomoción continua en escaleras (Fase 4 / Requisito 1.b)
add_executable(test_stair_locomotion
    tests/test_stair_locomotion.cpp
    src/core/BVH.cpp
    src/core/Mesh.cpp
    src/core/Model.cpp
    src/core/Entity.cpp
    src/core/Transform.cpp
    src/core/CubeMesh.cpp
    src/core/CapsuleMesh.cpp
    src/core/Shader.cpp
    src/anim/Bone.cpp
    src/anim/Animation.cpp
    src/anim/HumanoidRig.cpp
    src/core/stb_image.cpp
    src/core/DoorSystem.cpp
    external/glad/src/gl.c
)
target_include_directories(test_stair_locomotion PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/external/glad/include
)
target_link_libraries(test_stair_locomotion PRIVATE
    glfw
    glm::glm
    assimp
    GL
    ${CMAKE_DL_LIBS}
)

# Generador automatizado de capturas de pantalla reales (Requisito 9)
add_executable(generate_screenshots
    tests/generate_screenshots.cpp
    src/core/Shader.cpp
    src/core/Camera.cpp
    src/core/Transform.cpp
    src/core/CubeMesh.cpp
    src/core/CapsuleMesh.cpp
    src/core/Mesh.cpp
    src/core/BVH.cpp
    src/core/Model.cpp
    src/core/Entity.cpp
    src/core/ShadowMap.cpp
    src/core/TextureGenerator.cpp
    src/core/stb_image.cpp
    src/core/DoorSystem.cpp
    src/core/ParticleSystem.cpp
    src/nav/NavGraph.cpp
    src/nav/Avatar.cpp
    src/anim/Bone.cpp
    src/anim/Animation.cpp
    src/anim/Animator.cpp
    src/anim/HumanoidRig.cpp
    src/ui/Gizmo.cpp
    external/glad/src/gl.c
)
target_include_directories(generate_screenshots PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/external/glad/include
)
target_link_libraries(generate_screenshots PRIVATE
    glfw
    glm::glm
    assimp
    GL
    ${CMAKE_DL_LIBS}
)

# Test unitario de animación esquelética y GPU Skinning (Fase 4 / Requisitos 4.3 y 4.4)
add_executable(test_skeletal_animation
    tests/test_skeletal_animation.cpp
    src/anim/Bone.cpp
    src/anim/Animation.cpp
    src/anim/Animator.cpp
    src/anim/HumanoidRig.cpp
)
target_include_directories(test_skeletal_animation PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)
target_link_libraries(test_skeletal_animation PRIVATE
    glm::glm
    assimp
)

# Test unitario de carga genérica de avatares GLB/FBX con Assimp y visemas (Fase 4b)
add_executable(test_placeholder_loading
    tests/test_placeholder_loading.cpp
    src/core/Model.cpp
    src/core/Mesh.cpp
    src/core/CubeMesh.cpp
    src/core/BVH.cpp
    src/core/Shader.cpp
    src/core/Transform.cpp
    src/core/stb_image.cpp
    src/core/DoorSystem.cpp
    src/anim/Bone.cpp
    src/anim/Animation.cpp
    src/anim/Animator.cpp
    src/anim/HumanoidRig.cpp
    src/nav/Avatar.cpp
    src/core/Entity.cpp
    external/glad/src/gl.c
)
target_include_directories(test_placeholder_loading PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/external/glad/include
)
target_link_libraries(test_placeholder_loading PRIVATE
    glfw
    glm::glm
    assimp
    GL
    ${CMAKE_DL_LIBS}
)

# Test unitario del Modelo de Fuerzas Sociales y simulación de multitudes (Fase 5)
add_executable(test_social_forces
    tests/test_social_forces.cpp
    src/sim/SocialForce.cpp
    src/sim/CrowdSimulator.cpp
    src/core/CapsuleMesh.cpp
    src/core/CubeMesh.cpp
    src/core/Mesh.cpp
    src/core/BVH.cpp
    src/core/Shader.cpp
    src/core/Transform.cpp
    src/core/Model.cpp
    src/core/Entity.cpp
    src/core/stb_image.cpp
    src/core/DoorSystem.cpp
    src/anim/Bone.cpp
    src/anim/Animation.cpp
    src/anim/Animator.cpp
    src/anim/HumanoidRig.cpp
    src/nav/NavGraph.cpp
    src/nav/Avatar.cpp
    external/glad/src/gl.c
)
target_include_directories(test_social_forces PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/external/glad/include
)
target_link_libraries(test_social_forces PRIVATE
    glfw
    glm::glm
    assimp
    GL
    ${CMAKE_DL_LIBS}
)

# Copiar recursos (shaders y assets) al directorio de compilación
file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/shaders DESTINATION ${CMAKE_CURRENT_BINARY_DIR})
file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/assets DESTINATION ${CMAKE_CURRENT_BINARY_DIR})

add_custom_command(TARGET grafiK POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders
    ${CMAKE_CURRENT_BINARY_DIR}/shaders
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${CMAKE_CURRENT_SOURCE_DIR}/assets
    ${CMAKE_CURRENT_BINARY_DIR}/assets
    COMMENT "Sincronizando shaders y assets con la carpeta de compilacion"
)
