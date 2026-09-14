#include "stdafx.h"
#include "MeshCache.h"
#include <cmath>
#include <vector>

MeshCache::~MeshCache()
{
    if (m_VertexBuffer)
    {
        glDeleteBuffers(1, &m_VertexBuffer);
    }
}

bool MeshCache::Initialize()
{
    if (m_VertexBuffer)
    {
        return true;
    }

    constexpr int segments = 20;
    constexpr float tau = 6.2831853f;
    std::vector<Vertex> vertices;
    vertices.reserve(3 + 6 + segments * 3);

    m_Meshes[static_cast<std::size_t>(MeshKind::Triangle)] = {0, 3};
    vertices.insert(vertices.end(), {{0, 0}, {1, 0}, {1, 1}});

    m_Meshes[static_cast<std::size_t>(MeshKind::Quad)] = {static_cast<GLint>(vertices.size()), 6};
    vertices.insert(vertices.end(), {{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}});

    m_Meshes[static_cast<std::size_t>(MeshKind::Ellipse)] = {static_cast<GLint>(vertices.size()),
                                                             segments * 3};
    for (int i = 0; i < segments; ++i)
    {
        const float a = i * tau / segments;
        const float b = (i + 1) * tau / segments;
        vertices.push_back({0.5f, 0.5f});
        vertices.push_back({0.5f + std::cos(a) * 0.5f, 0.5f + std::sin(a) * 0.5f});
        vertices.push_back({0.5f + std::cos(b) * 0.5f, 0.5f + std::sin(b) * 0.5f});
    }

    glGenBuffers(1, &m_VertexBuffer);
    if (!m_VertexBuffer)
    {
        return false;
    }

    glBindBuffer(GL_ARRAY_BUFFER, m_VertexBuffer);
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(vertices.size() * sizeof(Vertex)),
                 vertices.data(),
                 GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    return true;
}
