#include "ParticleSystem.h"
#include <random>
#include <cmath>
#include <algorithm>
#include <iostream>

namespace
{
    static std::mt19937 s_rng(1337);

    float randomFloat(float min, float max)
    {
        std::uniform_real_distribution<float> dist(min, max);
        return dist(s_rng);
    }
}

ParticleSystem::ParticleSystem()
    : quadVAO(0), quadVBO(0), instanceVBO(0), maxParticleCount(2000), dustTargetCount(650)
{
}

ParticleSystem::~ParticleSystem()
{
    if (instanceVBO != 0) glDeleteBuffers(1, &instanceVBO);
    if (quadVBO != 0) glDeleteBuffers(1, &quadVBO);
    if (quadVAO != 0) glDeleteVertexArrays(1, &quadVAO);
}

bool ParticleSystem::init(size_t maxParticles)
{
    maxParticleCount = maxParticles;
    particles.resize(maxParticleCount);
    instanceBuffer.resize(maxParticleCount);

    try
    {
        particleShader = std::make_unique<Shader>("shaders/particle.vert", "shaders/particle.frag");
    }
    catch (const std::exception& e)
    {
        std::cerr << "[ParticleSystem ERROR] No se pudo cargar el shader de partículas: " << e.what() << "\n";
        return false;
    }

    initBuffers();

    // Inicializar partículas de polvo atmosférico en reposo
    for (int i = 0; i < dustTargetCount && i < static_cast<int>(maxParticleCount); ++i)
    {
        resetDustParticle(particles[i]);
        particles[i].life = randomFloat(0.1f, particles[i].maxLife); // Desfase aleatorio
    }

    std::cout << "[ParticleSystem] Inicializado sistema con " << dustTargetCount << " particulas de polvo y capacidad para "
              << maxParticleCount << " particulas dinámicas.\n";

    return true;
}

void ParticleSystem::initBuffers()
{
    // Geometría del quad centrado (-0.5 a 0.5) con coordenadas UV
    float quadVertices[] = {
        // Posición (X, Y, Z)     // UV (U, V)
        -0.5f, -0.5f, 0.0f,       0.0f, 0.0f,
         0.5f, -0.5f, 0.0f,       1.0f, 0.0f,
         0.5f,  0.5f, 0.0f,       1.0f, 1.0f,

        -0.5f, -0.5f, 0.0f,       0.0f, 0.0f,
         0.5f,  0.5f, 0.0f,       1.0f, 1.0f,
        -0.5f,  0.5f, 0.0f,       0.0f, 1.0f
    };

    glGenVertexArrays(1, &quadVAO);
    glGenBuffers(1, &quadVBO);
    glGenBuffers(1, &instanceVBO);

    glBindVertexArray(quadVAO);

    // 1. Buffer de vértices del quad
    glBindBuffer(GL_ARRAY_BUFFER, quadVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quadVertices), quadVertices, GL_STATIC_DRAW);

    // Atributo 0: Posición de vértice quad
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);

    // Atributo 1: Coordenadas UV quad
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(3 * sizeof(float)));

    // 2. Buffer instanciado por cada partícula
    glBindBuffer(GL_ARRAY_BUFFER, instanceVBO);
    glBufferData(GL_ARRAY_BUFFER, maxParticleCount * sizeof(ParticleInstanceData), nullptr, GL_DYNAMIC_DRAW);

    // Atributo 2: Offset mundial (vec3)
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(ParticleInstanceData), (void*)offsetof(ParticleInstanceData, offset));
    glVertexAttribDivisor(2, 1);

    // Atributo 3: Color RGBA (vec4)
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(ParticleInstanceData), (void*)offsetof(ParticleInstanceData, color));
    glVertexAttribDivisor(3, 1);

    // Atributo 4: Tamaño (float)
    glEnableVertexAttribArray(4);
    glVertexAttribPointer(4, 1, GL_FLOAT, GL_FALSE, sizeof(ParticleInstanceData), (void*)offsetof(ParticleInstanceData, size));
    glVertexAttribDivisor(4, 1);

    glBindVertexArray(0);
}

