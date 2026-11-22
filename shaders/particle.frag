#version 330 core
in vec4 vColor;
in vec2 vTexCoord;

out vec4 FragColor;

void main()
{
    // Generación procedural de halo circular suave sin necesidad de texturas externas
    vec2 center = vTexCoord - vec2(0.5);
    float dist = length(center);

    if (dist > 0.5)
    {
        discard;
    }

    // Caída radial cuadrática suave para resplandor y dispersión de luz
    float alpha = smoothstep(0.5, 0.0, dist) * vColor.a;
    FragColor = vec4(vColor.rgb, alpha);
}
