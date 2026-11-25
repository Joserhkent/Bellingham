#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 2) in vec2 aTexCoords;
layout (location = 6) in ivec4 aBoneIds;
layout (location = 7) in vec4 aWeights;

uniform mat4 lightSpaceMatrix;
uniform mat4 model;

const int MAX_BONES = 100;
uniform mat4 finalBonesMatrices[MAX_BONES];
uniform bool u_HasAnimation;

out vec2 TexCoords;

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
    for (int k = 0; k < u_MorphCount; ++k)
    {
        int texel = (u_MorphTarget[k] * u_MorphVertexCount + gl_VertexID) * 2;
        basePos += texelFetch(u_MorphDeltas, texel).xyz * u_MorphWeight[k];
    }
    TexCoords = aTexCoords;
    vec4 totalPosition = vec4(0.0);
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
            totalPosition += (finalBonesMatrices[aBoneIds[i]] * vec4(basePos, 1.0)) * weight;
            totalWeight += weight;
        }
        if (totalWeight < 0.001)
        {
            totalPosition = vec4(basePos, 1.0);
        }
    }
    else
    {
        totalPosition = vec4(basePos, 1.0);
    }

    gl_Position = lightSpaceMatrix * model * totalPosition;
}
