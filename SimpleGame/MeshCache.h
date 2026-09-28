#pragma once
#include "Dependencies/glew.h"
#include <array>
#include <cstddef>
#include <string>

enum class MeshKind
{
    Triangle,
    Quad,
    Ellipse,
    Ring,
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
        float tangentX = 0;
        float tangentY = 0;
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

    bool Initialize(const std::wstring& directory);

    GLuint VertexTexture() const
    {
        return m_VertexTexture;
    }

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
    GLuint m_VertexTexture = 0;
    std::array<Mesh, static_cast<std::size_t>(MeshKind::Count)> m_Meshes{};
};
