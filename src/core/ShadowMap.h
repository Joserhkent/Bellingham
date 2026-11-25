#pragma once

#include <glad/gl.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

class ShadowMap
{
public:
    ShadowMap(unsigned int width = 4096, unsigned int height = 4096);
    ~ShadowMap();

    ShadowMap(const ShadowMap&) = delete;
    ShadowMap& operator=(const ShadowMap&) = delete;

    ShadowMap(ShadowMap&& other) noexcept;
    ShadowMap& operator=(ShadowMap&& other) noexcept;

    bool init();
    void cleanUp();

    void bindForWriting();
    // Caché de la geometría estática (edificio): se rasteriza una vez en un mapa aparte y cada fotograma se
    // copia (blit de profundidad) antes de dibujar solo lo que se mueve (avatares, multitud, puertas).
    void bindStaticForWriting();          // limpia y prepara el mapa estático
    void bindForWritingFromStatic();      // mapa de trabajo = copia del estático (en lugar de limpiarlo)
    bool staticValid{false};
    void unbindWriting(int screenWidth, int screenHeight);
    void bindForReading(GLenum textureUnit);

    glm::mat4 computeLightSpaceMatrix(const glm::vec3& lightDir,
                                     const glm::vec3& target = glm::vec3(0.0f, 4.0f, 0.0f),
                                     float orthoSize = 45.0f,
                                     float nearPlane = 1.0f,
                                     float farPlane = 95.0f) const;

    glm::mat4 computeLightSpaceMatrixRect(const glm::vec3& lightDir,
                                         const glm::vec3& target,
                                         float left, float right,
                                         float bottom, float top,
                                         float nearPlane = 1.0f,
                                         float farPlane = 95.0f) const;

    unsigned int getWidth() const { return width; }
    unsigned int getHeight() const { return height; }
    unsigned int getDepthMapTexture() const { return depthMapTexture; }
    unsigned int getFBO() const { return depthMapFBO; }

    float bias{0.003f};
    bool enabled{true};

private:
    unsigned int width{4096};
    unsigned int height{4096};
    unsigned int depthMapFBO{0};
    unsigned int depthMapTexture{0};
    unsigned int staticFBO{0};
    unsigned int staticTexture{0};
    bool isInitialized{false};
    static unsigned int createDepthTexture(unsigned int w, unsigned int h);
};
