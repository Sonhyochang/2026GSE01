#include "stdafx.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "MeshCache.h"
#include "FrameProfiler.h"
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <vector>

namespace
{
    constexpr std::uint32_t Version = 2;
    constexpr std::size_t VertexCount = 3 + 6 + 60 + 384;
    constexpr std::array<std::uint32_t, 8> Layout = {0, 3, 3, 6, 9, 60, 69, 384};

    struct Header
    {
        char magic[8];
        std::uint32_t version;
        std::uint32_t meshCount;
        std::uint32_t vertexCount;
        std::uint32_t checksum;
    };

    static_assert(sizeof(Header) == 24);
    static_assert(sizeof(Layout) == 32);
    static_assert(sizeof(MeshCache::Vertex) == 16);

    std::uint32_t Checksum(const std::vector<MeshCache::Vertex>& vertices)
    {
        std::uint32_t hash = 2166136261u;
        const auto* bytes = reinterpret_cast<const unsigned char*>(vertices.data());
        for (std::size_t i = 0; i < vertices.size() * sizeof(MeshCache::Vertex); ++i)
        {
            hash = (hash ^ bytes[i]) * 16777619u;
        }
        return hash;
    }

    bool Load(const std::filesystem::path& path,
              std::vector<MeshCache::Vertex>& vertices,
              std::string& reason)
    {
        std::ifstream file(path, std::ios::binary | std::ios::ate);
        if (!file)
        {
            reason = "missing_or_unreadable";
            return false;
        }
        const auto expected =
            sizeof(Header) + sizeof(Layout) + VertexCount * sizeof(MeshCache::Vertex);
        if (file.tellg() != static_cast<std::streamoff>(expected))
        {
            reason = "size_mismatch";
            return false;
        }
        file.seekg(0);
        Header header{};
        std::array<std::uint32_t, 8> layout{};
        file.read(reinterpret_cast<char*>(&header), sizeof(header));
        file.read(reinterpret_cast<char*>(layout.data()), sizeof(layout));
        if (!file || std::memcmp(header.magic, "GSEMESH2", 8) || header.version != Version ||
            header.meshCount != 4 || header.vertexCount != VertexCount || layout != Layout)
        {
            reason = "schema_or_layout_mismatch";
            return false;
        }
        vertices.resize(VertexCount);
        file.read(reinterpret_cast<char*>(vertices.data()),
                  VertexCount * sizeof(MeshCache::Vertex));
        if (!file || Checksum(vertices) != header.checksum)
        {
            reason = "checksum_mismatch";
            vertices.clear();
            return false;
        }
        for (const auto& vertex : vertices)
        {
            if (!std::isfinite(vertex.x) || !std::isfinite(vertex.y) ||
                !std::isfinite(vertex.tangentX) || !std::isfinite(vertex.tangentY) ||
                vertex.x < -0.001f || vertex.x > 1.001f || vertex.y < -0.001f ||
                vertex.y > 1.001f || std::abs(vertex.tangentX) > 1 || std::abs(vertex.tangentY) > 1)
            {
                reason = "invalid_vertex";
                vertices.clear();
                return false;
            }
        }
        reason = "hit";
        return true;
    }

