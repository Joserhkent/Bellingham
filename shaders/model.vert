#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aTexCoords;
layout (location = 3) in vec3 aColor;
layout (location = 4) in vec3 aTangent;
layout (location = 5) in vec3 aBitangent;
layout (location = 6) in ivec4 aBoneIds;
layout (location = 7) in vec4 aWeights;

out vec3 FragPos;
out vec3 Normal;
out vec2 TexCoords;
out vec3 VertexColor;
out vec4 FragPosLightSpace;
out mat3 TBN;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
uniform mat4 lightSpaceMatrix;

const int MAX_BONES = 100;
uniform mat4 finalBonesMatrices[MAX_BONES];
uniform bool u_HasAnimation;

// Morph targets (visemas): deltas de posición y normal por objetivo y vértice, indexados con gl_VertexID
const int MAX_ACTIVE_MORPHS = 8;
uniform samplerBuffer u_MorphDeltas;
uniform int u_MorphCount;
uniform int u_MorphVertexCount;
uniform int u_MorphTarget[MAX_ACTIVE_MORPHS];
uniform float u_MorphWeight[MAX_ACTIVE_MORPHS];

void main()
{
    vec3 basePos = aPos;
    vec3 baseNormal = aNormal;
    for (int k = 0; k < u_MorphCount; ++k)
    {
        int texel = (u_MorphTarget[k] * u_MorphVertexCount + gl_VertexID) * 2;
        basePos += texelFetch(u_MorphDeltas, texel).xyz * u_MorphWeight[k];
        baseNormal += texelFetch(u_MorphDeltas, texel + 1).xyz * u_MorphWeight[k];
    }
    vec4 totalPosition = vec4(0.0);
    vec3 totalNormal = vec3(0.0);
    vec3 totalTangent = vec3(0.0);

    if (u_HasAnimation)
    {
        float totalWeight = 0.0;
        for (int i = 0; i < 4; ++i)
        {
            if (aBoneIds[i] < 0 || aBoneIds[i] >= MAX_BONES)
                continue;
            float weight = aWeights[i];
            if (weight <= 0.0)
                continue;

            vec4 localPos = finalBonesMatrices[aBoneIds[i]] * vec4(basePos, 1.0);
            totalPosition += localPos * weight;

            mat3 boneMat3 = mat3(finalBonesMatrices[aBoneIds[i]]);
            totalNormal += (boneMat3 * baseNormal) * weight;
            totalTangent += (boneMat3 * aTangent) * weight;
            totalWeight += weight;
        }

        if (totalWeight < 0.001)
        {
            totalPosition = vec4(basePos, 1.0);
            totalNormal = baseNormal;
            totalTangent = aTangent;
        }
    }
    else
    {
        totalPosition = vec4(basePos, 1.0);
        totalNormal = baseNormal;
        totalTangent = aTangent;
    }

    vec4 worldPos = model * totalPosition;
    FragPos = vec3(worldPos);

    // Transformar normales y tangentes con la matriz normal
    mat3 normalMatrix = mat3(transpose(inverse(model)));
    Normal = normalize(normalMatrix * totalNormal);
    TexCoords = aTexCoords;
    VertexColor = aColor;

    // Cálculo y re-ortogonalización de la base TBN (Gram-Schmidt)
    vec3 T = normalize(normalMatrix * totalTangent);
    vec3 N = Normal;
    T = normalize(T - dot(T, N) * N);
    // Signo de la base: las UV reflejadas invierten la bitangente
    float handedness = dot(cross(aNormal, aTangent), aBitangent) < 0.0 ? -1.0 : 1.0;
    vec3 B = cross(N, T) * handedness;
    TBN = mat3(T, B, N);

    FragPosLightSpace = lightSpaceMatrix * vec4(FragPos, 1.0);

    gl_Position = projection * view * worldPos;
}
