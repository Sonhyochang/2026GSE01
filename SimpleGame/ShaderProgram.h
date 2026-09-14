#pragma once
#include "Dependencies/glew.h"
#include <string>

namespace ShaderProgram
{
    // Reads independent .vs / .fs files. The caller owns the linked OpenGL program.
    GLuint
    Load(const std::wstring& directory, const wchar_t* vertexFile, const wchar_t* fragmentFile);
} // namespace ShaderProgram
