#include "CrowdSimulator.h"
#include "../nav/Avatar.h"
#include <algorithm>
#include <random>
#include <cmath>

CrowdSimulator::CrowdSimulator()
    : m_BackgroundAgentCount(35)
{
    m_AgentMesh = std::make_unique<CapsuleMesh>(0.25f, 1.75f, 16, 8);
}

CrowdSimulator::~CrowdSimulator() = default;

void CrowdSimulator::init(NavGraph* navGraph, int backgroundAgentCount)
{
    m_NavGraph = navGraph;
    m_BackgroundAgentCount = std::clamp(backgroundAgentCount, 10, 80);
    initPabellonObstacles();
    spawnAgents();
}

void CrowdSimulator::setBackgroundAgentCount(int count)
{
    m_BackgroundAgentCount = std::clamp(count, 10, 80);
    spawnAgents();
}

void CrowdSimulator::initPabellonObstacles()
{
    m_WallAABBs.clear();

    // Muros arquitectónicos del Pabellón de Informática (Piso 3 y Escaleras)
    const float yP3 = 6.0f;

    // Paredes del pasillo central (z = -1.3 m y z = +1.3 m)
    // Pared norte (segmentos entre puertas de laboratorios)
    m_WallAABBs.emplace_back(glm::vec3(-35.0f, yP3 - 0.2f, -1.6f), glm::vec3(-16.0f, yP3 + 3.0f, -1.2f));
    m_WallAABBs.emplace_back(glm::vec3(-13.5f, yP3 - 0.2f, -1.6f), glm::vec3(-2.5f, yP3 + 3.0f, -1.2f));
    m_WallAABBs.emplace_back(glm::vec3(0.5f, yP3 - 0.2f, -1.6f), glm::vec3(14.0f, yP3 + 3.0f, -1.2f));
    m_WallAABBs.emplace_back(glm::vec3(17.5f, yP3 - 0.2f, -1.6f), glm::vec3(35.0f, yP3 + 3.0f, -1.2f));

    // Pared sur (segmentos entre puertas de oficinas y aulas)
    m_WallAABBs.emplace_back(glm::vec3(-35.0f, yP3 - 0.2f, 1.2f), glm::vec3(-19.5f, yP3 + 3.0f, 1.6f));
    m_WallAABBs.emplace_back(glm::vec3(-16.5f, yP3 - 0.2f, 1.2f), glm::vec3(-6.5f, yP3 + 3.0f, 1.6f));
    m_WallAABBs.emplace_back(glm::vec3(-3.8f, yP3 - 0.2f, 1.2f), glm::vec3(13.2f, yP3 + 3.0f, 1.6f));
    m_WallAABBs.emplace_back(glm::vec3(16.0f, yP3 - 0.2f, 1.2f), glm::vec3(35.0f, yP3 + 3.0f, 1.6f));

    // Muros perimetrales exteriores del piso 3
    m_WallAABBs.emplace_back(glm::vec3(-35.5f, yP3 - 0.2f, -12.0f), glm::vec3(-34.5f, yP3 + 3.0f, 12.0f)); // Extremo Oeste
    m_WallAABBs.emplace_back(glm::vec3(34.5f, yP3 - 0.2f, -12.0f), glm::vec3(35.5f, yP3 + 3.0f, 12.0f));  // Extremo Este
    m_WallAABBs.emplace_back(glm::vec3(-35.0f, yP3 - 0.2f, -11.8f), glm::vec3(35.0f, yP3 + 3.0f, -11.3f)); // Fachada Norte
    m_WallAABBs.emplace_back(glm::vec3(-35.0f, yP3 - 0.2f, 11.3f), glm::vec3(35.0f, yP3 + 3.0f, 11.8f));   // Fachada Sur

    // Barandillas centrales de escaleras (separación entre tramo de subida y bajada)
    m_WallAABBs.emplace_back(glm::vec3(-32.5f, 0.0f, -0.15f), glm::vec3(-31.5f, yP3 + 1.2f, 0.15f)); // Escalera Oeste
    m_WallAABBs.emplace_back(glm::vec3(31.5f, 0.0f, -0.15f), glm::vec3(32.5f, yP3 + 1.2f, 0.15f));  // Escalera Este
}

