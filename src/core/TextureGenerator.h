#pragma once

#include <glad/gl.h>
#include <glm/glm.hpp>
#include <vector>

class TextureGenerator
{
public:
    static unsigned int createSolidColor(glm::vec4 color = glm::vec4(1.0f));
    static unsigned int createCheckerboard(int width = 512, int height = 512, int checkSize = 32,
                                           glm::vec3 colA = glm::vec3(0.85f, 0.85f, 0.88f),
                                           glm::vec3 colB = glm::vec3(0.70f, 0.70f, 0.74f));
    static unsigned int createHazardStripes(int width = 512, int height = 512, int stripeWidth = 40,
                                            glm::vec3 colA = glm::vec3(0.95f, 0.75f, 0.05f),
                                            glm::vec3 colB = glm::vec3(0.12f, 0.12f, 0.12f));
    static unsigned int createSpecularGrid(int width = 512, int height = 512, int checkSize = 32);
    static unsigned int createTileNormalMap(int width = 512, int height = 512, int tileSize = 64, float bevelWidth = 4.0f);
    static unsigned int createRoughnessMap(int width = 512, int height = 512, int checkSize = 32, float roughA = 0.25f, float roughB = 0.85f);
};
