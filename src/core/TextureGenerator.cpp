#include "TextureGenerator.h"
#include <cmath>

static unsigned int uploadTexture(int width, int height, const std::vector<unsigned char>& data, GLenum format = GL_RGBA)
{
    unsigned int texID = 0;
    glGenTextures(1, &texID);
    glBindTexture(GL_TEXTURE_2D, texID);

    glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, data.data());
    glGenerateMipmap(GL_TEXTURE_2D);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    glBindTexture(GL_TEXTURE_2D, 0);
    return texID;
}

unsigned int TextureGenerator::createSolidColor(glm::vec4 color)
{
    std::vector<unsigned char> data(4);
    data[0] = static_cast<unsigned char>(color.r * 255.0f);
    data[1] = static_cast<unsigned char>(color.g * 255.0f);
    data[2] = static_cast<unsigned char>(color.b * 255.0f);
    data[3] = static_cast<unsigned char>(color.a * 255.0f);
    return uploadTexture(1, 1, data);
}

unsigned int TextureGenerator::createCheckerboard(int width, int height, int checkSize,
                                                  glm::vec3 colA, glm::vec3 colB)
{
    std::vector<unsigned char> data(width * height * 4);
    for (int y = 0; y < height; ++y)
    {
        for (int x = 0; x < width; ++x)
        {
            int checkX = x / checkSize;
            int checkY = y / checkSize;
            bool isA = ((checkX + checkY) % 2) == 0;
            glm::vec3 col = isA ? colA : colB;

            // Ligera textura de grano sutil
            float noise = (((x * 13 + y * 37) % 17) / 17.0f - 0.5f) * 0.04f;
            col = glm::clamp(col + noise, 0.0f, 1.0f);

            int idx = (y * width + x) * 4;
            data[idx + 0] = static_cast<unsigned char>(col.r * 255.0f);
            data[idx + 1] = static_cast<unsigned char>(col.g * 255.0f);
            data[idx + 2] = static_cast<unsigned char>(col.b * 255.0f);
            data[idx + 3] = 255;
        }
    }
    return uploadTexture(width, height, data);
}

unsigned int TextureGenerator::createHazardStripes(int width, int height, int stripeWidth,
                                                   glm::vec3 colA, glm::vec3 colB)
{
    std::vector<unsigned char> data(width * height * 4);
    for (int y = 0; y < height; ++y)
    {
        for (int x = 0; x < width; ++x)
        {
            // Franjas diagonales a 45 grados
            int diag = (x + y) / stripeWidth;
            bool isA = (diag % 2) == 0;
            glm::vec3 col = isA ? colA : colB;

            int idx = (y * width + x) * 4;
            data[idx + 0] = static_cast<unsigned char>(col.r * 255.0f);
            data[idx + 1] = static_cast<unsigned char>(col.g * 255.0f);
            data[idx + 2] = static_cast<unsigned char>(col.b * 255.0f);
            data[idx + 3] = 255;
        }
    }
    return uploadTexture(width, height, data);
}

unsigned int TextureGenerator::createSpecularGrid(int width, int height, int checkSize)
{
    std::vector<unsigned char> data(width * height * 4);
    for (int y = 0; y < height; ++y)
    {
        for (int x = 0; x < width; ++x)
        {
            int checkX = x / checkSize;
            int checkY = y / checkSize;
            bool isBorder = (x % checkSize == 0 || y % checkSize == 0);
            float spec = isBorder ? 0.9f : (((checkX + checkY) % 2 == 0) ? 0.6f : 0.2f);

            int idx = (y * width + x) * 4;
            unsigned char val = static_cast<unsigned char>(spec * 255.0f);
            data[idx + 0] = val;
            data[idx + 1] = val;
            data[idx + 2] = val;
            data[idx + 3] = 255;
        }
    }
    return uploadTexture(width, height, data);
}

unsigned int TextureGenerator::createTileNormalMap(int width, int height, int tileSize, float bevelWidth)
{
    std::vector<unsigned char> data(width * height * 4);
    for (int y = 0; y < height; ++y)
    {
        for (int x = 0; x < width; ++x)
        {
            int localX = x % tileSize;
            int localY = y % tileSize;

            float nx = 0.0f;
            float ny = 0.0f;
            float nz = 1.0f;

            if (localX < bevelWidth)
            {
                nx = -1.0f * (1.0f - static_cast<float>(localX) / bevelWidth);
            }
            else if (localX > tileSize - 1 - bevelWidth)
            {
                nx = 1.0f * (1.0f - static_cast<float>(tileSize - 1 - localX) / bevelWidth);
            }

            if (localY < bevelWidth)
            {
                ny = -1.0f * (1.0f - static_cast<float>(localY) / bevelWidth);
            }
            else if (localY > tileSize - 1 - bevelWidth)
            {
                ny = 1.0f * (1.0f - static_cast<float>(tileSize - 1 - localY) / bevelWidth);
            }

            glm::vec3 norm = glm::normalize(glm::vec3(nx * 0.7f, ny * 0.7f, nz));

            int idx = (y * width + x) * 4;
            data[idx + 0] = static_cast<unsigned char>((norm.x * 0.5f + 0.5f) * 255.0f);
            data[idx + 1] = static_cast<unsigned char>((norm.y * 0.5f + 0.5f) * 255.0f);
            data[idx + 2] = static_cast<unsigned char>((norm.z * 0.5f + 0.5f) * 255.0f);
            data[idx + 3] = 255;
        }
    }
    return uploadTexture(width, height, data);
}

unsigned int TextureGenerator::createRoughnessMap(int width, int height, int checkSize, float roughA, float roughB)
{
    std::vector<unsigned char> data(width * height * 4);
    for (int y = 0; y < height; ++y)
    {
        for (int x = 0; x < width; ++x)
        {
            int checkX = x / checkSize;
            int checkY = y / checkSize;
            bool isBorder = (x % checkSize <= 1 || y % checkSize <= 1);
            float rough = isBorder ? roughB : (((checkX + checkY) % 2 == 0) ? roughA : (roughA + 0.15f));

            int idx = (y * width + x) * 4;
            unsigned char val = static_cast<unsigned char>(glm::clamp(rough, 0.0f, 1.0f) * 255.0f);
            data[idx + 0] = val;
            data[idx + 1] = val;
            data[idx + 2] = val;
            data[idx + 3] = 255;
        }
    }
    return uploadTexture(width, height, data);
}
