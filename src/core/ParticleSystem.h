#pragma once

#include <vector>
#include <memory>
#include <glad/gl.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include "Shader.h"

enum class ParticleType
{
    DUST_MOTE = 0,
    EMERGENCY_SPARK = 1,
    EMERGENCY_SMOKE = 2
};

struct Particle
{
    glm::vec3 position{0.0f};
    glm::vec3 velocity{0.0f};
    glm::vec4 color{1.0f};
    float size{0.05f};
    float life{1.0f};
    float maxLife{1.0f};
    ParticleType type{ParticleType::DUST_MOTE};
    bool active{false};
};

// Estructura empaquetada para el VBO instanciado en GPU
struct ParticleInstanceData
{
    glm::vec3 offset;
    glm::vec4 color;
    float size;
};

/**
 * @brief Sistema de partículas GPU instanciado para efectos ambientales y de emergencia.
 *
 * Características:
 * 1. Polvo atmosférico flotante (Dust Motes): partículas en suspensión en pasillos y aulas iluminadas.
 * 2. Chispas de corto circuito y fuego: emitidas en la zona de colapso y corte de energía.
 * 3. Humo volumétrico: penachos ascendentes de emergencia con desvanecimiento alfa suave.
 * 4. Billboarding esférico en shader (apuntando permanentemente hacia la cámara).
 * 5. Cero costo de lectura en disco: halos radiales generados proceduralmente en GLSL 330 core.
 */
class ParticleSystem
{
public:
    ParticleSystem();
    ~ParticleSystem();

    bool init(size_t maxParticles = 2000);
    void update(float dt, bool emergencyActive, const glm::vec3& collapseZone = glm::vec3(35.0f, 8.2f, -11.0f));
    void draw(const glm::mat4& view, const glm::mat4& projection) const;

    void setDustDensity(int count);
    void triggerBurst(const glm::vec3& origin, int count, const glm::vec4& color);

private:
    void initBuffers();
    void resetDustParticle(Particle& p);
    void emitSpark(const glm::vec3& origin);
    void emitSmoke(const glm::vec3& origin);

    std::vector<Particle> particles;
    mutable std::vector<ParticleInstanceData> instanceBuffer;

    GLuint quadVAO{0};
    GLuint quadVBO{0};
    GLuint instanceVBO{0};

    std::unique_ptr<Shader> particleShader;
    size_t maxParticleCount{2000};
    int dustTargetCount{650};
    float sparkSpawnTimer{0.0f};
    float smokeSpawnTimer{0.0f};
    float globalTime{0.0f};
};
