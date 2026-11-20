#pragma once

#include <glm/glm.hpp>
#include <string>
#include <vector>

struct BoneInfo
{
    int id{ -1 };
    glm::mat4 offset{ 1.0f }; // Matriz inversa de pose de enlace (Inverse Bind Pose)
};

struct AssimpNodeData
{
    glm::mat4 transformation{ 1.0f };
    std::string name;
    std::vector<AssimpNodeData> children;
};

namespace HumanoidJoints
{
    constexpr int TOTAL_JOINTS = 22;

    constexpr int PELVIS     = 0;
    constexpr int SPINE      = 1;
    constexpr int CHEST      = 2;
    constexpr int NECK       = 3;
    constexpr int HEAD       = 4;
    constexpr int CLAVICLE_L = 5;
    constexpr int UPPERARM_L = 6;
    constexpr int FOREARM_L  = 7;
    constexpr int HAND_L     = 8;
    constexpr int CLAVICLE_R = 9;
    constexpr int UPPERARM_R = 10;
    constexpr int FOREARM_R  = 11;
    constexpr int HAND_R     = 12;
    constexpr int THIGH_L    = 13;
    constexpr int SHIN_L     = 14;
    constexpr int FOOT_L     = 15;
    constexpr int TOE_L      = 16;
    constexpr int THIGH_R    = 17;
    constexpr int SHIN_R     = 18;
    constexpr int FOOT_R     = 19;
    constexpr int TOE_R      = 20;
    constexpr int JAW        = 21;

    inline const char* getName(int id)
    {
        switch (id)
        {
            case PELVIS:     return "Pelvis";
            case SPINE:      return "Spine";
            case CHEST:      return "Chest";
            case NECK:       return "Neck";
            case HEAD:       return "Head";
            case CLAVICLE_L: return "Clavicle_L";
            case UPPERARM_L: return "UpperArm_L";
            case FOREARM_L:  return "Forearm_L";
            case HAND_L:     return "Hand_L";
            case CLAVICLE_R: return "Clavicle_R";
            case UPPERARM_R: return "UpperArm_R";
            case FOREARM_R:  return "Forearm_R";
            case HAND_R:     return "Hand_R";
            case THIGH_L:    return "Thigh_L";
            case SHIN_L:     return "Shin_L";
            case FOOT_L:     return "Foot_L";
            case TOE_L:      return "Toe_L";
            case THIGH_R:    return "Thigh_R";
            case SHIN_R:     return "Shin_R";
            case FOOT_R:     return "Foot_R";
            case TOE_R:      return "Toe_R";
            case JAW:        return "Jaw";
            default:         return "Unknown";
        }
    }
}
