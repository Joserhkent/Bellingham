#version 330 core
in vec3 FragPos;
in vec3 Normal;
in vec2 TexCoords;
in vec3 VertexColor;

out vec4 FragColor;

uniform sampler2D texture_diffuse1;
uniform bool hasTexture;
uniform bool isSelected;
uniform vec3 tintColor;

void main()
{
    // Vector de luz direccional clave para apreciar volumen 3D
    vec3 lightDir = normalize(vec3(0.4, 0.9, 0.6));
    vec3 norm = normalize(Normal);

    // Componente ambiental y difusa básica
    float ambient = 0.40;
    float diff = max(dot(norm, lightDir), 0.0) * 0.60;
    float lighting = ambient + diff;

    vec3 baseColor = VertexColor;
    if (hasTexture)
    {
        baseColor = texture(texture_diffuse1, TexCoords).rgb;
    }
    baseColor *= tintColor;

    vec3 result = baseColor * lighting;

    // Resaltado visual si el objeto está seleccionado mediante Ray Casting
    if (isSelected)
    {
        result = mix(result, vec3(1.0, 0.85, 0.25), 0.40) + vec3(0.12, 0.10, 0.02);
    }

    FragColor = vec4(result, 1.0);
}
