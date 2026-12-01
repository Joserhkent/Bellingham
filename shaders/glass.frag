#version 330 core
in vec3 worldPosition;
in vec3 worldNormal;
uniform vec3 viewPos;
out vec4 FragColor;

void main()
{
    vec3 normal = normalize(worldNormal);
    vec3 viewDirection = normalize(viewPos - worldPosition);
    float facing = abs(dot(normal, viewDirection));
    float reflection = pow(1.0 - clamp(facing, 0.0, 1.0), 4.0);
    vec3 reflected = reflect(-viewDirection, gl_FrontFacing ? normal : -normal);
    float sky = smoothstep(-0.3, 0.9, reflected.y);
    vec3 tint = mix(vec3(0.36, 0.43, 0.48), vec3(0.79, 0.85, 0.91), sky);
    FragColor = vec4(tint, mix(0.13, 0.38, reflection));
}
