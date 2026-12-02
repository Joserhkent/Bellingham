#include "DoorSystem.h"
#include <glad/gl.h>
#include <iostream>
#include <fstream>
#include <sstream>
#include <cmath>
#include <algorithm>
#include <map>

namespace
{
    bool isGlassEntrance(const DoorLeaf& leaf)
    {
        return leaf.portalId == "DOOR_P3_INGRESO" || leaf.portalId == "DOOR_P2_HALL_22" || leaf.portalId == "DOOR_P2_HALL_0" ||
               leaf.portalId == "DOOR_P2_HALL_INTERIOR" ||
               leaf.portalId == "DOOR_P1_HALL_0" || leaf.portalId == "DOOR_P1_HALL_22" ||
               leaf.portalId == "DOOR_P1_HALL_INTERIOR" || leaf.portalId == "DOOR_P1_HALL_B6" || leaf.portalId == "DOOR_P2_HALL_B6";
    }

    struct LeafPose
    {
        glm::vec3 direction;
        float yaw;
    };

    LeafPose leafPose(const DoorLeaf& leaf, float angle)
    {
        const float yaw = leaf.initialYaw + angle;
        const glm::vec3 direction = glm::vec3(std::cos(yaw), 0.0f, -std::sin(yaw)) * leaf.sign;
        return { direction, yaw };
    }