void CrowdSimulator::spawnAgents()
{
    m_Agents.clear();
    m_SimulationTime = 0.0f;
    m_IsEvacuating = false;

    if (!m_NavGraph) return;

    // 1. Crear los 5 agentes del Equipo (Integrantes)
    struct TeamSpec {
        std::string name;
        glm::vec3 color;
        float speed;
        float reaction;
        int startNode;
        int exitNode;
        std::string exitName;
    };

    std::vector<TeamSpec> team = {
        { "Joserh Kent (Líder)", glm::vec3(0.10f, 0.85f, 0.70f), 3.2f, 0.4f, 19, 35, "Zona Segura Oeste (PB)" },
        { "Jean Pierre",        glm::vec3(0.95f, 0.55f, 0.15f), 2.9f, 0.9f, 15, 35, "Zona Segura Oeste (PB)" },
        { "Joaquin Charcape",   glm::vec3(0.85f, 0.30f, 0.85f), 2.7f, 1.4f, 17, 45, "Zona Segura Este (PB)" },
        { "Alex Velasquez",     glm::vec3(0.35f, 0.90f, 0.20f), 3.0f, 1.8f, 21, 35, "Zona Segura Oeste (PB)" },
        { "Arnold Vasquez",     glm::vec3(0.95f, 0.85f, 0.20f), 2.6f, 2.2f, 25, 45, "Zona Segura Este (PB)" }
    };

    int agentIdCounter = 0;
    for (const auto& ts : team)
    {
        CrowdAgent ag;
        ag.id = agentIdCounter++;
        ag.name = ts.name;
        ag.isTeamMember = true;
        ag.mobility = MobilityProfile::NORMAL;
        ag.mass = 72.0f;
        ag.radius = 0.25f;
        ag.desiredSpeed = ts.speed;
        ag.reactionDelay = ts.reaction;
        ag.color = ts.color;
        ag.exitName = ts.exitName;

        auto pathNodes = m_NavGraph->findPathAStar(ts.startNode, ts.exitNode);
        ag.path = m_NavGraph->getPathWaypoints(pathNodes);
        if (!ag.path.empty())
        {
            ag.position = ag.path[0];
            ag.currentWaypointIndex = 1;
        }
        m_Agents.push_back(ag);
    }

    // 2. Crear los N agentes de fondo configurables
    // Semilla determinista para reproducibilidad experimental
    std::mt19937 rng(42);
    std::uniform_real_distribution<float> jitterDist(-1.8f, 1.8f);
    std::uniform_real_distribution<float> speedDist(1.20f, 1.45f);
    std::uniform_real_distribution<float> reactionDist(0.4f, 2.5f);
    std::uniform_real_distribution<float> probDist(0.0f, 1.0f);

    // Nodos de origen de Piso 3: Lab 1 (15), Lab 2 (17), Lab 3 (19), Servidores (21), Docentes (23), Aula Grados (25)
    std::vector<int> roomNodes = { 15, 17, 19, 21, 23, 25, 2, 4, 6, 8, 10 };

    for (int i = 0; i < m_BackgroundAgentCount; ++i)
    {
        CrowdAgent ag;
        ag.id = agentIdCounter++;
        ag.isTeamMember = false;

        // ~20% con perfil de movilidad reducida (lesionados, movilidad asistida)
        bool isReduced = (probDist(rng) < 0.20f);
        if (isReduced)
        {
            ag.mobility = MobilityProfile::REDUCED;
            ag.desiredSpeed = 0.65f + 0.10f * probDist(rng);
            ag.radius = 0.35f; // Mayor espacio personal requerido
            ag.reactionDelay = 1.8f + reactionDist(rng);
            ag.color = glm::vec3(0.95f, 0.40f, 0.15f); // Naranja de advertencia
            ag.name = "Persona Movilidad Reducida #" + std::to_string(i + 1);
        }
        else
        {
            ag.mobility = MobilityProfile::NORMAL;
            ag.desiredSpeed = speedDist(rng);
            ag.radius = 0.25f;
            ag.reactionDelay = reactionDist(rng);
            ag.color = glm::vec3(0.20f, 0.60f, 0.85f); // Azul estándar
            ag.name = "Estudiante UNT #" + std::to_string(i + 1);
        }

        // Selección de nodo de origen
        int startNode = roomNodes[i % roomNodes.size()];
        // Dirigir hacia la salida más cercana (Oeste=35 o Este=45)
        int exitNode = (startNode <= 6 || startNode == 15 || startNode == 21) ? 35 : 45;
        ag.exitName = (exitNode == 35) ? "Zona Segura Oeste (PB)" : "Zona Segura Este (PB)";

        auto pathNodes = m_NavGraph->findPathAStar(startNode, exitNode);
        ag.path = m_NavGraph->getPathWaypoints(pathNodes);
        if (!ag.path.empty())
        {
            // Dispersión espacial aleatoria inicial dentro de la sala
            glm::vec3 spawnPos = ag.path[0];
            spawnPos.x += jitterDist(rng);
            spawnPos.z += jitterDist(rng);
            ag.position = spawnPos;
            ag.currentWaypointIndex = 1;
        }

        m_Agents.push_back(ag);
    }
}

