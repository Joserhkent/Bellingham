#pragma once

#include <vector>
#include <string>
#include <memory>
#include <map>
#include <glm/glm.hpp>
#include "../core/Transform.h"
#include "../core/Model.h"
#include "../core/Shader.h"
#include "../anim/Animator.h"
#include "../anim/Animation.h"

class Entity;

enum class AvatarAnimState
{
    Idle,
    Walk,
    Turn,
    Alert,
    Sit
};

class Avatar
{
public:
    std::string name{"Agente"};
    int startNodeId{0};
    int goalNodeId{7};
    std::string exitName{"Salida Este"};
    Transform transform;
    glm::vec3 color{0.10f, 0.85f, 0.70f}; // Color distintivo del agente
    float speed{3.0f};                    // Metros por segundo (velocidad individual)
    float reactionDelay{0.0f};            // Tiempo de reacción individual (0.5 a 2.0 s)
    float delayTimer{0.0f};
    bool isMoving{false};
    bool isLooping{false};
    bool reachedDestination{false};
    bool isEvacuated{false};
    bool isManualControlled{false};
    bool isSitting{false};
    bool isPlaceholder{true};

    Avatar();
    Avatar(const std::string& name, const glm::vec3& color, float speed, float reactionDelay,
           int startNodeId = 0, int goalNodeId = 7, const std::string& exitName = "Salida Este");
    ~Avatar();

    std::string getDisplayName() const { return isPlaceholder ? ("[PLACEHOLDER] " + name) : name; }

    void setPath(const std::vector<glm::vec3>& waypoints);
    void replanPath(const std::vector<glm::vec3>& newWaypoints);
    void startNavigation();
    void pauseNavigation();
    void resetToStart();

    void update(float deltaTime, bool emergencyActive = true, const Entity* buildingEntity = nullptr);
    void draw(const Shader& shader) const;
    void drawShadow(const Shader& shadowShader) const;

    // Control manual y locomoción directa
    void applyManualLocomotion(const glm::vec3& resolvedDisplacement, float dt, const glm::vec3& intendedDir);
    void applyManualLocomotion(const glm::vec3& moveDir, float dt, const Entity* buildingEntity = nullptr);

    // Control y estado de animación esquelética y postura
    void setAnimationState(AvatarAnimState newState, float blendDuration = 0.20f);
    void toggleSit();
    void sitOnSeat(const glm::vec3& seatPos, float seatYaw);
    void standUp();
    glm::vec3 preSitPosition{0.0f};
    float preSitYaw{0.0f};
    AvatarAnimState getAnimationState() const { return animState; }
    const Animator& getAnimator() const { return animator; }
    Animator& getAnimator() { return animator; }

    // Control de visemas faciales (Morph targets y hueso mandibular)
    void setViseme(int id, float weight);
    void setViseme(const std::string& name, float weight);
    void resetVisemes();
    std::shared_ptr<Model> getModel() const { return getModelForAvatar(name); }

    static void initAnimations();
    static void cleanupStaticBuffers();

    float getProgressPercentage() const;
    int getCurrentWaypointIndex() const { return targetWaypointIndex; }
    size_t getTotalWaypoints() const { return currentPath.size(); }
    const std::vector<glm::vec3>& getCurrentPath() const { return currentPath; }

private:
    std::vector<glm::vec3> currentPath;
    int targetWaypointIndex{0};
    static std::map<std::string, std::shared_ptr<Model>> s_memberModels;
    static std::shared_ptr<Model> getModelForAvatar(const std::string& name);

    Animator animator;
    AvatarAnimState animState{ AvatarAnimState::Idle };

    static std::shared_ptr<Animation> s_idleAnim;
    static std::shared_ptr<Animation> s_walkAnim;
    static std::shared_ptr<Animation> s_turnAnim;
    static std::shared_ptr<Animation> s_alertAnim;
    static std::shared_ptr<Animation> s_sitAnim;
    static bool s_animationsInitialized;
};
