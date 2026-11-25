#include "DoorSystem.h"
#include <glad/gl.h>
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

    std::stringstream buffer;
    buffer << doorsFile.rdbuf();
    std::string content = buffer.str();

    size_t pos = 0;
    while ((pos = content.find('{', pos)) != std::string::npos)
    {
        size_t endObj = content.find('}', pos);
        if (endObj == std::string::npos) break;
        std::string objStr = content.substr(pos, endObj - pos + 1);

        std::string curName = "";
        std::string curPortalId = "";
        int curFloor = 1;
        float curRotZ = 0.0f;
        glm::vec3 curHinge(0.0f);
        bool hasHinge = false;

        float curWidth = 0.938f;
        float curHeight = 2.55f;
        float curInitialYaw = 0.0f;
        float curSign = 1.0f;
        bool hasSign = false;

        // width
        size_t widthPos = objStr.find("\"width\":");
        if (widthPos != std::string::npos)
        {
            curWidth = static_cast<float>(std::atof(objStr.c_str() + widthPos + 8));
        }

        // height
        size_t heightPos = objStr.find("\"height\":");
        if (heightPos != std::string::npos)
        {
            curHeight = static_cast<float>(std::atof(objStr.c_str() + heightPos + 9));
        }

        // initial_yaw
        size_t yawPos = objStr.find("\"initial_yaw\":");
        if (yawPos != std::string::npos)
        {
            curInitialYaw = static_cast<float>(std::atof(objStr.c_str() + yawPos + 14));
        }

        // sign
        size_t signPos = objStr.find("\"sign\":");
        if (signPos != std::string::npos)
        {
            curSign = static_cast<float>(std::atof(objStr.c_str() + signPos + 7));
            hasSign = true;
        }

        // name
        size_t namePos = objStr.find("\"name\":");
        if (namePos != std::string::npos)
        {
            size_t q1 = objStr.find('"', namePos + 7);
            if (q1 != std::string::npos)
            {
                size_t q2 = objStr.find('"', q1 + 1);
                if (q2 != std::string::npos) curName = objStr.substr(q1 + 1, q2 - q1 - 1);
            }
        }

        // portal_id
        size_t portalPos = objStr.find("\"portal_id\":");
        if (portalPos != std::string::npos)
        {
            size_t q1 = objStr.find('"', portalPos + 12);
            if (q1 != std::string::npos)
            {
                size_t q2 = objStr.find('"', q1 + 1);
                if (q2 != std::string::npos) curPortalId = objStr.substr(q1 + 1, q2 - q1 - 1);
            }
        }

        // floor
        size_t floorPos = objStr.find("\"floor\":");
        if (floorPos != std::string::npos)
        {
            curFloor = std::atoi(objStr.c_str() + floorPos + 8);
        }

        // open_rotation_z
        size_t rotPos = objStr.find("\"open_rotation_z\":");
        if (rotPos != std::string::npos)
        {
            curRotZ = static_cast<float>(std::atof(objStr.c_str() + rotPos + 18));
        }

        // hinge_world_blender: [ x, y, z ] (soporte multilínea)
        size_t hingePos = objStr.find("\"hinge_world_blender\":");
        if (hingePos != std::string::npos)
        {
            size_t bOpen = objStr.find('[', hingePos);
            size_t bClose = objStr.find(']', bOpen);
            if (bOpen != std::string::npos && bClose != std::string::npos)
            {
                std::string arrStr = objStr.substr(bOpen + 1, bClose - bOpen - 1);
                for (char& c : arrStr) if (c == ',' || c == '\n' || c == '\r') c = ' ';
                std::stringstream ss(arrStr);
                float bx = 0.0f, by = 0.0f, bz = 0.0f;
                if (ss >> bx >> by >> bz)
                {
                    // Conversión Blender Z-up a OpenGL Y-up (-Z forward):
                    // x_gl = bx, y_gl = bz, z_gl = -by
                    curHinge = glm::vec3(bx, bz, -by);
                    hasHinge = true;
                }
            }
        }

        if (!curName.empty() && hasHinge)
        {
            DoorLeaf leaf;
            leaf.name = curName;
            leaf.portalId = curPortalId.empty() ? curName : curPortalId;
            leaf.floor = curFloor;
            leaf.hinge = curHinge;
            leaf.targetOpenAngle = curRotZ;
            leaf.currentAngle = 0.0f; // CERRADA POR DEFECTO
            leaf.width = (curWidth > 0.05f) ? curWidth : 0.938f;
            leaf.height = (curHeight > 0.05f) ? curHeight : 2.55f;
            leaf.initialYaw = curInitialYaw;

            // Determinar orientación / reflejo de la hoja
            if (hasSign)
            {
                leaf.sign = curSign;
                leaf.isDouble = (curName.find("HOJA_1") != std::string::npos || curName.find("HOJA_2") != std::string::npos || curName.find("REJA") != std::string::npos);
            }
            else if (curName.find("HOJA_2") != std::string::npos)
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
        }

        pos = endObj + 1;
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
            if (l.initialYaw > 1.0f) // Puerta orientada en eje Z
            {
                minX = std::min(minX, l.hinge.x - 0.25f);
                maxX = std::max(maxX, l.hinge.x + 0.25f);
                minY = std::min(minY, l.hinge.y);
                maxY = std::max(maxY, l.hinge.y + l.height);
                minZ = std::min(minZ, l.hinge.z - l.width);
                maxZ = std::max(maxZ, l.hinge.z + l.width);
            }
            else // Puerta orientada en eje X
            {
                minX = std::min(minX, l.hinge.x - l.width);
                maxX = std::max(maxX, l.hinge.x + l.width);
                minY = std::min(minY, l.hinge.y);
                maxY = std::max(maxY, l.hinge.y + l.height);
                minZ = std::min(minZ, l.hinge.z - 0.25f);
                maxZ = std::max(maxZ, l.hinge.z + 0.25f);
            }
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
    const float maxInteractDist = 3.6f;

    for (size_t i = 0; i < portals.size(); ++i)
    {
        const auto& p = portals[i];
        float dist = glm::distance(playerEyePos, p.centerPos);
        if (dist <= maxInteractDist && dist < hoveredDistance)
        {
            glm::vec3 toPortal = glm::normalize(p.centerPos - playerEyePos);
            float dotFront = glm::dot(playerFront, toPortal);
            // El jugador puede interactuar de frente (cono amplio) o al estar cerca del marco
            if (dotFront > 0.20f || dist < 1.8f)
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
        // Si el portal está CERRADO, bloquea el vano completo de pared a pared
        if (p.state == DoorState::CLOSED)
        {
            playerCollision.addDynamicCollider(p.closedMin, p.closedMax);
        }
        else if (p.state == DoorState::OPEN)
        {
            // Puerta ABIERTA: El vano central queda COMPLETAMENTE DESPEJADO para permitir
            // el paso fluido del jugador y los 40 agentes sin quedar atrapados.
            // Se coloca un colisionador fino (0.05m) plegado contra la pared para la hoja abatida.
            for (size_t lIdx : p.leafIndices)
            {
                const auto& l = leaves[lIdx];
                float totalAngle = l.initialYaw + l.currentAngle;
                glm::vec3 dir = glm::vec3(std::cos(totalAngle) * l.sign, 0.0f, -std::sin(totalAngle) * l.sign);
                glm::vec3 tip = l.hinge + dir * l.width;

                glm::vec3 cMin = glm::min(l.hinge, tip) - glm::vec3(0.04f, 0.0f, 0.04f);
                glm::vec3 cMax = glm::max(l.hinge, tip) + glm::vec3(0.04f, l.height, 0.04f);
                playerCollision.addDynamicCollider(cMin, cMax);
            }
        }
        // En transición (OPENING / CLOSING): no generamos cajas AABB diagonales sobredimensionadas
        // que atrapen al jugador en su posición al interactuar con [E].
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
    if (p.locked)
    {
        std::cout << "[Puerta] " << p.displayName << " esta bloqueada por orden del operador\n";
        return false;
    }
    p.autoOpened = false;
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
    if (p.locked) return "Bloqueada  -  " + p.displayName;
    std::string action = isOpen ? "Cerrar puerta" : "Abrir puerta";
    return action + "  -  " + p.displayName;
}

void DoorSystem::draw(const Shader& shader) const
{
    if (!doorModel || leaves.empty())
        return;

    // Configurar material arquitectónico de madera noble (cedro / caoba) con reflejo especular
    shader.setVec3("material.ambient", glm::vec3(0.35f, 0.22f, 0.12f));
    shader.setVec3("material.diffuse", glm::vec3(0.65f, 0.36f, 0.18f));
    shader.setVec3("material.specular", glm::vec3(0.40f, 0.38f, 0.35f));
    shader.setFloat("material.shininess", 32.0f);
    shader.setVec3("tintColor", glm::vec3(1.0f));
    shader.setBool("hasTexture", false);
    shader.setBool("hasSpecularMap", false);
    shader.setBool("hasNormalMap", false);
    shader.setBool("hasRoughnessMap", false);
    shader.setBool("isSelected", false);

    glDisable(GL_CULL_FACE);
    for (const auto& leaf : leaves)
    {
        // 1. Matriz de modelo con pivote exacto en la bisagra y orientación inicial (eje X o eje Z)
        glm::mat4 m(1.0f);
        m = glm::translate(m, leaf.hinge);
        m = glm::rotate(m, leaf.initialYaw + leaf.currentAngle, glm::vec3(0.0f, 1.0f, 0.0f));

        // Reflejo en X para la segunda hoja de puertas dobles
        if (leaf.sign < 0.0f)
        {
            m = glm::scale(m, glm::vec3(-1.0f, 1.0f, 1.0f));
        }

        // Escalar la malla paramétricamente al ancho y alto exacto del marco
        m = glm::scale(m, glm::vec3(leaf.width / 0.938f, leaf.height / 2.55f, 1.0f));

        shader.setMat4("model", m);
        doorModel->draw(shader);
    }
    glEnable(GL_CULL_FACE);
}

void DoorSystem::drawShadow(const Shader& shadowShader) const
{
    if (!doorModel || leaves.empty())
        return;

    glDisable(GL_CULL_FACE);
    for (const auto& leaf : leaves)
    {
        glm::mat4 m(1.0f);
        m = glm::translate(m, leaf.hinge);
        m = glm::rotate(m, leaf.initialYaw + leaf.currentAngle, glm::vec3(0.0f, 1.0f, 0.0f));

        if (leaf.sign < 0.0f)
        {
            m = glm::scale(m, glm::vec3(-1.0f, 1.0f, 1.0f));
        }

        m = glm::scale(m, glm::vec3(leaf.width / 0.938f, leaf.height / 2.55f, 1.0f));

        shadowShader.setMat4("model", m);
        doorModel->draw(shadowShader);
    }
    glEnable(GL_CULL_FACE);
}

int DoorSystem::findPortal(const std::string& portalId) const
{
    for (size_t i = 0; i < portals.size(); ++i)
        if (portals[i].id == portalId) return static_cast<int>(i);
    return -1;
}

bool DoorSystem::setPortalLocked(const std::string& portalId, bool locked)
{
    const int i = findPortal(portalId);
    if (i < 0) return false;
    auto& p = portals[i];
    p.locked = locked;
    if (locked && (p.state == DoorState::OPEN || p.state == DoorState::OPENING)) p.state = DoorState::CLOSING;
    return true;
}

void DoorSystem::autoOpenForAgents(const std::vector<glm::vec3>& agentPositions, float dt, float radius, bool holdOpen)
{
    for (auto& p : portals)
    {
        if (p.locked) continue;
        bool near = false;
        for (const auto& a : agentPositions)
        {
            const glm::vec3 d = a - p.centerPos;
            if (std::abs(a.y - (p.centerPos.y - 1.2f)) < 1.6f && d.x * d.x + d.z * d.z < radius * radius) { near = true; break; }
        }
        if (near)
        {
            p.autoCloseTimer = 3.0f;
            if (p.state == DoorState::CLOSED || p.state == DoorState::CLOSING)
            {
                p.state = DoorState::OPENING;
                p.autoOpened = true;
            }
        }
        else if (p.autoOpened && !holdOpen && (p.state == DoorState::OPEN || p.state == DoorState::OPENING))
        {
            p.autoCloseTimer -= dt;
            if (p.autoCloseTimer <= 0.0f) { p.state = DoorState::CLOSING; p.autoOpened = false; }
        }
    }
}
