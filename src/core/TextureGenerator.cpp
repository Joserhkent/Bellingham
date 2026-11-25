#include "TextureGenerator.h"
#include <algorithm>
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

namespace
{
    // Altura en [0, 1]: 0 en la junta, 1 en la cara de la pieza, con grano pseudoaleatorio repetible
    float masonryHeight(int x, int y, int size, const TextureGenerator::Masonry& m)
    {
        x = (x % size + size) % size;
        y = (y % size + size) % size;
        const int row = y / m.pieceH;
        const int sx = m.stagger && (row % 2) ? x + m.pieceW / 2 : x;
        const float px = static_cast<float>(sx % m.pieceW), py = static_cast<float>(y % m.pieceH);
        const float d = std::min(std::min(px, m.pieceW - 1 - px), std::min(py, m.pieceH - 1 - py));   // al borde de la pieza
        const float h = glm::smoothstep(m.joint, m.joint + m.bevel, d);
        unsigned int n = static_cast<unsigned int>(x) * 374761393u + static_cast<unsigned int>(y) * 668265263u;
        n = (n ^ (n >> 13)) * 1274126177u;
        const float noise = static_cast<float>((n ^ (n >> 16)) & 0xFFFFu) / 65535.0f - 0.5f;
        return h + noise * m.grain * h;
    }
}

unsigned int TextureGenerator::createMasonryNormalMap(int size, const Masonry& m)
{
    std::vector<unsigned char> data(static_cast<size_t>(size) * size * 4);
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x)
        {
            // N = normalize(-dh/du, -dh/dv, 1) por diferencias centrales
            const float du = (masonryHeight(x + 1, y, size, m) - masonryHeight(x - 1, y, size, m)) * 0.5f * m.depth;
            const float dv = (masonryHeight(x, y + 1, size, m) - masonryHeight(x, y - 1, size, m)) * 0.5f * m.depth;
            const glm::vec3 n = glm::normalize(glm::vec3(-du, -dv, 1.0f)) * 0.5f + 0.5f;
            unsigned char* p = &data[(static_cast<size_t>(y) * size + x) * 4];
            for (int c = 0; c < 3; ++c) p[c] = static_cast<unsigned char>(n[c] * 255.0f + 0.5f);
            p[3] = 255;
        }
    return uploadTexture(size, size, data);
}

unsigned int TextureGenerator::createMasonryRoughnessMap(int size, const Masonry& m)
{
    std::vector<unsigned char> data(static_cast<size_t>(size) * size * 4, 255);
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x)
        {
            const float r = glm::mix(m.roughJoint, m.roughPiece, glm::clamp(masonryHeight(x, y, size, m), 0.0f, 1.0f));
            unsigned char* p = &data[(static_cast<size_t>(y) * size + x) * 4];
            p[0] = p[1] = p[2] = static_cast<unsigned char>(glm::clamp(r, 0.0f, 1.0f) * 255.0f);
        }
    return uploadTexture(size, size, data);
}
