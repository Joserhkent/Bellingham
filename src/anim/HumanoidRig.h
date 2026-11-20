#pragma once

#include <vector>
#include <unordered_map>
#include <memory>
#include <glm/glm.hpp>
#include "AnimData.h"
#include "../core/Vertex.h"

class HumanoidRig
{
public:
    // Retorna la jerarquía completa de nodos de los 22 huesos
    static AssimpNodeData createHumanoidHierarchy();

    // Retorna el mapa de BoneInfo con las matrices de offset (Inverse Bind Pose)
    static std::unordered_map<std::string, BoneInfo> createBoneInfoMap();

    // Posición de enlace local de cada articulación respecto a su hueso padre
    static glm::vec3 getRestLocalPosition(int jointId);

    // Posición global de enlace de cada articulación en espacio modelo
    static glm::vec3 getRestGlobalPosition(int jointId);

    // Asigna pesos de skinning suaves a una malla humanoide anatómica
    static void skinHumanoidVertices(std::vector<Vertex>& vertices);
};
