#version 330 core
layout (location = 0) in vec3 aPos;       // Posición del vértice del quad (-0.5 a 0.5)
layout (location = 1) in vec2 aTexCoord;  // Coordenadas UV (0 a 1)
layout (location = 2) in vec3 aOffset;    // Posición mundial de la partícula (instanced)
layout (location = 3) in vec4 aColor;     // Color RGBA de la partícula (instanced)
layout (location = 4) in float aSize;     // Tamaño de la partícula (instanced)

out vec4 vColor;
out vec2 vTexCoord;

uniform mat4 view;
uniform mat4 projection;

void main()
{
    vColor = aColor;
    vTexCoord = aTexCoord;

    // Billboarding esférico en espacio de mundo:
    // Extraer vectores directos Right y Up de la matriz de Vista de la cámara
    vec3 camRight = vec3(view[0][0], view[1][0], view[2][0]);
    vec3 camUp    = vec3(view[0][1], view[1][1], view[2][1]);

    vec3 worldPos = aOffset + (camRight * aPos.x + camUp * aPos.y) * aSize;
    gl_Position = projection * view * vec4(worldPos, 1.0);
}
