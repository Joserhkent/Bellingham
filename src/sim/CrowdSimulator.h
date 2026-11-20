#pragma once

#include <vector>
#include <string>
#include <memory>
#include <glm/glm.hpp>
#include "SocialForce.h"
#include "CrowdAgent.h"
#include "../nav/NavGraph.h"
#include "../core/AABB.h"
#include "../core/Shader.h"
#include "../core/CapsuleMesh.h"

class Avatar;

class CrowdSimulator
{
public:
    CrowdSimulator();
    ~CrowdSimulator();

    void init(NavGraph* navGraph, int backgroundAgentCount = 35);
    void setBackgroundAgentCount(int count);
    int getBackgroundAgentCount() const { return m_BackgroundAgentCount; }

    void setShowBackgroundCrowd(bool show) { m_ShowBackgroundCrowd = show; }
    bool getShowBackgroundCrowd() const { return m_ShowBackgroundCrowd; }

    void startEvacuation();
    void resetSimulation();
    void update(float deltaTime);

    void draw(const Shader& shader) const;

    // Métricas y estadísticas de evacuación en tiempo real (Fase 5)
    size_t getTotalAgents() const { return m_Agents.size(); }
    size_t getEvacuatedCount() const;
    size_t getTrappedCount() const;
    size_t getInTransitCount() const;
    float getEvacuationProgress() const;
    float getAverageRiskScore() const;
    float getSimulationTime() const { return m_SimulationTime; }
    bool isEvacuationActive() const { return m_IsEvacuating; }

    std::vector<const CrowdAgent*> getTopRiskAgents(size_t k = 5) const;

    const std::vector<CrowdAgent>& getAgents() const { return m_Agents; }
    std::vector<CrowdAgent>& getAgents() { return m_Agents; }

    // Sincronización con los 5 avatares del equipo
    void syncWithTeamAvatars(std::vector<Avatar>& avatars);
    void replanAgent(size_t agentIndex, const glm::vec3& currentPos);

    // Muros y barreras arquitectónicas
    void addWallAABB(const AABB& aabb) { m_WallAABBs.push_back(aabb); }
    const std::vector<AABB>& getWallAABBs() const { return m_WallAABBs; }

private:
    NavGraph* m_NavGraph{nullptr};
    int m_BackgroundAgentCount{35};
    bool m_IsEvacuating{false};
    bool m_ShowBackgroundCrowd{false};
    float m_SimulationTime{0.0f};

    SFM::Parameters m_SFMParams;
    std::vector<CrowdAgent> m_Agents;
    std::vector<AABB> m_WallAABBs;

    std::unique_ptr<CapsuleMesh> m_AgentMesh;

    void spawnAgents();
    void initPabellonObstacles();
};
