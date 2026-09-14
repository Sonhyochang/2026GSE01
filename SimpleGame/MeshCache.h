#pragma once
#include "Dependencies/glew.h"
#include <array>
#include <cstddef>

enum class MeshKind
{
    Triangle,
    Quad,
    Ellipse,
    Count
};

// Unit meshes share one immutable GPU buffer. Camera, color and animation are instance data.
class MeshCache
{
public:
    struct Vertex
    {
        float x;
        float y;
    };

    struct Mesh
    {
        GLint first = 0;
        GLsizei count = 0;
    };

    MeshCache() = default;
    ~MeshCache();
    MeshCache(const MeshCache&) = delete;
    MeshCache& operator=(const MeshCache&) = delete;

    bool Initialize();

    GLuint VertexBuffer() const
    {
        return m_VertexBuffer;
    }

    const Mesh& Get(MeshKind kind) const
    {
        return m_Meshes[static_cast<std::size_t>(kind)];
    }

private:
    GLuint m_VertexBuffer = 0;
    std::array<Mesh, static_cast<std::size_t>(MeshKind::Count)> m_Meshes{};
};
