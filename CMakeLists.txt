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
pkg_check_modules(IMGUI REQUIRED imgui)

# Archivos fuente del motor y de la interfaz
set(SOURCES
    src/main.cpp
    src/core/Shader.cpp
    src/core/Camera.cpp
    src/core/Transform.cpp
    src/core/CubeMesh.cpp
    src/ui/Inspector.cpp
    external/glad/src/gl.c
    external/imgui/imgui_impl_glfw.cpp
    external/imgui/imgui_impl_opengl3.cpp
)

add_executable(grafiK ${SOURCES})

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
    ${IMGUI_LIBRARIES}
    GL
    ${CMAKE_DL_LIBS}
)

# Copiar shaders a la carpeta de salida
file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/shaders DESTINATION ${CMAKE_CURRENT_BINARY_DIR})