void CrowdSimulator::startEvacuation()
{
    m_IsEvacuating = true;
    m_SimulationTime = 0.0f;
    for (auto& ag : m_Agents)
    {
        ag.activeTimer = 0.0f;
        ag.isEvacuated = false;
        ag.isTrapped = false;
        ag.trappedTimer = 0.0f;
    }
}

void CrowdSimulator::resetSimulation()
{
    spawnAgents();
}

void CrowdSimulator::update(float deltaTime)
{
    if (!m_IsEvacuating || m_Agents.empty()) return;

    m_SimulationTime += deltaTime;

    // Sub-paso fijo de simulación física (50 Hz / dt = 0.02 s) para estabilidad numérica estricta
    const float fixedDt = 0.02f;
    float accumulator = deltaTime;

    while (accumulator > 1e-4f)
    {
        float dt = std::min(accumulator, fixedDt);
        accumulator -= dt;

        // 1. Actualizar dirección deseada y timers de reacción
        for (auto& ag : m_Agents)
        {
            if (ag.isEvacuated) continue;

            ag.activeTimer += dt;
            if (ag.activeTimer < ag.reactionDelay)
            {
                // Aún en tiempo de alerta / reacción previa
                ag.desiredDirection = glm::vec3(0.0f);
                continue;
            }

            if (ag.currentWaypointIndex < ag.path.size())
            {
                glm::vec3 targetWp = ag.path[ag.currentWaypointIndex];
                glm::vec3 toTarget = targetWp - ag.position;
                toTarget.y = 0.0f;

                float distToWp = glm::length(toTarget);
                if (distToWp < 0.45f)
                {
                    // Waypoint alcanzado, avanzar al siguiente
                    ag.currentWaypointIndex++;
                    if (ag.currentWaypointIndex < ag.path.size())
                    {
                        targetWp = ag.path[ag.currentWaypointIndex];
                        toTarget = targetWp - ag.position;
                        toTarget.y = 0.0f;
                        distToWp = glm::length(toTarget);
                    }
                }

                if (distToWp > 1e-4f)
                {
                    ag.desiredDirection = toTarget / distToWp;
                }
                else
                {
                    ag.desiredDirection = glm::vec3(0.0f);
                }

                // Altura vertical ajustada suavemente a la rasante de escaleras o piso
                ag.position.y += (targetWp.y - ag.position.y) * std::clamp(dt * 5.0f, 0.0f, 1.0f);
            }
            else
            {
                // Ruta completada: alcanzó la zona exterior segura
                ag.isEvacuated = true;
                ag.velocity = glm::vec3(0.0f);
                ag.desiredDirection = glm::vec3(0.0f);
            }

            // Distancia restante a la meta exterior
            if (!ag.path.empty())
            {
                ag.distanceToExit = glm::distance(ag.position, ag.path.back());
            }
        }

        // 2. Cálculo de Fuerzas Sociales (Helbing 1995, 2000)
        std::vector<glm::vec3> totalForces(m_Agents.size(), glm::vec3(0.0f));

        for (size_t i = 0; i < m_Agents.size(); ++i)
        {
            auto& agI = m_Agents[i];
            if (agI.isEvacuated || agI.activeTimer < agI.reactionDelay) continue;

            // a) Fuerza de velocidad deseada: f_i^0 = m_i * (v0 * e0 - v) / tau
            glm::vec3 f0 = SFM::computeDesiredVelocityForce(agI.mass, agI.velocity,
                                                            agI.desiredDirection, agI.desiredSpeed,
                                                            m_SFMParams.tau);
            totalForces[i] += f0;

            // b) Interacciones inter-personales con otros agentes
            int neighborsNearby = 0;
            for (size_t j = 0; j < m_Agents.size(); ++j)
            {
                if (i == j) continue;
                const auto& agJ = m_Agents[j];
                if (agJ.isEvacuated) continue;

                float d = glm::distance(glm::vec2(agI.position.x, agI.position.z),
                                        glm::vec2(agJ.position.x, agJ.position.z));
                if (d < 1.5f) neighborsNearby++;

                glm::vec3 f_ij = SFM::computeAgentRepulsionForce(agI.position, agI.velocity, agI.radius,
                                                                 agJ.position, agJ.velocity, agJ.radius,
                                                                 agI.desiredDirection, m_SFMParams);
                totalForces[i] += f_ij;
            }
            agI.localDensity = neighborsNearby;

            // c) Repulsión de muros y barreras arquitectónicas
            for (const auto& wall : m_WallAABBs)
            {
                glm::vec3 f_wall = SFM::computeWallRepulsionForce(agI.position, agI.velocity, agI.radius,
                                                                  wall, m_SFMParams);
                totalForces[i] += f_wall;
            }
        }

        // 3. Integración numérica de movimiento + Resolución rígida Círculo-AABB (LearnOpenGL)
        for (size_t i = 0; i < m_Agents.size(); ++i)
        {
            auto& ag = m_Agents[i];
            if (ag.isEvacuated || ag.activeTimer < ag.reactionDelay) continue;

            // Aceleración a = F / m
            glm::vec3 acceleration = totalForces[i] / ag.mass;

            // Actualización de velocidad
            ag.velocity += acceleration * dt;

            // Limitación física de velocidad máxima alcanzable en pánico (máx 1.35 * v0)
            float maxSpeed = ag.desiredSpeed * 1.35f;
            float currentSpeed = glm::length(glm::vec2(ag.velocity.x, ag.velocity.z));
            if (currentSpeed > maxSpeed)
            {
                ag.velocity.x = (ag.velocity.x / currentSpeed) * maxSpeed;
                ag.velocity.z = (ag.velocity.z / currentSpeed) * maxSpeed;
            }

            // Actualización de posición
            ag.position.x += ag.velocity.x * dt;
            ag.position.z += ag.velocity.z * dt;

            // Resolución dura para evitar toda penetración en muros
            for (const auto& wall : m_WallAABBs)
            {
                SFM::resolveCircleAABBHardCollision(ag.position, ag.velocity, ag.radius, wall);
            }

            // Detección de agentes atrapados / bloqueados
            if (ag.distanceToExit > 1.0f && currentSpeed < 0.08f)
            {
                ag.trappedTimer += dt;
                if (ag.trappedTimer > 3.0f) ag.isTrapped = true;
            }
            else
            {
                ag.trappedTimer = std::max(0.0f, ag.trappedTimer - dt * 0.5f);
                if (ag.trappedTimer < 1.0f) ag.isTrapped = false;
            }

            // Puntaje dinámico de riesgo (Fase 5)
            // R = w_dist * (dist/60) * 40 + w_density * (dens/6) * 30 + w_mobility * 20 + w_trap * 10
            float distTerm = std::clamp((ag.distanceToExit / 60.0f) * 40.0f, 0.0f, 40.0f);
            float densityTerm = std::clamp((static_cast<float>(ag.localDensity) / 6.0f) * 30.0f, 0.0f, 30.0f);
            float mobilityTerm = (ag.mobility == MobilityProfile::REDUCED) ? 20.0f : 0.0f;
            float trapTerm = ag.isTrapped ? 10.0f : 0.0f;

            ag.riskScore = std::clamp(distTerm + densityTerm + mobilityTerm + trapTerm, 0.0f, 100.0f);
        }
    }
}

