#include "Shader.h"

#include <fstream>
#include <sstream>
#include <iostream>
#include <glm/gtc/type_ptr.hpp>

static std::string readShaderFile(const std::string& path)
{
    std::ifstream file(path);
    if (!file.is_open())
    {
        // Intentar relativo a carpeta superior si se ejecuta desde build/
        std::string fallbackPath = "../" + path;
        file.open(fallbackPath);
        if (!file.is_open())
        {
            std::cerr << "[Shader ERROR] No se pudo abrir el archivo de shader: "
                      << path << " ni en " << fallbackPath << std::endl;
            return "";
        }
    }
    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

Shader::Shader(const char* vertexPath, const char* fragmentPath)
    : ID(0)
{
    std::string vertexCode = readShaderFile(vertexPath);
    std::string fragmentCode = readShaderFile(fragmentPath);

    const char* vShaderCode = vertexCode.c_str();
    const char* fShaderCode = fragmentCode.c_str();

    // 1. Compilar Vertex Shader
    unsigned int vertex = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vertex, 1, &vShaderCode, nullptr);
    glCompileShader(vertex);
    checkCompileErrors(vertex, "VERTEX");

    // 2. Compilar Fragment Shader
    unsigned int fragment = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fragment, 1, &fShaderCode, nullptr);
    glCompileShader(fragment);
    checkCompileErrors(fragment, "FRAGMENT");

    // 3. Vincular Shader Program
    ID = glCreateProgram();
    glAttachShader(ID, vertex);
    glAttachShader(ID, fragment);
    glLinkProgram(ID);
    checkCompileErrors(ID, "PROGRAM");

    // 4. Liberar recursos de shaders individuales ya vinculados
    glDeleteShader(vertex);
    glDeleteShader(fragment);

    // El samplerBuffer de morph targets no puede compartir unidad (la 0 por defecto) con un sampler2D
    const int morph = glGetUniformLocation(ID, "u_MorphDeltas");
    if (morph >= 0)
    {
        GLint previous = 0;
        glGetIntegerv(GL_CURRENT_PROGRAM, &previous);
        glUseProgram(ID);
        glUniform1i(morph, 9);
        glUseProgram(static_cast<GLuint>(previous));
    }
}

Shader::~Shader()
{
    if (ID != 0)
    {
        glDeleteProgram(ID);
    }
}

void Shader::use() const
{
    glUseProgram(ID);
}

void Shader::setBool(const std::string& name, bool value) const
{
    glUniform1i(location(name), (int)value);
}

void Shader::setInt(const std::string& name, int value) const
{
    glUniform1i(location(name), value);
}

void Shader::setFloat(const std::string& name, float value) const
{
    glUniform1f(location(name), value);
}

void Shader::setVec2(const std::string& name, const glm::vec2& value) const
{
    glUniform2fv(location(name), 1, glm::value_ptr(value));
}

void Shader::setVec3(const std::string& name, const glm::vec3& value) const
{
    glUniform3fv(location(name), 1, glm::value_ptr(value));
}

void Shader::setVec4(const std::string& name, const glm::vec4& value) const
{
    glUniform4fv(location(name), 1, glm::value_ptr(value));
}

void Shader::setMat4(const std::string& name, const glm::mat4& mat) const
{
    glUniformMatrix4fv(location(name), 1, GL_FALSE, glm::value_ptr(mat));
}

int Shader::location(const std::string& name) const
{
    auto it = m_locations.find(name);
    if (it != m_locations.end()) return it->second;
    const int loc = glGetUniformLocation(ID, name.c_str());
    m_locations.emplace(name, loc);
    return loc;
}

void Shader::setMat4Array(const std::string& name, const glm::mat4* mats, int count) const
{
    if (count > 0) glUniformMatrix4fv(location(name), count, GL_FALSE, glm::value_ptr(mats[0]));
}

void Shader::checkCompileErrors(unsigned int shader, const std::string& type)
{
    int success = 0;
    char infoLog[1024];

    if (type != "PROGRAM")
    {
        glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
        if (!success)
        {
            glGetShaderInfoLog(shader, sizeof(infoLog), nullptr, infoLog);
            std::cerr << "[Shader ERROR: " << type << " COMPILE]\n"
                      << infoLog << "\n--------------------------------------------------" << std::endl;
        }
    }
    else
    {
        glGetProgramiv(shader, GL_LINK_STATUS, &success);
        if (!success)
        {
            glGetProgramInfoLog(shader, sizeof(infoLog), nullptr, infoLog);
            std::cerr << "[Shader ERROR: PROGRAM LINKING]\n"
                      << infoLog << "\n--------------------------------------------------" << std::endl;
        }
    }
}
