#include "ShadowMap.h"
#include <iostream>

ShadowMap::ShadowMap(unsigned int width, unsigned int height)
    : width(width), height(height), depthMapFBO(0), depthMapTexture(0), isInitialized(false)
{
}

ShadowMap::~ShadowMap()
{
    cleanUp();
}

ShadowMap::ShadowMap(ShadowMap&& other) noexcept
    : bias(other.bias),
      enabled(other.enabled),
      width(other.width),
      height(other.height),
      depthMapFBO(other.depthMapFBO),
      depthMapTexture(other.depthMapTexture),
      staticFBO(other.staticFBO),
      staticTexture(other.staticTexture),
      isInitialized(other.isInitialized)
{
    other.depthMapFBO = 0;
    other.depthMapTexture = 0;
    other.staticFBO = 0;
    other.staticTexture = 0;
    other.isInitialized = false;
}

ShadowMap& ShadowMap::operator=(ShadowMap&& other) noexcept
{
    if (this != &other)
    {
        cleanUp();
        depthMapFBO = other.depthMapFBO;
        depthMapTexture = other.depthMapTexture;
        staticFBO = other.staticFBO;
        staticTexture = other.staticTexture;
        staticValid = false;
        width = other.width;
        height = other.height;
        isInitialized = other.isInitialized;
        bias = other.bias;
        enabled = other.enabled;

        other.depthMapFBO = 0;
        other.depthMapTexture = 0;
        other.staticFBO = 0;
        other.staticTexture = 0;
        other.isInitialized = false;
    }
    return *this;
}

bool ShadowMap::init()
{
    if (isInitialized)
    {
        return true;
    }

    // 1. Generar Framebuffer Object (FBO) para mapa de profundidad
    glGenFramebuffers(1, &depthMapFBO);

    // 2. Generar textura de profundidad 2D
    depthMapTexture = createDepthTexture(width, height);

    // 3. Asociar textura de profundidad al FBO
    glBindFramebuffer(GL_FRAMEBUFFER, depthMapFBO);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depthMapTexture, 0);

    // Indicamos a OpenGL que no vamos a renderizar ningún búfer de color
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);

    GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (status != GL_FRAMEBUFFER_COMPLETE)
    {
        std::cerr << "[ShadowMap ERROR] El framebuffer de sombras no está completo! Estado: " << status << "\n";
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        return false;
    }

    // Mapa estático (caché del edificio) con el mismo formato: permite copiarlo por blit de profundidad
    glGenFramebuffers(1, &staticFBO);
    staticTexture = createDepthTexture(width, height);
    glBindFramebuffer(GL_FRAMEBUFFER, staticFBO);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, staticTexture, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
    {
        std::cerr << "[ShadowMap AVISO] Sin caché estática de sombras (framebuffer incompleto)\n";
        glDeleteFramebuffers(1, &staticFBO);
        staticFBO = 0;
    }

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    isInitialized = true;
    std::cout << "[ShadowMap INFO] Framebuffer de sombras inicializado exitosamente (" << width << "x" << height << ")\n";
    return true;
}

void ShadowMap::cleanUp()
{
    if (depthMapFBO != 0)
    {
        glDeleteFramebuffers(1, &depthMapFBO);
        depthMapFBO = 0;
    }
    if (depthMapTexture != 0)
    {
        glDeleteTextures(1, &depthMapTexture);
        depthMapTexture = 0;
    }
    if (staticFBO != 0) { glDeleteFramebuffers(1, &staticFBO); staticFBO = 0; }
    if (staticTexture != 0) { glDeleteTextures(1, &staticTexture); staticTexture = 0; }
    staticValid = false;
    isInitialized = false;
}

void ShadowMap::bindForWriting()
{
    glViewport(0, 0, width, height);
    glBindFramebuffer(GL_FRAMEBUFFER, depthMapFBO);
    glClear(GL_DEPTH_BUFFER_BIT);
}

unsigned int ShadowMap::createDepthTexture(unsigned int w, unsigned int h)
{
    unsigned int tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, w, h, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    // Para evitar sombras fuera del frustum de la luz, usamos GL_CLAMP_TO_BORDER con valor 1.0 (profundidad máxima)
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    const float borderColor[] = { 1.0f, 1.0f, 1.0f, 1.0f };
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderColor);
    return tex;
}

void ShadowMap::bindStaticForWriting()
{
    glViewport(0, 0, width, height);
    glBindFramebuffer(GL_FRAMEBUFFER, staticFBO ? staticFBO : depthMapFBO);
    glClear(GL_DEPTH_BUFFER_BIT);
}

void ShadowMap::bindForWritingFromStatic()
{
    if (!staticFBO || !staticValid) { bindForWriting(); return; }
    glBindFramebuffer(GL_READ_FRAMEBUFFER, staticFBO);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, depthMapFBO);
    glBlitFramebuffer(0, 0, width, height, 0, 0, width, height, GL_DEPTH_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_FRAMEBUFFER, depthMapFBO);
    glViewport(0, 0, width, height);
}

void ShadowMap::unbindWriting(int screenWidth, int screenHeight)
{
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, screenWidth, screenHeight);
}

void ShadowMap::bindForReading(GLenum textureUnit)
{
    glActiveTexture(textureUnit);
    glBindTexture(GL_TEXTURE_2D, depthMapTexture);
}

glm::mat4 ShadowMap::computeLightSpaceMatrix(const glm::vec3& lightDir,
                                             const glm::vec3& target,
                                             float orthoSize,
                                             float nearPlane,
                                             float farPlane) const
{
    return computeLightSpaceMatrixRect(lightDir, target, -orthoSize, orthoSize, -orthoSize * 0.55f, orthoSize * 0.55f, nearPlane, farPlane);
}

glm::mat4 ShadowMap::computeLightSpaceMatrixRect(const glm::vec3& lightDir,
                                                 const glm::vec3& target,
                                                 float left, float right,
                                                 float bottom, float top,
                                                 float nearPlane,
                                                 float farPlane) const
{
    glm::vec3 normDir = glm::normalize(lightDir);
    // Posición virtual de la luz direccional alejada en la dirección opuesta al rayo de luz
    glm::vec3 lightPos = target - normDir * 50.0f;

    // Matriz de vista desde la luz (evita singularidad lookAt si la luz es casi vertical)
    glm::vec3 up = glm::vec3(0.0f, 1.0f, 0.0f);
    if (std::abs(glm::dot(normDir, up)) > 0.90f)
    {
        up = glm::vec3(0.0f, 0.0f, 1.0f);
    }
    glm::mat4 lightView = glm::lookAt(lightPos, target, up);

    // Matriz de proyección ortográfica para cubrir el pabellón completo (69.28 x 22.90 m) y explanada
    glm::mat4 lightProjection = glm::ortho(left, right, bottom, top, nearPlane, farPlane);

    return lightProjection * lightView;
}
