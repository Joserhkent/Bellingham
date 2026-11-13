#version 330 core
in vec3 vertexColor;
out vec4 FragColor;

uniform bool isSelected;
uniform vec3 tintColor;

void main()
{
    vec3 col = vertexColor;
    if (length(tintColor) > 0.01)
    {
        col *= tintColor;
    }

    if (isSelected)
    {
        col = mix(col, vec3(1.0, 0.85, 0.25), 0.40) + vec3(0.12, 0.10, 0.02);
    }

    FragColor = vec4(col, 1.0);
}
