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
    bool isInitialized{false};
};
