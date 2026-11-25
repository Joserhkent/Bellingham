#version 330 core
in vec2 TexCoords;

uniform sampler2D texture_diffuse1;
uniform bool u_AlphaMask;      // alpha clip: el cabello en tarjetas no debe proyectar sombras rectangulares
uniform float u_AlphaCutoff;

void main()
{
    if (u_AlphaMask && texture(texture_diffuse1, TexCoords).a < u_AlphaCutoff)
        discard;
    // El valor de profundidad gl_FragCoord.z se escribe automáticamente en el framebuffer de profundidad
}