void CrowdSimulator::syncWithTeamAvatars(std::vector<Avatar>& avatars)
{
    // Sincronizar posición, orientación y estado de animación con los primeros 5 agentes
    for (size_t i = 0; i < avatars.size() && i < m_Agents.size(); ++i)
    {
        if (m_Agents[i].isTeamMember)
        {
            avatars[i].transform.Position = m_Agents[i].position;
            avatars[i].isEvacuated = m_Agents[i].isEvacuated;

            float speed = glm::length(glm::vec2(m_Agents[i].velocity.x, m_Agents[i].velocity.z));
            if (m_Agents[i].isEvacuated)
            {
                avatars[i].setAnimationState(AvatarAnimState::Idle);
            }
            else if (speed > 0.15f)
            {
                avatars[i].setAnimationState(AvatarAnimState::Walk);
                // Orientación hacia el vector de velocidad
                float yaw = glm::degrees(std::atan2(m_Agents[i].velocity.x, m_Agents[i].velocity.z));
                avatars[i].transform.Rotation.y = yaw;
            }
            else if (m_Agents[i].isTrapped)
            {
                avatars[i].setAnimationState(AvatarAnimState::Alert);
            }
            else
            {
                avatars[i].setAnimationState(AvatarAnimState::Idle);
            }
        }
    }
}

