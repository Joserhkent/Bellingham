#include "DoorSystem.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <cmath>
#include <algorithm>
#include <map>

DoorSystem::DoorSystem()
{
}

DoorSystem::~DoorSystem()
{
}

bool DoorSystem::init(const std::string& doorsJsonPath, const std::string& roomsJsonPath)
{
    // 1. Cargar modelo 3D de hoja de puerta reusable
    std::string modelPath = "assets/models/door_leaf.obj";
    std::ifstream testFile(modelPath);
    if (!testFile.is_open())
    {
        modelPath = "../assets/models/door_leaf.obj";
    }
    testFile.close();

    try
    {
        doorModel = std::make_unique<Model>(modelPath);
        std::cout << "[DoorSystem] Modelo de puerta cargado exitosamente: " << modelPath
                  << " (" << doorModel->getMeshCount() << " submallas, "
                  << doorModel->getTotalVertices() << " vertices)\n";
    }
    catch (const std::exception& e)
    {
        std::cerr << "[DoorSystem ERROR] No se pudo cargar el modelo de puerta: " << e.what() << "\n";
    }

    // 2. Cargar nombres descriptivos de aulas desde rooms.json
    std::map<std::string, std::string> roomNames;
    std::ifstream roomsFile(roomsJsonPath);
    if (!roomsFile.is_open())
    {
        roomsFile.open("../" + roomsJsonPath);
    }
    if (roomsFile.is_open())
    {
        std::string line;
        std::string curId = "", curName = "";
        while (std::getline(roomsFile, line))
        {
            size_t idPos = line.find("\"id\": \"");
            if (idPos != std::string::npos)
            {
                size_t endPos = line.find("\"", idPos + 7);
                if (endPos != std::string::npos) curId = line.substr(idPos + 7, endPos - (idPos + 7));
            }
            size_t namePos = line.find("\"name\": \"");
            if (namePos != std::string::npos)
            {
                size_t endPos = line.find("\"", namePos + 9);
                if (endPos != std::string::npos)
                {
                    curName = line.substr(namePos + 9, endPos - (namePos + 9));
                    if (!curId.empty() && !curName.empty())
                    {
                        roomNames[curId] = curName;
                        curId = "";
                        curName = "";
                    }
                }
            }
        }
    }

    // 3. Cargar hojas de puertas desde doors.json
    std::ifstream doorsFile(doorsJsonPath);
    if (!doorsFile.is_open())
    {
        doorsFile.open("../" + doorsJsonPath);
    }
    if (!doorsFile.is_open())
    {
        std::cerr << "[DoorSystem ERROR] No se pudo abrir: " << doorsJsonPath << "\n";
        return false;
    }

    leaves.clear();
    portals.clear();

    std::string line;
    std::string curName = "", curPortalId = "";
    glm::vec3 curHinge(0.0f);
    float curRotZ = 0.0f;
    int curFloor = 1;
    bool hasHinge = false;

    while (std::getline(doorsFile, line))
    {
        size_t namePos = line.find("\"name\": \"");
        if (namePos != std::string::npos)
        {
            size_t endPos = line.find("\"", namePos + 9);
            if (endPos != std::string::npos) curName = line.substr(namePos + 9, endPos - (namePos + 9));
        }

        size_t portalPos = line.find("\"portal_id\": \"");
        if (portalPos != std::string::npos)
        {
            size_t endPos = line.find("\"", portalPos + 14);
            if (endPos != std::string::npos) curPortalId = line.substr(portalPos + 14, endPos - (portalPos + 14));
        }

        size_t floorPos = line.find("\"floor\": ");
        if (floorPos != std::string::npos)
        {
            curFloor = std::atoi(line.c_str() + floorPos + 9);
        }

        size_t rotPos = line.find("\"open_rotation_z\": ");
        if (rotPos != std::string::npos)
        {
            curRotZ = static_cast<float>(std::atof(line.c_str() + rotPos + 19));
        }

        size_t hingePos = line.find("\"hinge_world_blender\": [");
        if (hingePos != std::string::npos)
        {
            float bx, by, bz;
            if (std::sscanf(line.c_str() + hingePos + 24, "%f, %f, %f", &bx, &by, &bz) == 3)
            {
                // Conversión de coordenadas Blender (Z-up) a OpenGL (Y-up, -Z forward):
                // x_gl = x_b, y_gl = z_b, z_gl = -y_b
                curHinge = glm::vec3(bx, bz, -by);
                hasHinge = true;
            }
        }

        if (line.find("}") != std::string::npos && !curName.empty() && hasHinge)
        {
            DoorLeaf leaf;
            leaf.name = curName;
            leaf.portalId = curPortalId.empty() ? curName : curPortalId;
            leaf.floor = curFloor;
            leaf.hinge = curHinge;
            leaf.targetOpenAngle = curRotZ;
            leaf.currentAngle = 0.0f; // CERRADA POR DEFECTO
            leaf.width = 0.938f;
            leaf.height = 2.55f;

            // Determinar orientación / reflejo de la hoja
            if (curName.find("HOJA_2") != std::string::npos)
            {
                leaf.sign = -1.0f;
                leaf.isDouble = true;
            }
            else
            {
                leaf.sign = 1.0f;
                leaf.isDouble = (curName.find("HOJA_1") != std::string::npos);
            }

            leaves.push_back(leaf);

            curName = "";
            curPortalId = "";
            hasHinge = false;
        }
    }

    // 4. Agrupar hojas en Portales (unión lógica de hojas dobles)
    std::map<std::string, size_t> portalMap;
    for (size_t i = 0; i < leaves.size(); ++i)
    {
        const auto& leaf = leaves[i];
        if (portalMap.find(leaf.portalId) == portalMap.end())
        {
            DoorPortal p;
            p.id = leaf.portalId;
            p.floor = leaf.floor;
            p.state = DoorState::CLOSED;
            p.animProgress = 0.0f;
            p.leafIndices.push_back(i);
            p.centerPos = leaf.hinge;

            // Asignar nombre descriptivo legible
            std::string disp = leaf.portalId;
            for (const auto& kv : roomNames)
            {
                if (leaf.portalId.find(kv.first) != std::string::npos || kv.first.find(leaf.portalId.substr(5)) != std::string::npos)
                {
                    disp = kv.second;
                    break;
                }
            }
            // Limpieza de prefijos comunes
            if (disp == leaf.portalId)
            {
                std::string clean = leaf.portalId;
                if (clean.rfind("DOOR_", 0) == 0) clean = clean.substr(5);
                if (clean.rfind("P1_", 0) == 0) clean = "Planta Baja: " + clean.substr(3);
                else if (clean.rfind("P2_", 0) == 0) clean = "Piso 2: " + clean.substr(3);
                else if (clean.rfind("P3_", 0) == 0) clean = "Piso 3: " + clean.substr(3);
                disp = clean;
            }
            p.displayName = disp;

            portalMap[leaf.portalId] = portals.size();
            portals.push_back(p);
        }
        else
        {
            size_t pIdx = portalMap[leaf.portalId];
            portals[pIdx].leafIndices.push_back(i);
            // Centroide del portal
            portals[pIdx].centerPos = (portals[pIdx].centerPos + leaf.hinge) * 0.5f;
        }
    }

    // 5. Calcular cajas de colisión para umbral cerrado
    for (auto& p : portals)
    {
        p.centerPos.y += 1.25f; // Altura media de interacción
        float minX = 999.0f, maxX = -999.0f;
        float minY = 999.0f, maxY = -999.0f;
        float minZ = 999.0f, maxZ = -999.0f;

        for (size_t lIdx : p.leafIndices)
        {
            const auto& l = leaves[lIdx];
            minX = std::min(minX, l.hinge.x - l.width);
            maxX = std::max(maxX, l.hinge.x + l.width);
            minY = std::min(minY, l.hinge.y);
            maxY = std::max(maxY, l.hinge.y + l.height);
            minZ = std::min(minZ, l.hinge.z - 0.20f);
            maxZ = std::max(maxZ, l.hinge.z + 0.20f);
        }
        p.closedMin = glm::vec3(minX, minY, minZ);
        p.closedMax = glm::vec3(maxX, maxY, maxZ);
    }

    std::cout << "[DoorSystem] Inicializadas " << leaves.size() << " hojas de puertas en "
              << portals.size() << " portales interactivos (TODAS CERRADAS POR DEFECTO).\n";

    return !portals.empty();
}