void ParticleSystem::resetDustParticle(Particle& p)
{
    // Rango del pabellón de Informática UNT:
    // X en [3.0, 85.0], Y en [0.4, 11.5], Z en [-22.0, -1.0]
    p.position = glm::vec3(
        randomFloat(4.0f, 82.0f),
        randomFloat(0.5f, 11.2f),
        randomFloat(-21.5f, -1.5f)
    );

    // Velocidad de deriva ultra lenta (movimiento browniano suave)
    p.velocity = glm::vec3(
        randomFloat(-0.04f, 0.04f),
        randomFloat(-0.02f, 0.03f),
        randomFloat(-0.04f, 0.04f)
    );

    // Polvo iluminado cálido / dorado translúcido
    p.color = glm::vec4(
        randomFloat(0.90f, 1.0f),
        randomFloat(0.85f, 0.95f),
        randomFloat(0.70f, 0.85f),
        randomFloat(0.20f, 0.45f)
    );

    p.size = randomFloat(0.035f, 0.085f);
    p.maxLife = randomFloat(8.0f, 16.0f);
    p.life = p.maxLife;
    p.type = ParticleType::DUST_MOTE;
    p.active = true;
}

void ParticleSystem::emitSpark(const glm::vec3& origin)
{
    for (auto& p : particles)
    {
        if (!p.active)
        {
            p.active = true;
            p.type = ParticleType::EMERGENCY_SPARK;
            p.position = origin + glm::vec3(randomFloat(-0.25f, 0.25f), randomFloat(-0.1f, 0.2f), randomFloat(-0.25f, 0.25f));

            // Explosión de chispas en abanico ascendente
            float angle = randomFloat(0.0f, 6.283185f);
            float speedH = randomFloat(1.2f, 3.8f);
            float speedY = randomFloat(2.5f, 5.5f);

            p.velocity = glm::vec3(
                std::cos(angle) * speedH,
                speedY,
                std::sin(angle) * speedH
            );

            // Tono brillante blanco-amarillo-naranja
            p.color = glm::vec4(1.0f, randomFloat(0.65f, 0.95f), randomFloat(0.15f, 0.35f), 1.0f);
            p.size = randomFloat(0.045f, 0.09f);
            p.maxLife = randomFloat(0.6f, 1.4f);
            p.life = p.maxLife;
            break;
        }
    }
}

void ParticleSystem::emitSmoke(const glm::vec3& origin)
{
    for (auto& p : particles)
    {
        if (!p.active)
        {
            p.active = true;
            p.type = ParticleType::EMERGENCY_SMOKE;
            p.position = origin + glm::vec3(randomFloat(-0.4f, 0.4f), randomFloat(0.0f, 0.3f), randomFloat(-0.4f, 0.4f));
            p.velocity = glm::vec3(
                randomFloat(-0.2f, 0.2f),
                randomFloat(0.4f, 0.9f),
                randomFloat(-0.2f, 0.2f)
            );
            // Humo gris oscuro translúcido
            float grey = randomFloat(0.20f, 0.35f);
            p.color = glm::vec4(grey, grey, grey + 0.05f, randomFloat(0.25f, 0.45f));
            p.size = randomFloat(0.12f, 0.22f);
            p.maxLife = randomFloat(2.0f, 3.8f);
            p.life = p.maxLife;
            break;
        }
    }
}

