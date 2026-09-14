#include "stdafx.h"
#include "ShaderProgram.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>

namespace
{
    GLuint Compile(const std::filesystem::path& path, GLenum type)
    {
        std::ifstream file(path, std::ios::binary);
        if (!file)
        {
            std::wcerr << L"Cannot open shader: " << path.wstring() << L'\n';
            return 0;
        }

        const std::string source((std::istreambuf_iterator<char>(file)),
                                 std::istreambuf_iterator<char>());
        const char* data = source.c_str();
        const GLuint shader = glCreateShader(type);
        if (!shader)
        {
            std::wcerr << L"Cannot create shader: " << path.wstring() << L'\n';
            return 0;
        }

        glShaderSource(shader, 1, &data, nullptr);
        glCompileShader(shader);
        GLint ok = GL_FALSE;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
        if (ok)
        {
            return shader;
        }

        GLint length = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &length);
        std::string log(length > 0 ? length : 1, '\0');
        glGetShaderInfoLog(shader, static_cast<GLsizei>(log.size()), nullptr, log.data());
        std::wcerr << L"Shader compile failed: " << path.wstring() << L'\n';
        std::cerr << log << '\n';
        glDeleteShader(shader);
        return 0;
    }
} // namespace

GLuint ShaderProgram::Load(const std::wstring& directory,
                           const wchar_t* vertexFile,
                           const wchar_t* fragmentFile)
{
    const std::filesystem::path root(directory);
    const GLuint vertex = Compile(root / vertexFile, GL_VERTEX_SHADER);
    if (!vertex)
    {
        return 0;
    }

    const GLuint fragment = Compile(root / fragmentFile, GL_FRAGMENT_SHADER);
    if (!fragment)
    {
        glDeleteShader(vertex);
        return 0;
    }

    GLuint program = glCreateProgram();
    if (program)
    {
        glAttachShader(program, vertex);
        glAttachShader(program, fragment);
        glLinkProgram(program);

        GLint ok = GL_FALSE;
        glGetProgramiv(program, GL_LINK_STATUS, &ok);
        if (!ok)
        {
            GLint length = 0;
            glGetProgramiv(program, GL_INFO_LOG_LENGTH, &length);
            std::string log(length > 0 ? length : 1, '\0');
            glGetProgramInfoLog(program, static_cast<GLsizei>(log.size()), nullptr, log.data());
            std::wcerr << L"Shader link failed: " << vertexFile << L" + " << fragmentFile << L'\n';
            std::cerr << log << '\n';
            glDeleteProgram(program);
            program = 0;
        }
        else
        {
            glDetachShader(program, vertex);
            glDetachShader(program, fragment);
        }
    }

    glDeleteShader(vertex);
    glDeleteShader(fragment);
    return program;
}