void DoorSystem::update(float dt, const glm::vec3& playerEyePos, const glm::vec3& playerFront, PlayerCollision& playerCollision)
{
    // 1. Cinemática de apertura/cierre con suavizado cúbico easeInOut
    const float animSpeed = 2.4f; // ~0.42 segundos para completar apertura/cierre
    bool collisionNeedsUpdate = false;

    for (auto& p : portals)
    {
        if (p.state == DoorState::OPENING)
        {
            p.animProgress += dt * animSpeed;
            if (p.animProgress >= 1.0f)
            {
                p.animProgress = 1.0f;
                p.state = DoorState::OPEN;
                collisionNeedsUpdate = true;
            }
        }
        else if (p.state == DoorState::CLOSING)
        {
            p.animProgress -= dt * animSpeed;
            if (p.animProgress <= 0.0f)
            {
                p.animProgress = 0.0f;
                p.state = DoorState::CLOSED;
                collisionNeedsUpdate = true;
            }
        }

        // Curva suave cúbica: s(t) = t^2 * (3 - 2t)
        float s = p.animProgress * p.animProgress * (3.0f - 2.0f * p.animProgress);

        for (size_t lIdx : p.leafIndices)
        {
            leaves[lIdx].currentAngle = leaves[lIdx].targetOpenAngle * s;
        }
    }

    // 2. Detección de proximidad y cono visual del jugador para interacción HUD
    hoveredPortalIndex = -1;
    hoveredDistance = 999.0f;
    const float maxInteractDist = 3.0f;

    for (size_t i = 0; i < portals.size(); ++i)
    {
        const auto& p = portals[i];
        float dist = glm::distance(playerEyePos, p.centerPos);
        if (dist <= maxInteractDist && dist < hoveredDistance)
        {
            glm::vec3 toPortal = glm::normalize(p.centerPos - playerEyePos);
            float dotFront = glm::dot(playerFront, toPortal);
            // El jugador debe estar mirando hacia la puerta (ángulo visual < 65 grados)
            if (dotFront > 0.42f)
            {
                hoveredDistance = dist;
                hoveredPortalIndex = static_cast<int>(i);
            }
        }
    }

    // 3. Sincronizar colisionadores dinámicos con el controlador físico del jugador
    if (collisionNeedsUpdate || playerCollision.dynamicColliders.empty())
    {
        updateDynamicColliders(playerCollision);
    }
}

