#pragma once
#include "../core/Vertex.h"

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
    Sit,
    Run,
    StairsUp,
    StairsDown,
    Gesture      // clip de gesto de Mixamo ("wave", "talk", "open_door") si el GLB lo trae
};

// Gestos de una pasada. Si el GLB trae el clip de Mixamo con ese nombre se reproduce (de pie); si no, se hacen con
// IK del brazo sobre la animación en curso (también caminando: abrir la puerta sin detenerse).
enum class AvatarGesture { None, Wave, Talk, OpenDoor };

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
    // Modo títere: la posición y el estado vienen del simulador (CrowdAgent); aquí solo se orienta y anima
    void driveFromAgent(const glm::vec3& position, const glm::vec3& velocity, bool alert, float dt);
    void draw(const Shader& shader) const;
    void drawShadow(const Shader& shadowShader) const;

    // Control manual y locomoción directa
    void applyManualLocomotion(const glm::vec3& resolvedDisplacement, float dt, const glm::vec3& intendedDir);
    void applyManualLocomotion(const glm::vec3& moveDir, float dt, const Entity* buildingEntity = nullptr);

    // Control y estado de animación esquelética y postura
    void setAnimationState(AvatarAnimState newState, float blendDuration = 0.20f);
    void toggleSit();
    void sitOnSeat(const glm::vec3& seatPos, float seatYaw);
    // seatSurface: centro de la superficie del asiento (mundo); facingYaw: grados (convención yawForDirection)
    // lateralFreedom: cuánto puede correrse a lo largo del asiento (banca: se sienta donde está; carpeta: 0, centrado)
    void sitOnSeatSurface(const glm::vec3& seatSurface, float facingYawDeg, float seatHeight, float lateralFreedom = 0.0f);
    void standUp();
    glm::vec3 preSitPosition{0.0f};
    float preSitYaw{0.0f};
    AvatarAnimState getAnimationState() const { return animState; }
    void playGesture(AvatarGesture g, float seconds = 0.0f);   // 0: duración propia del gesto
    AvatarGesture currentGesture() const { return gesture; }
    // Gira en el sitio para mirar a 'p' (conversación) durante 'seconds' mientras esté quieto
    void faceTowards(const glm::vec3& p, float seconds = 3.0f) { faceTarget = p; faceTargetTime = seconds; }
    const Animator& getAnimator() const { return animator; }
    Animator& getAnimator() { return animator; }

    // Control de visemas faciales (Morph targets y hueso mandibular)
    void setViseme(int id, float weight);
    void setViseme(const std::string& name, float weight);
    void resetVisemes();
    std::shared_ptr<Model> getModel() const { return getModelForAvatar(name); }

    // Consultas de pose (CPU) con la misma matemática que el skinning del vertex shader
    bool boneWorldPosition(const std::string& bone, glm::vec3& out) const;      // origen del hueso en mundo
    glm::vec3 skinnedWorldPosition(const Vertex& v) const;                       // vértice deformado en mundo
    // Convención de frente de los GLB del equipo (-Z, medida en tests/test_avatar_pose): yaw para mirar hacia 'dir'
    static float yawForDirection(const glm::vec3& dir);
    // Altura de la articulación de la cadera en la pose de enlace (del propio GLB)
    float pelvisRestHeight() const;
    // Pose 'sit' en espacio de modelo: cadera, suela y punto más bajo de glúteos/muslos (lo que apoya en el asiento)
    struct SitMetrics { float pelvisY{0.92f}; float soleY{0.42f}; float contactY{0.83f}; bool hasContact{false}; };
    SitMetrics sitMetrics() const;
    // Agachado (Ctrl): la pelvis baja y las piernas se doblan con IK de dos huesos manteniendo los pies en el piso;
    // el torso se inclina para equilibrar. No se escala el modelo (antes se "encogía").
    void setCrouch(bool on) { crouchTarget = on ? 1.0f : 0.0f; }
    float crouchAmount() const { return crouchWeight; }
    void applyCrouchPose(float dt);
    // Transición de sentarse/levantarse (como Motion Warping / MatchTarget): la raíz se desplaza junto con la pose
    // y la IK de piernas mantiene los pies en el piso; nunca se teletransporta la cadera al asiento.
    void tickSit(float dt);
    bool inSitTransition() const { return sitPhase != SitPhase::None; }
    glm::vec3 standTarget() const { return sitStand; }
    void setStandTarget(const glm::vec3& p) { sitStand = p; }
    // Acercamiento planificado por la app con los colisionadores (muebles): punto de pie libre y desvíos para
    // rodear sillas y escritorios en lugar de atravesarlos
    void setSitApproach(const glm::vec3& stand, const std::vector<glm::vec3>& via);
    static void fixSitClip(Model& model);
    static void fixSitArms(Model& model);
    static void relaxArms(Model& model);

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
    static std::string memberKeyFor(const std::string& name);

    // Datos de los clips leídos de <clave>_real_manifest.json
    struct ClipInfo
    {
        bool motionCapture{false};   // clips de captura (Mixamo): sin parches de los clips antiguos
        float walkSpeed{1.35f};      // velocidad natural del clip 'walk' (m/s)
        float runSpeed{0.0f};        // velocidad natural del clip 'run'; 0 si no hay
        float stairsUpSpeed{0.0f};   // velocidad horizontal natural de 'stairs_up' / 'stairs_down'; 0 si no hay
        float stairsDownSpeed{0.0f};
    };
    static std::map<std::string, ClipInfo> s_clipInfo;
    const ClipInfo& clipInfo() const;
    // Elige caminar o correr según la velocidad horizontal v (m/s) y ajusta la cadencia del clip a v
    void setGait(float v, float blendDuration, float vy = 0.0f);

    Animator animator;
    enum class SitPhase { None, Approach, Down, Up };
    SitPhase sitPhase{SitPhase::None};
    float sitTimer{0.0f};
    float sitApproachDur{0.3f};
    float sitFootDrop{0.0f};
    // Marcha guiada por la simulación: velocidad suavizada e histéresis entre reposo y marcha. En la escalera la
    // fila avanza y frena a cada paso; con un umbral único el avatar alternaba caminar/reposo cada fotograma (temblor).
    glm::vec3 driveVel{0.0f};
    float driveVy{0.0f};
    float alertClock{-1.0f};   // < 0: sin alerta; si no, segundos desde que oyó la alarma (mirada procedural)
    bool driveWalking{false};   // cuánto se bajan los pies del clip 'sit' para apoyarlos en el piso (piernas cortas)
    // Rodillas en espacio de modelo, antes y después de la IK de piernas, para que las manos sigan al muslo
    struct SeatedKnees { glm::vec3 p[2]{ glm::vec3(0.0f), glm::vec3(0.0f) }; };
    SeatedKnees seatedKnees() const;
    static constexpr float kHandAlongThigh = 0.6f;   // la mano descansa a ~60 % del muslo, desde la cadera
    glm::vec3 sitFrom{0.0f}, sitStand{0.0f}, sitSeated{0.0f};
    std::vector<glm::vec3> sitVia;   // puntos intermedios del acercamiento (vacío = recto)
    float sitPathLength() const;
    glm::vec3 sitPathPoint(float s, glm::vec3* dir) const;   // s en metros recorridos
    float sitYawFrom{0.0f}, sitYawTo{0.0f};
    // Pasos procedurales al girar/acomodarse: cada pie queda plantado y da un pasito en arco cuando se aleja de
    // donde debería estar (uno a la vez); sin el clip 'turn', que solo ladea cabeza y torso
    glm::vec3 stepPlant[2]{}, stepFrom[2]{};
    float stepT[2]{-1.0f, -1.0f};
    void updateProceduralSteps(float dt);
    glm::vec3 sitDownFrom{0.0f};   // dónde estaba al empezar a bajar (el giro y el acercamiento se solapan con la bajada)
    float sitYawDown{0.0f};
    glm::vec3 sitFeetStand[2]{}, sitFeetSeated[2]{}, sitFeetClean[2]{};   // pies: al empezar, postura limpia de pie, sentado
    glm::vec3 clipFeetWorld(const char* clip, const glm::vec3& rootPos, float yawDeg, glm::vec3 out[2]) const;
    // IK de piernas común (agachado y transición de sentarse): pelvis desplazada, torso inclinado y pies a 'footTargets'
    // (espacio de modelo; nullptr = donde los deja el clip)
    void solveLegs(const glm::vec3& pelvisOffset, float leanRad, const glm::vec3* footTargets);
    // IK de brazos (hombro-codo-muñeca) hacia 'handTargets' en espacio de modelo; se aplica después de solveLegs
    void solveArms(const glm::vec3* handTargets);
    void solveArm(int side, const glm::vec3& target);   // 0 = izquierdo, 1 = derecho
    AvatarGesture gesture{AvatarGesture::None};
    float gestureT{0.0f}, gestureDur{0.0f};
    bool gestureClip{false};   // el gesto se reproduce con su clip (no procedural)
    bool armsAdjusted{false};
    glm::vec3 faceTarget{0.0f};
    float faceTargetTime{0.0f};
    void tickGesture(float dt, bool walking);
    // Muñecas de pie (idle) y sentado (sit) en espacio de modelo, para el recorrido de las manos en la transición
    void clipHands(const char* clip, glm::vec3 out[2]) const;
    glm::vec3 handsStand[2]{}, handsSeated[2]{};
    glm::vec3 handPath(int side, float s, bool sittingDown) const;
    float crouchTarget{0.0f};
    float crouchWeight{0.0f};
    AvatarAnimState animState{ AvatarAnimState::Idle };

    static std::shared_ptr<Animation> s_idleAnim;
    static std::shared_ptr<Animation> s_walkAnim;
    static std::shared_ptr<Animation> s_turnAnim;
    static std::shared_ptr<Animation> s_alertAnim;
    static std::shared_ptr<Animation> s_sitAnim;
    static bool s_animationsInitialized;
};