void ParticleSystem::update(float dt, bool emergencyActive, const glm::vec3& collapseZone)
{
    globalTime += dt;

    // Generar chispas y humo continuo en la zona de colapso si la emergencia está activa
    if (emergencyActive)
    {
        sparkSpawnTimer += dt;
        smokeSpawnTimer += dt;

        if (sparkSpawnTimer > 0.045f)
        {
            sparkSpawnTimer = 0.0f;
            int burstCount = static_cast<int>(randomFloat(2.0f, 5.0f));
            for (int k = 0; k < burstCount; ++k)
            {
                emitSpark(collapseZone);
            }
        }

        if (smokeSpawnTimer > 0.12f)
        {
            smokeSpawnTimer = 0.0f;
            emitSmoke(collapseZone);
        }
    }

    // Actualización física de cada partícula
    for (auto& p : particles)
    {
        if (!p.active) continue;

        p.life -= dt;
        if (p.life <= 0.0f)
        {
            if (p.type == ParticleType::DUST_MOTE)
            {
                resetDustParticle(p);
            }
            else
            {
                p.active = false;
            }
            continue;
        }

        float lifeFraction = p.life / p.maxLife;

        if (p.type == ParticleType::DUST_MOTE)
        {
            // Movimiento senoidal oscilante de polvo en el aire
            glm::vec3 osc(
                std::sin(globalTime * 1.5f + p.position.y) * 0.015f,
                std::cos(globalTime * 1.2f + p.position.x) * 0.008f,
                std::sin(globalTime * 1.8f + p.position.z) * 0.015f
            );
            p.position += (p.velocity + osc) * dt;

            // Desvanecimiento suave en los extremos de su ciclo vital
            float fade = std::sin(lifeFraction * 3.14159f);
            p.color.a = std::clamp(fade * 0.40f, 0.0f, 0.50f);

            // Verificar límites del edificio
            if (p.position.x < 3.0f || p.position.x > 86.0f ||
                p.position.y < 0.1f || p.position.y > 12.0f ||
                p.position.z < -24.0f || p.position.z > 0.0f)
            {
                resetDustParticle(p);
            }
        }
        else if (p.type == ParticleType::EMERGENCY_SPARK)
        {
            // Gravedad física para las chispas (g = 9.8 m/s^2)
            p.velocity.y -= 9.8f * dt;
            p.position += p.velocity * dt;

            // Desvanecimiento de brillo: amarillo -> naranja -> rojo apagado
            p.color.g = lifeFraction * 0.85f;
            p.color.b = lifeFraction * 0.30f;
            p.color.a = lifeFraction;
            p.size *= (1.0f - dt * 0.3f);
        }
        else if (p.type == ParticleType::EMERGENCY_SMOKE)
        {
            // Ascenso del humo con desaceleración y expansión volumétrica
            p.velocity.y += 0.2f * dt;
            p.position += p.velocity * dt;
            p.size += dt * 0.18f; // Expansión del penacho
            p.color.a = lifeFraction * 0.35f;
        }
    }
}

void ParticleSystem::draw(const glm::mat4& view, const glm::mat4& projection) const
{
    if (!particleShader) return;

    // 1. Recolectar partículas activas en el buffer instanciado
    size_t activeCount = 0;
    for (const auto& p : particles)
    {
        if (p.active && p.color.a > 0.005f)
        {
            instanceBuffer[activeCount].offset = p.position;
            instanceBuffer[activeCount].color = p.color;
            instanceBuffer[activeCount].size = p.size;
            activeCount++;
            if (activeCount >= maxParticleCount) break;
        }
    }

    if (activeCount == 0) return;

    // 2. Subir datos al buffer dinámico de GPU
    glBindBuffer(GL_ARRAY_BUFFER, instanceVBO);
    glBufferSubData(GL_ARRAY_BUFFER, 0, activeCount * sizeof(ParticleInstanceData), instanceBuffer.data());
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    // 3. Configurar estados de renderizado para partículas aditivas / translúcidas
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE); // Aditivo brillante para chispas y polvo
    glDepthMask(GL_FALSE);             // Las partículas no ocluyen el Z-buffer

    particleShader->use();
    particleShader->setMat4("view", view);
    particleShader->setMat4("projection", projection);

    glBindVertexArray(quadVAO);
    glDrawArraysInstanced(GL_TRIANGLES, 0, 6, static_cast<GLsizei>(activeCount));
    glBindVertexArray(0);

    // 4. Restaurar estados estándar de OpenGL
    glDepthMask(GL_TRUE);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}
