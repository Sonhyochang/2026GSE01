#pragma once
#include "Dependencies/glew.h"

// Used on the render thread. Count OpenGL submissions, not actors, meshes or instances.
namespace FrameProfiler
{
    void BeginFrame();
    void EndFrame();
    void DrawArrays(GLenum mode, GLint first, GLsizei count);
    void DrawArraysInstanced(GLenum mode, GLint first, GLsizei count, GLsizei instances);
} // namespace FrameProfiler