    bool Save(const std::filesystem::path& path, const std::vector<MeshCache::Vertex>& vertices)
    {
        std::error_code error;
        std::filesystem::create_directories(path.parent_path(), error);
        if (error)
        {
            return false;
        }
        auto temporary = path;
        temporary += L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
        std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
        const Header header{{'G', 'S', 'E', 'M', 'E', 'S', 'H', '2'},
                            Version,
                            4,
                            static_cast<std::uint32_t>(vertices.size()),
                            Checksum(vertices)};
        file.write(reinterpret_cast<const char*>(&header), sizeof(header));
        file.write(reinterpret_cast<const char*>(Layout.data()), sizeof(Layout));
        file.write(reinterpret_cast<const char*>(vertices.data()),
                   vertices.size() * sizeof(MeshCache::Vertex));
        file.flush();
        bool success = static_cast<bool>(file);
        file.close();
        success = success && !file.fail();
        if (success)
        {
            success = MoveFileExW(temporary.c_str(),
                                  path.c_str(),
                                  MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
        }
        if (!success)
        {
            std::filesystem::remove(temporary, error);
        }
        return success;
    }

    void Generate(std::vector<MeshCache::Vertex>& vertices)
    {
        using Vertex = MeshCache::Vertex;
        constexpr float tau = 6.28318530718f;
        vertices.clear();
        vertices.reserve(VertexCount);
        vertices.insert(vertices.end(), {{0, 0}, {1, 0}, {1, 1}});
        vertices.insert(vertices.end(), {{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}});
        for (int i = 0; i < 20; ++i)
        {
            const float a = i * tau / 20;
            const float b = (i + 1) * tau / 20;
            vertices.push_back({0.5f, 0.5f});
            vertices.push_back({0.5f + std::cos(a) * 0.5f, 0.5f + std::sin(a) * 0.5f});
            vertices.push_back({0.5f + std::cos(b) * 0.5f, 0.5f + std::sin(b) * 0.5f});
        }
        // The pi/4 phase matches the isometric projection of the former 64 line segments.
        // Signed tangents let the shader preserve screen-pixel stroke thickness at any zoom.
        for (int i = 0; i < 64; ++i)
        {
            const float a = i * tau / 64 + tau / 8;
            const float b = (i + 1) * tau / 64 + tau / 8;
            const float px = 0.5f + std::cos(a) * 0.5f;
            const float py = 0.5f + std::sin(a) * 0.5f;
            const float qx = 0.5f + std::cos(b) * 0.5f;
            const float qy = 0.5f + std::sin(b) * 0.5f;
            const float dx = qx - px;
            const float dy = qy - py;
            const Vertex pPlus{px, py, dx, dy}, qPlus{qx, qy, dx, dy};
            const Vertex pMinus{px, py, -dx, -dy}, qMinus{qx, qy, -dx, -dy};
            vertices.insert(vertices.end(), {pPlus, qPlus, qMinus, pPlus, qMinus, pMinus});
        }
        FrameProfiler::Add(FrameProfiler::Counter::MeshBuilds, 4);
    }
} // namespace

MeshCache::~MeshCache()
{
    if (m_VertexTexture)
    {
        glDeleteTextures(1, &m_VertexTexture);
    }
    if (m_VertexBuffer)
    {
        glDeleteBuffers(1, &m_VertexBuffer);
    }
}

bool MeshCache::Initialize(const std::wstring& directory)
{
    if (m_VertexBuffer && m_VertexTexture)
    {
        return true;
    }
    const auto start = std::chrono::steady_clock::now();
    const auto path = std::filesystem::path(directory) / L"primitives_v2.bin";
    std::vector<Vertex> vertices;
    std::string reason;
    auto stage = start;
    const auto stageTime = [&stage]()
    {
        const auto now = std::chrono::steady_clock::now();
        const double elapsed = std::chrono::duration<double, std::milli>(now - stage).count();
        stage = now;
        return std::to_string(elapsed);
    };
    const bool loaded = Load(path, vertices, reason);
    FrameProfiler::Event("mesh_cache read=" + reason + " schema=2 load_cpu_ms=" + stageTime() +
                         " path=" + path.u8string());
    if (!loaded)
    {
        stage = std::chrono::steady_clock::now();
        Generate(vertices);
        FrameProfiler::Event("mesh_cache generated_meshes=4 generate_cpu_ms=" + stageTime());
        stage = std::chrono::steady_clock::now();
        const bool saved = Save(path, vertices);
        FrameProfiler::Event(
            "mesh_cache save=" + std::string(saved ? "ok" : "failed_memory_fallback") +
            " save_cpu_ms=" + stageTime());
    }
    for (std::size_t i = 0; i < m_Meshes.size(); ++i)
    {
        m_Meshes[i] = {static_cast<GLint>(Layout[i * 2]), static_cast<GLsizei>(Layout[i * 2 + 1])};
    }
    stage = std::chrono::steady_clock::now();
    glGenBuffers(1, &m_VertexBuffer);
    glGenTextures(1, &m_VertexTexture);
    if (!m_VertexBuffer || !m_VertexTexture)
    {
        return false;
    }
    glBindBuffer(GL_TEXTURE_BUFFER, m_VertexBuffer);
    glBufferData(
        GL_TEXTURE_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);
    glBindTexture(GL_TEXTURE_BUFFER, m_VertexTexture);
    glTexBuffer(GL_TEXTURE_BUFFER, GL_RGBA32F, m_VertexBuffer);
    glBindTexture(GL_TEXTURE_BUFFER, 0);
    glBindBuffer(GL_TEXTURE_BUFFER, 0);
    const std::string uploadMilliseconds = stageTime();
    const auto milliseconds =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    FrameProfiler::Event("mesh_cache vertices=" + std::to_string(vertices.size()) +
                         " static_gpu_bytes=" + std::to_string(vertices.size() * sizeof(Vertex)) +
                         " upload_cpu_ms=" + uploadMilliseconds +
                         " initialize_cpu_ms=" + std::to_string(milliseconds));
    return true;
}