    glm::mat4 doorMatrix(const DoorLeaf& leaf)
    {
        const auto pose = leafPose(leaf, leaf.currentAngle);
        glm::mat4 model = glm::translate(glm::mat4(1.0f), leaf.hinge);
        model = glm::rotate(model, pose.yaw, glm::vec3(0.0f, 1.0f, 0.0f));
        return glm::scale(model, glm::vec3(leaf.sign * leaf.width / 0.938f, leaf.height / 2.55f, 1.0f));
    }
}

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
        const auto modelDirectory = modelPath.substr(0, modelPath.find_last_of('/') + 1);
        terraceGateModel = std::make_unique<Model>(modelDirectory + "terrace_gate_leaf.obj");
        secretariaDoorModel = std::make_unique<Model>(modelDirectory + "secretaria_leaf.obj");
        postLabADoorModel = std::make_unique<Model>(modelDirectory + "post_lab_a_segunda_leaf.obj");
        techniciansDoorModel = std::make_unique<Model>(modelDirectory + "tecnicos_leaf.obj");
        mainEntranceModel = std::make_unique<Model>(modelDirectory + "main_entrance_leaf.obj");
        labDoorModel = std::make_unique<Model>(modelDirectory + "lab_c_leaf.obj");
        corridorFrameModel = std::make_unique<Model>(modelDirectory + "corridor_aluminum_leaf.obj");
        labDoorGlassModel = std::make_unique<Model>(modelDirectory + "lab_c_leaf_glass.obj");
        corridorGlassModel = std::make_unique<Model>(modelDirectory + "corridor_glass_leaf.obj");
        corridorFixedGlass = std::make_unique<Model>(modelDirectory + "corridor_fixed_glass.obj");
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
    std::map<std::string, std::string> roomTypes;
    std::ifstream roomsFile(roomsJsonPath);
    if (!roomsFile.is_open())
    {
        roomsFile.open("../" + roomsJsonPath);
    }
    if (roomsFile.is_open())
    {
        std::string line;
        std::string curId = "", curName = "", lastId = "";
        while (std::getline(roomsFile, line))
        {
            size_t typePos = line.find("\"type\": \"");
            if (typePos != std::string::npos && !lastId.empty())
            {
                size_t endPos = line.find("\"", typePos + 9);
                if (endPos != std::string::npos) roomTypes[lastId] = line.substr(typePos + 9, endPos - (typePos + 9));
            }
            size_t idPos = line.find("\"id\": \"");
            if (idPos != std::string::npos)
            {
                size_t endPos = line.find("\"", idPos + 7);
                if (endPos != std::string::npos) lastId = curId = line.substr(idPos + 7, endPos - (idPos + 7));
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
            const glm::vec3 direction = leafPose(l, 0.0f).direction;
            const glm::vec3 tip = l.hinge + direction * l.width;
            const glm::vec3 margin(0.04f, 0.0f, 0.04f);
            const glm::vec3 low = glm::min(l.hinge, tip) - margin;
            const glm::vec3 high = glm::max(l.hinge, tip) + margin + glm::vec3(0.0f, l.height, 0.0f);
            minX = std::min(minX, low.x);
            maxX = std::max(maxX, high.x);
            minY = std::min(minY, low.y);
            maxY = std::max(maxY, high.y);
            minZ = std::min(minZ, low.z);
            maxZ = std::max(maxZ, high.z);
        }
        p.closedMin = glm::vec3(minX, minY, minZ);
        p.closedMax = glm::vec3(maxX, maxY, maxZ);
    }

    // 6. Vano real de cada portal: la bisagra está en un costado, el centro del paso está a medio ancho de la hoja
    for (auto& p : portals)
    {
        glm::vec3 c(0.0f), axis(0.0f);
        float span = 0.0f;
        for (size_t lIdx : p.leafIndices)
        {
            const auto& l = leaves[lIdx];
            const glm::vec3 dir(std::cos(l.initialYaw) * l.sign, 0.0f, -std::sin(l.initialYaw) * l.sign);
            c += l.hinge + dir * (l.width * 0.5f);
            axis = glm::vec3(std::abs(dir.x), 0.0f, std::abs(dir.z));
            span += l.width;
        }
        if (!p.leafIndices.empty()) c /= static_cast<float>(p.leafIndices.size());
        p.doorwayCenter = c;
        p.doorwayAxis = glm::length(axis) > 0.5f ? glm::normalize(axis) : glm::vec3(1, 0, 0);
        p.halfWidth = std::max(0.35f, span * 0.5f);
        const std::string rid = p.id.rfind("DOOR_", 0) == 0 ? p.id.substr(5) : p.id;
        if (roomNames.count(rid)) { p.roomId = rid; p.roomType = roomTypes.count(rid) ? roomTypes[rid] : ""; }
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
        // Submuestrea el barrido de la hoja para que un fotograma largo no salte por encima de un cuerpo.
        if (p.state == DoorState::OPENING || p.state == DoorState::CLOSING)
        {
            const bool closing = p.state == DoorState::CLOSING;
            const float next = glm::clamp(p.animProgress + (closing ? -1.0f : 1.0f) * dt * animSpeed, 0.0f, 1.0f);
            const float eased = next * next * (3.0f - 2.0f * next);
            bool blocked = false;
            for (size_t index : p.leafIndices)
            {
                const DoorLeaf& leaf = leaves[index];
                const float target = leaf.targetOpenAngle * eased;
                const int intervals = std::max(1, static_cast<int>(std::ceil(std::abs(target - leaf.currentAngle) / 0.012f)));
                float before = leafBodyGap(leaf, leaf.currentAngle, closing);
                for (int i = 1; i <= intervals; ++i)
                {
                    const float gap = leafBodyGap(leaf, glm::mix(leaf.currentAngle, target, static_cast<float>(i) / intervals), closing);
                    if (gap < 0.03f && gap < before) { blocked = true; break; }
                    before = gap;
                }
                if (blocked) break;
            }
            if (blocked) continue;
            collisionNeedsUpdate = true;
        }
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
    if (collisionNeedsUpdate || collidersDirty || (playerCollision.dynamicColliders.empty() && playerCollision.doorLeaves.empty()))
    {
        updateDynamicColliders(playerCollision);
        collidersDirty = false;
    }
}

float DoorSystem::leafBodyGap(const DoorLeaf& l, float angle, bool includeCloseOnly) const
{
    float gap = 1e9f;
    const auto pose = leafPose(l, angle);
    const glm::vec2 h(l.hinge.x, l.hinge.z);
    const glm::vec2 dir(pose.direction.x, pose.direction.z);
    auto scan = [&](const std::vector<glm::vec3>& list, float radius) {
    for (const auto& b : list)
    {
        if (b.y < l.hinge.y - 0.6f || b.y > l.hinge.y + l.height) continue;   // otro piso
        const glm::vec2 q(b.x, b.z);
        const float u = glm::clamp(glm::dot(q - h, dir), 0.0f, l.width);
        gap = std::min(gap, glm::distance(q, h + dir * u) - radius);   // hoja de ~4 cm: tope a 3 cm
    }
    };
    scan(bodies, bodyRadius);
    if (includeCloseOnly) scan(bodiesCloseOnly, otherBodyRadius);
    return gap;
}

void DoorSystem::updateDynamicColliders(PlayerCollision& playerCollision) const
{
    playerCollision.clearDynamicColliders();
    for (const auto& p : portals)
    {
        // Si el portal está CERRADO, bloquea el vano completo de pared a pared
        if (p.state == DoorState::CLOSED)
            playerCollision.addDynamicCollider(p.closedMin, p.closedMax);
        for (size_t index : p.leafIndices)
        {
            const auto& leaf = leaves[index];
            playerCollision.doorLeaves.push_back({leaf.hinge, leafPose(leaf, leaf.currentAngle).direction,
                                                  leaf.width, leaf.height});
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
    if (p.locked)
    {
        std::cout << "[Puerta] " << p.displayName << " esta bloqueada por orden del operador\n";
        return false;
    }
    p.autoOpened = false;
    if (p.state == DoorState::CLOSED || p.state == DoorState::CLOSING)
    {
        p.policy = DoorPolicy::KeepOpen;      // la dejó abierta alguien: queda abierta
        p.state = DoorState::OPENING;
        std::cout << "[Puerta] ABRIENDO: " << p.displayName << " (" << p.id << ")\n";
        return true;
    }
    else if (p.state == DoorState::OPEN || p.state == DoorState::OPENING)
    {
        p.policy = DoorPolicy::KeepClosed;    // la cerró: se abrirá solo para quien la cruce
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
    return action + "  -  " + p.displayName + (p.usage.empty() ? "" : "  (" + p.usage + ")");
}

const Model& DoorSystem::modelForLeaf(const DoorLeaf& leaf) const
{
    if (corridorFrameModel && isGlassEntrance(leaf))
        return *corridorFrameModel;
    if (labDoorModel && (leaf.portalId == "DOOR_P3_LAB_C" || leaf.portalId == "DOOR_P3_INFO_2" || leaf.portalId == "DOOR_P3_INFO_3" || leaf.portalId == "DOOR_P3_AULA_INFO_5" || leaf.portalId == "DOOR_P3_LAB_A" || leaf.portalId == "DOOR_P3_LAB_A_REPLICA"))
        return *labDoorModel;
    if (secretariaDoorModel && (leaf.portalId == "DOOR_P3_SECRETARIA" || leaf.portalId == "DOOR_P3_POST_LAB_A"))
        return *secretariaDoorModel;
    if (postLabADoorModel && (leaf.portalId == "DOOR_P3_POST_LAB_A_SEGUNDA_1" ||
                              leaf.portalId == "DOOR_P3_POST_LAB_A_SEGUNDA_2" ||
                              leaf.portalId == "DOOR_P3_POST_LAB_A_TERCERA" ||
                              leaf.portalId == "DOOR_P3_POST_LAB_A_CUARTA" ||
                              leaf.portalId == "DOOR_P3_POST_LAB_A_QUINTA"))
        return *postLabADoorModel;
    if (techniciansDoorModel && (leaf.portalId == "DOOR_P3_TECNICOS_1" || leaf.portalId == "DOOR_P3_TECNICOS_2"))
        return *techniciansDoorModel;
    if (mainEntranceModel && (leaf.portalId.rfind("DOOR_P2_FISICA_", 0) == 0 ||
                              leaf.portalId.rfind("DOOR_P1_FISICA_", 0) == 0 ||
                              leaf.portalId == "DOOR_P1_PRINCIPAL" ||
                              leaf.portalId == "DOOR_P3_SECRETARIA_SALA_PROFESORES" ||
                              leaf.portalId == "DOOR_P3_SALA_REUNIONES_PROFESORES" ||
                              leaf.portalId == "DOOR_P3_SEGUNDO_AMBIENTE" ||
                              leaf.portalId == "DOOR_P3_OFICINA_DER_1" ||
                              leaf.portalId == "DOOR_P3_OFICINA_DER_2" ||
                              leaf.portalId == "DOOR_P3_DIRECCION_FACHADA" ||
                              leaf.portalId == "DOOR_P3_DIRECCION_BANO" ||
                              leaf.portalId == "DOOR_P3_DIRECCION_OFICINA"))
        return *mainEntranceModel;
    if (terraceGateModel && leaf.portalId == "DOOR_P3_REJA_TERRAZA")
        return *terraceGateModel;
    return *doorModel;
}

void DoorSystem::draw(const Shader& shader) const
{
    if (!doorModel || leaves.empty())
        return;

    // Configurar material arquitectónico de madera noble (cedro / caoba) con reflejo especular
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
        const bool aluminum = corridorFrameModel && isGlassEntrance(leaf);
        shader.setVec3("material.ambient", aluminum ? glm::vec3(0.62f) : glm::vec3(0.35f, 0.22f, 0.12f));
        shader.setVec3("material.diffuse", aluminum ? glm::vec3(0.82f) : glm::vec3(0.65f, 0.36f, 0.18f));
        shader.setMat4("model", doorMatrix(leaf));
        modelForLeaf(leaf).draw(shader);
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
        shadowShader.setMat4("model", doorMatrix(leaf));
        modelForLeaf(leaf).draw(shadowShader);
    }
    glEnable(GL_CULL_FACE);
}

void DoorSystem::drawGlass(const Shader& shader, const glm::vec3& eye) const
{
    if (!corridorFixedGlass || !corridorGlassModel)
        return;

    const GLboolean blend = glIsEnabled(GL_BLEND);
    const GLboolean cull = glIsEnabled(GL_CULL_FACE);
    GLboolean depthWrite;
    GLint srcRgb, dstRgb, srcAlpha, dstAlpha;
    glGetBooleanv(GL_DEPTH_WRITEMASK, &depthWrite);
    glGetIntegerv(GL_BLEND_SRC_RGB, &srcRgb);
    glGetIntegerv(GL_BLEND_DST_RGB, &dstRgb);
    glGetIntegerv(GL_BLEND_SRC_ALPHA, &srcAlpha);
    glGetIntegerv(GL_BLEND_DST_ALPHA, &dstAlpha);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);

    const auto drawFixed = [&] {
        shader.setMat4("model", glm::mat4(1.0f));
        corridorFixedGlass->draw(shader);
    };
    const auto& bounds = corridorFixedGlass->getAABB();
    const bool fixedBehindLeaves = eye.x > bounds.min.x;
    if (fixedBehindLeaves)
        drawFixed();
    for (const auto& leaf : leaves)
    {
        const Model* glass = isGlassEntrance(leaf) ? corridorGlassModel.get() : nullptr;
        if ((leaf.portalId == "DOOR_P3_LAB_C" || leaf.portalId == "DOOR_P3_INFO_2" || leaf.portalId == "DOOR_P3_INFO_3" || leaf.portalId == "DOOR_P3_AULA_INFO_5" || leaf.portalId == "DOOR_P3_LAB_A" || leaf.portalId == "DOOR_P3_LAB_A_REPLICA"))
            glass = labDoorGlassModel.get();
        if (!glass)
            continue;
        shader.setMat4("model", doorMatrix(leaf));
        glass->draw(shader);
    }
    if (!fixedBehindLeaves)
        drawFixed();

    glDepthMask(depthWrite);
    glBlendFuncSeparate(srcRgb, dstRgb, srcAlpha, dstAlpha);
    if (!blend) glDisable(GL_BLEND);
    if (cull) glEnable(GL_CULL_FACE);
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

namespace
{
    // ¿El tramo ab atraviesa el vano? En el marco de la puerta (u a lo ancho, v a través del muro), el tramo
    // debe cambiar de lado del muro (o terminar en el umbral) y hacerlo dentro del ancho del vano.
    bool segmentCrossesDoorway(const glm::vec3& a, const glm::vec3& b, const DoorPortal& p)
    {
        const glm::vec3 n = glm::normalize(glm::cross(p.doorwayAxis, glm::vec3(0, 1, 0)));
        auto uv = [&](const glm::vec3& q) {
            const glm::vec3 d(q.x - p.doorwayCenter.x, 0.0f, q.z - p.doorwayCenter.z);
            return glm::vec2(glm::dot(d, p.doorwayAxis), glm::dot(d, n));
        };
        const glm::vec2 A = uv(a), B = uv(b);
        constexpr float kThreshold = 0.3f;   // espesor del umbral (muro + holgura)
        float u;
        if ((A.y > kThreshold && B.y < -kThreshold) || (A.y < -kThreshold && B.y > kThreshold) || (A.y * B.y < 0.0f))
            u = A.x + (B.x - A.x) * (A.y / (A.y - B.y));          // punto donde cruza el plano del muro
        else if (std::abs(B.y) < kThreshold) u = B.x;             // la ruta termina en el umbral
        else if (std::abs(A.y) < kThreshold) u = A.x;
        else return false;
        return std::abs(u) < p.halfWidth + 0.1f;
    }
    bool sameLevel(const glm::vec3& agent, const DoorPortal& p) { return std::abs(agent.y - p.doorwayCenter.y) < 1.3f; }
}

bool DoorSystem::blocksAgentStep(const glm::vec3& from, const glm::vec3& to, float radius) const
{
    for (const auto& portal : portals)
    {
        if (!sameLevel(to, portal) && !sameLevel(from, portal)) continue;
        if (portal.state == DoorState::CLOSED)
        {
            // Cerrado: el vano completo actúa como barrera. En movimiento mandan las hojas reales.
            const auto penetration = [&](const glm::vec3& p) {
                return std::min({ p.x - portal.closedMin.x + radius, portal.closedMax.x - p.x + radius,
                                  p.z - portal.closedMin.z + radius, portal.closedMax.z - p.z + radius });
            };
            const float next = penetration(to);
            if (next > 0.0f && next > penetration(from) + 1e-5f) return true;
        }

        for (size_t index : portal.leafIndices)
        {
            const auto& leaf = leaves[index];
            const DoorLeafCollider collider{leaf.hinge, leafPose(leaf, leaf.currentAngle).direction,
                                            leaf.width, leaf.height};
            if (collider.blocksStep(from, to, radius)) return true;
        }
    }
    return false;
}

void DoorSystem::autoOpenForAgents(const std::vector<DoorTraffic>& traffic, float dt, bool holdOpen)
{
    constexpr float kLookAhead = 3.0f;   // metros de ruta por delante: a 1.34 m/s, ~2 s para que termine de abrir
    constexpr float kCloseDelay = 2.0f;  // se cierra 2 s después de que pasó el último
    for (auto& p : portals)
    {
        if (p.locked) continue;
        bool crossing = false;
        for (const auto& t : traffic)
        {
            if (!sameLevel(t.position, p)) continue;
            // a) parado en el umbral: nunca se le cierra encima
            const glm::vec3 d = t.position - p.doorwayCenter;
            const float along = std::abs(glm::dot(d, p.doorwayAxis));
            const float across = std::abs(glm::dot(d, glm::normalize(glm::cross(p.doorwayAxis, glm::vec3(0, 1, 0)))));
            if (along < p.halfWidth + 0.1f && across < 0.6f) { crossing = true; break; }
            // b) su ruta pasa por el vano en los próximos metros
            glm::vec3 prev = t.position;
            float travelled = 0.0f;
            for (const auto& w : t.ahead)
            {
                if (sameLevel(w, p) && segmentCrossesDoorway(prev, w, p)) { crossing = true; break; }
                travelled += glm::distance(glm::vec2(prev.x, prev.z), glm::vec2(w.x, w.z));
                if (travelled > kLookAhead) break;
                prev = w;
            }
            if (crossing) break;
        }
        if (crossing)
        {
            p.autoCloseTimer = kCloseDelay;
            if (p.state == DoorState::CLOSED || p.state == DoorState::CLOSING)
            {
                p.state = DoorState::OPENING;
                p.autoOpened = true;
            }
        }
        else if (p.autoOpened && !holdOpen && p.policy == DoorPolicy::KeepClosed &&
                 (p.state == DoorState::OPEN || p.state == DoorState::OPENING))
        {
            p.autoCloseTimer -= dt;
            if (p.autoCloseTimer <= 0.0f) { p.state = DoorState::CLOSING; p.autoOpened = false; }
        }
    }
}

void DoorSystem::applyOccupancy(const std::map<std::string, int>& occupantsByRoom, unsigned seed)
{
    for (auto& p : portals)
    {
        p.locked = false;
        p.autoOpened = false;
        p.autoCloseTimer = 0.0f;
        // Sorteo reproducible por puerta: misma semilla, mismo pabellón
        unsigned h = seed * 2654435761u;
        for (char ch : p.id) h = (h ^ static_cast<unsigned char>(ch)) * 16777619u;
        const float roll = static_cast<float>(h % 1000u) / 1000.0f;
        if (p.roomId.empty())
        {
            const bool main = p.id.find("PRINCIPAL") != std::string::npos || p.id.find("INGRESO") != std::string::npos ||
                              p.id.find("HALL") != std::string::npos;
            p.policy = main ? DoorPolicy::KeepOpen : DoorPolicy::KeepClosed;
            p.usage = main ? "acceso, abierto en horario" : "acceso secundario";
        }
        else
        {
            const auto it = occupantsByRoom.find(p.roomId);
            const int n = it == occupantsByRoom.end() ? 0 : it->second;
            const bool teaching = p.roomType == "classroom" || p.roomType == "lab" || p.roomType == "physics_lab";
            if (n > 0)
            {
                // Con gente: aula/laboratorio en clase, cerrada; oficina ocupada, a veces entreabierta
                const bool open = !teaching && roll < 0.35f;
                p.policy = open ? DoorPolicy::KeepOpen : DoorPolicy::KeepClosed;
                p.usage = (teaching ? "en clase, " : "ocupada, ") + std::to_string(n) + (n == 1 ? " persona" : " personas");
            }
            else
            {
                const bool open = roll < 0.45f;   // aula libre: unas abiertas, otras cerradas
                p.policy = open ? DoorPolicy::KeepOpen : DoorPolicy::KeepClosed;
                p.usage = "libre";
            }
        }
        if (p.id == "DOOR_P3_SALA_REUNIONES_PROFESORES")
            p.policy = DoorPolicy::KeepClosed;

        const bool wantOpen = p.policy == DoorPolicy::KeepOpen;
        p.state = wantOpen ? DoorState::OPEN : DoorState::CLOSED;
        p.animProgress = wantOpen ? 1.0f : 0.0f;
        for (size_t lIdx : p.leafIndices) leaves[lIdx].currentAngle = wantOpen ? leaves[lIdx].targetOpenAngle : 0.0f;
    }
    collidersDirty = true;
}
