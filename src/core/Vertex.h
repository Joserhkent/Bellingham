#pragma once

#include <glm/glm.hpp>

constexpr int MAX_BONE_INFLUENCE = 4;

struct Vertex
{
    glm::vec3 Position{0.0f};
    glm::vec3 Normal{0.0f, 1.0f, 0.0f};
    glm::vec2 TexCoords{0.0f};
    glm::vec3 Color{1.0f};
    glm::vec3 Tangent{1.0f, 0.0f, 0.0f};
    glm::vec3 Bitangent{0.0f, 0.0f, 1.0f};

    // Huesos e influencias para GPU Skeletal Skinning (GLSL location 6 y 7)
    int BoneIDs[MAX_BONE_INFLUENCE]{-1, -1, -1, -1};
    float Weights[MAX_BONE_INFLUENCE]{0.0f, 0.0f, 0.0f, 0.0f};

    void addBoneData(int boneID, float weight)
    {
        if (weight <= 0.0f) return;

        for (int i = 0; i < MAX_BONE_INFLUENCE; ++i)
        {
            if (BoneIDs[i] < 0)
            {
                BoneIDs[i] = boneID;
                Weights[i] = weight;
                return;
            }
        }

        // Si ya hay 4 influencias, reemplazar la menor si el nuevo peso es superior
        int minIdx = 0;
        for (int i = 1; i < MAX_BONE_INFLUENCE; ++i)
        {
            if (Weights[i] < Weights[minIdx]) minIdx = i;
        }
        if (weight > Weights[minIdx])
        {
            BoneIDs[minIdx] = boneID;
            Weights[minIdx] = weight;
        }
    }
};