void CrowdSimulator::draw(const Shader& shader) const
{
    if (!m_AgentMesh) return;

    for (const auto& ag : m_Agents)
    {
        // Los 5 integrantes se dibujan como modelos con esqueleto en main; los agentes de fondo se dibujan aquí
        if (ag.isTeamMember) continue;

        shader.setMat4("model", ag.getModelMatrix());
        shader.setBool("u_HasAnimation", false);
        shader.setBool("isSelected", ag.isTrapped);

        // Color según perfil de riesgo y movilidad
        glm::vec3 renderColor = ag.color;
        if (ag.riskScore > 70.0f)
        {
            renderColor = glm::vec3(0.95f, 0.20f, 0.20f); // Rojo intenso de alto riesgo
        }
        else if (ag.mobility == MobilityProfile::REDUCED)
        {
            renderColor = glm::vec3(0.95f, 0.50f, 0.15f); // Ámbar movilidad reducida
        }

        shader.setVec3("material.diffuse", renderColor);
        shader.setVec3("material.ambient", renderColor * 0.4f);
        shader.setVec3("material.specular", glm::vec3(0.2f));
        shader.setFloat("material.shininess", 16.0f);

        m_AgentMesh->draw();
    }
}

size_t CrowdSimulator::getEvacuatedCount() const
{
    size_t count = 0;
    for (const auto& ag : m_Agents) if (ag.isEvacuated) count++;
    return count;
}

size_t CrowdSimulator::getTrappedCount() const
{
    size_t count = 0;
    for (const auto& ag : m_Agents) if (!ag.isEvacuated && ag.isTrapped) count++;
    return count;
}

size_t CrowdSimulator::getInTransitCount() const
{
    size_t count = 0;
    for (const auto& ag : m_Agents) if (!ag.isEvacuated && !ag.isTrapped) count++;
    return count;
}

float CrowdSimulator::getEvacuationProgress() const
{
    if (m_Agents.empty()) return 0.0f;
    return (static_cast<float>(getEvacuatedCount()) / static_cast<float>(m_Agents.size())) * 100.0f;
}

float CrowdSimulator::getAverageRiskScore() const
{
    if (m_Agents.empty()) return 0.0f;
    float sum = 0.0f;
    for (const auto& ag : m_Agents) sum += ag.riskScore;
    return sum / static_cast<float>(m_Agents.size());
}

std::vector<const CrowdAgent*> CrowdSimulator::getTopRiskAgents(size_t k) const
{
    std::vector<const CrowdAgent*> result;
    for (const auto& ag : m_Agents)
    {
        if (!ag.isEvacuated) result.push_back(&ag);
    }

    std::sort(result.begin(), result.end(), [](const CrowdAgent* a, const CrowdAgent* b) {
        return a->riskScore > b->riskScore;
    });

    if (result.size() > k) result.resize(k);
    return result;
}
