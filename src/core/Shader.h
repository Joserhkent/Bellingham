#pragma once

#include <glad/gl.h>
#include <glm/glm.hpp>
#include <string>
#include <unordered_map>

class Shader
{
public:
    unsigned int ID;

    Shader(const char* vertexPath, const char* fragmentPath);
    ~Shader();

    void use() const;

    void setBool(const std::string& name, bool value) const;
    void setInt(const std::string& name, int value) const;
    void setFloat(const std::string& name, float value) const;
    void setVec2(const std::string& name, const glm::vec2& value) const;
    void setVec3(const std::string& name, const glm::vec3& value) const;
    void setVec4(const std::string& name, const glm::vec4& value) const;
    void setMat4(const std::string& name, const glm::mat4& mat) const;
    // Sube un arreglo de matrices en una sola llamada (p. ej. finalBonesMatrices del skinning en GPU)
    void setMat4Array(const std::string& name, const glm::mat4* mats, int count) const;

private:
    // Caché de ubicaciones de uniforms: glGetUniformLocation es una búsqueda por cadena en el driver
    mutable std::unordered_map<std::string, int> m_locations;
    int location(const std::string& name) const;
    void checkCompileErrors(unsigned int shader, const std::string& type);
};
