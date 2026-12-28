#include "horizon/Shader.hpp"

#include <glad/gl.h>

#include <iostream>

namespace horizon
{
    Shader::Shader()
        : programId(0)
    {
    }

    Shader::~Shader()
    {
        destroy();
    }

    unsigned int Shader::compileShader(
        unsigned int type,
        const std::string& source
    )
    {
        unsigned int shader = glCreateShader(type);

        const char* sourceCode = source.c_str();
        glShaderSource(shader, 1, &sourceCode, nullptr);
        glCompileShader(shader);

        int success = 0;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &success);

        if (!success)
        {
            char infoLog[1024] = {};
            glGetShaderInfoLog(shader, sizeof(infoLog), nullptr, infoLog);

            std::cerr << "Horizon Shader Compilation Error:\n"
                      << infoLog << '\n';

            glDeleteShader(shader);
            return 0;
        }

        return shader;
    }

    bool Shader::create(
        const std::string& vertexSource,
        const std::string& fragmentSource
    )
    {
        destroy();

        unsigned int vertexShader =
            compileShader(GL_VERTEX_SHADER, vertexSource);

        if (vertexShader == 0)
        {
            return false;
        }

        unsigned int fragmentShader =
            compileShader(GL_FRAGMENT_SHADER, fragmentSource);

        if (fragmentShader == 0)
        {
            glDeleteShader(vertexShader);
            return false;
        }

        programId = glCreateProgram();

        glAttachShader(programId, vertexShader);
        glAttachShader(programId, fragmentShader);
        glLinkProgram(programId);

        int success = 0;
        glGetProgramiv(programId, GL_LINK_STATUS, &success);

        glDeleteShader(vertexShader);
        glDeleteShader(fragmentShader);

        if (!success)
        {
            char infoLog[1024] = {};
            glGetProgramInfoLog(
                programId,
                sizeof(infoLog),
                nullptr,
                infoLog
            );

            std::cerr << "Horizon Shader Linking Error:\n"
                      << infoLog << '\n';

            glDeleteProgram(programId);
            programId = 0;

            return false;
        }

        std::cout << "Horizon Shader compiled and linked successfully!\n";
        return true;
    }

    void Shader::use() const
    {
        if (programId != 0)
        {
            glUseProgram(programId);
        }
    }

    void Shader::destroy()
    {
        uniformCache.clear();
        if (programId != 0)
        {
            glDeleteProgram(programId);
            programId = 0;
        }
    }

    int Shader::getUniformLocation(const std::string& name) const
    {
        if (programId == 0)
        {
            return -1;
        }

        const auto it = uniformCache.find(name);
        if (it != uniformCache.end())
        {
            return it->second;
        }

        const int location = glGetUniformLocation(programId, name.c_str());
        uniformCache.emplace(name, location);
        return location;
    }

    void Shader::setBool(const std::string& name, bool value) const
    {
        const int loc = getUniformLocation(name);
        if (loc >= 0) glUniform1i(loc, value ? 1 : 0);
    }

    void Shader::setInt(const std::string& name, int value) const
    {
        const int loc = getUniformLocation(name);
        if (loc >= 0) glUniform1i(loc, value);
    }

    void Shader::setFloat(const std::string& name, float value) const
    {
        const int loc = getUniformLocation(name);
        if (loc >= 0) glUniform1f(loc, value);
    }

    void Shader::setMat3(const std::string& name, const float* value) const
    {
        const int loc = getUniformLocation(name);
        if (loc >= 0) glUniformMatrix3fv(loc, 1, GL_FALSE, value);
    }

    void Shader::setMat4(const std::string& name, const float* value) const
    {
        const int loc = getUniformLocation(name);
        if (loc >= 0) glUniformMatrix4fv(loc, 1, GL_FALSE, value);
    }

    void Shader::setVec2(
        const std::string& name,
        float x,
        float y
    ) const
    {
        const int loc = getUniformLocation(name);
        if (loc >= 0) glUniform2f(loc, x, y);
    }

    void Shader::setVec3(
        const std::string& name,
        float x,
        float y,
        float z
    ) const
    {
        const int loc = getUniformLocation(name);
        if (loc >= 0) glUniform3f(loc, x, y, z);
    }

    unsigned int Shader::id() const
    {
        return programId;
    }
}