void DoorSystem::updateDynamicColliders(PlayerCollision& playerCollision) const
{
    playerCollision.clearDynamicColliders();
    for (const auto& p : portals)
    {
        // Solo las puertas CERRADAS bloquean el paso físico del jugador
        if (p.state == DoorState::CLOSED)
        {
            playerCollision.addDynamicCollider(p.closedMin, p.closedMax);
        }
    }
}

bool DoorSystem::toggleNearestPortal()
{
    if (hoveredPortalIndex >= 0 && hoveredPortalIndex < static_cast<int>(portals.size()))
    {
        return togglePortal(hoveredPortalIndex);
    }
    return false;
}

bool DoorSystem::togglePortal(int portalIndex)
{
    if (portalIndex < 0 || portalIndex >= static_cast<int>(portals.size()))
        return false;

    auto& p = portals[portalIndex];
    if (p.state == DoorState::CLOSED || p.state == DoorState::CLOSING)
    {
        p.state = DoorState::OPENING;
        std::cout << "[Puerta] ABRIENDO: " << p.displayName << " (" << p.id << ")\n";
        return true;
    }
    else if (p.state == DoorState::OPEN || p.state == DoorState::OPENING)
    {
        p.state = DoorState::CLOSING;
        std::cout << "[Puerta] CERRANDO: " << p.displayName << " (" << p.id << ")\n";
        return true;
    }
    return false;
}

std::string DoorSystem::getHoveredPortalPrompt() const
{
    if (hoveredPortalIndex < 0 || hoveredPortalIndex >= static_cast<int>(portals.size()))
        return "";

    const auto& p = portals[hoveredPortalIndex];
    bool isOpen = (p.state == DoorState::OPEN || p.state == DoorState::OPENING);
    std::string action = isOpen ? "Cerrar Puerta" : "Abrir Puerta";
    return "[ E ]  " + action + "  •  " + p.displayName;
}

void DoorSystem::draw(const Shader& shader) const
{
    if (!doorModel || leaves.empty())
        return;

    for (const auto& leaf : leaves)
    {
        // 1. Matriz de modelo con pivote exacto en la bisagra
        glm::mat4 m(1.0f);
        m = glm::translate(m, leaf.hinge);
        m = glm::rotate(m, leaf.currentAngle, glm::vec3(0.0f, 1.0f, 0.0f));

        // Reflejo en X para la segunda hoja de puertas dobles
        if (leaf.sign < 0.0f)
        {
            m = glm::scale(m, glm::vec3(-1.0f, 1.0f, 1.0f));
        }

        shader.setMat4("model", m);
        shader.setBool("isSelected", false);

        doorModel->draw(shader);
    }
}

void DoorSystem::drawShadow(const Shader& shadowShader) const
{
    if (!doorModel || leaves.empty())
        return;

    for (const auto& leaf : leaves)
    {
        glm::mat4 m(1.0f);
        m = glm::translate(m, leaf.hinge);
        m = glm::rotate(m, leaf.currentAngle, glm::vec3(0.0f, 1.0f, 0.0f));

        if (leaf.sign < 0.0f)
        {
            m = glm::scale(m, glm::vec3(-1.0f, 1.0f, 1.0f));
        }

        shadowShader.setMat4("model", m);
        doorModel->draw(shadowShader);
    }
}
