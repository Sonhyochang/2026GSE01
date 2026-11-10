#include "stdafx.h"
#include "ModelRenderer.h"
#include "ShaderProgram.h"
#include "FrameProfiler.h"
#include <cstddef>

ModelRenderer::~ModelRenderer()
{
    const GLuint buffers[] = {m_VertexBuffer, m_PoseBuffer, m_InstancesBuffer};
    const GLuint textures[] = {m_VertexTexture, m_PoseTexture};
    glDeleteBuffers(3, buffers);
    glDeleteTextures(2, textures);
    if (m_Vao)
    {
        glDeleteVertexArrays(1, &m_Vao);
    }
    if (m_Program)
    {
        glDeleteProgram(m_Program);
    }
}

bool ModelRenderer::Initialize(const std::wstring& directory)
{
    m_Program = ShaderProgram::Load(directory, L"Model.vs", L"Model.fs");
    if (!m_Program)
    {
        return false;
    }
    glGetIntegerv(GL_MAX_TEXTURE_BUFFER_SIZE, &m_MaxTexels);
    glGenVertexArrays(1, &m_Vao);
    glGenBuffers(1, &m_VertexBuffer);
    glGenBuffers(1, &m_PoseBuffer);
    glGenBuffers(1, &m_InstancesBuffer);
    glGenTextures(1, &m_VertexTexture);
    glGenTextures(1, &m_PoseTexture);
    glBindVertexArray(m_Vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_InstancesBuffer);
    Attributes(0);
    for (GLuint i = 1; i <= 10; ++i)
    {
        glEnableVertexAttribArray(i);
        glVertexAttribDivisor(i, 1);
    }
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    static_assert(sizeof(GltfVertex) == 128, "Model.vs fetches eight RGBA texels per vertex");
    static_assert(sizeof(Instance) == 160, "Model instance attribute layout");
    m_Ready = m_Vao && m_VertexBuffer && m_PoseBuffer && m_InstancesBuffer && m_VertexTexture &&
              m_PoseTexture;
    return m_Ready;
}

const ModelRenderer::Uploaded* ModelRenderer::Upload(std::shared_ptr<const GltfAsset> asset)
{
    const auto cached = m_Uploaded.find(asset.get());
    if (cached != m_Uploaded.end())
    {
        return &cached->second;
    }
    std::size_t total = m_Vertices.size();
    for (const auto& mesh : asset->meshes)
    {
        for (const auto& primitive : mesh)
        {
            total += primitive.vertices.size();
        }
    }
    if (total > static_cast<std::size_t>(m_MaxTexels) / 8)
    {
        return nullptr;
    }
    const std::size_t previous = m_Vertices.size();
    Uploaded upload;
    upload.owner = asset;
    for (const auto& mesh : asset->meshes)
    {
        std::vector<Range> ranges;
        for (const auto& primitive : mesh)
        {
            ranges.push_back({static_cast<GLint>(m_Vertices.size()),
                              static_cast<GLsizei>(primitive.vertices.size())});
            m_Vertices.insert(
                m_Vertices.end(), primitive.vertices.begin(), primitive.vertices.end());
        }
        upload.meshes.push_back(std::move(ranges));
    }
    m_Dirty = true;
    FrameProfiler::Event("model_gpu_cache added_vertices=" + std::to_string(total - previous) +
                         " total_vertices=" + std::to_string(m_Vertices.size()));
    return &m_Uploaded.emplace(asset.get(), std::move(upload)).first->second;
}

bool ModelRenderer::Queue(std::shared_ptr<const GltfAsset> asset,
                          const GltfPose& pose,
                          const ModelProjection& p,
                          const ModelStyle& style,
                          const std::vector<int>* selectedNodes)
{
    if (!m_Ready || !asset || pose.global.size() != asset->nodes.size())
    {
        return false;
    }
    const auto* geometry = Upload(asset);
    if (!geometry)
    {
        return false;
    }
    const auto selected = [&](std::size_t n)
    {
        return !selectedNodes ||
               std::find(selectedNodes->begin(), selectedNodes->end(), static_cast<int>(n)) !=
                   selectedNodes->end();
    };
    std::vector<int> offsets(asset->skins.size(), -1);
    std::size_t matrices = m_Palettes.size();
    for (std::size_t n = 0; n < asset->nodes.size(); ++n)
    {
        const auto& node = asset->nodes[n];
        if (selected(n) && node.visible && node.mesh >= 0 && node.skin >= 0 &&
            offsets[node.skin] < 0)
        {
            offsets[node.skin] = 0;
            matrices += asset->skins[node.skin].joints.size();
        }
    }
    if (matrices > static_cast<std::size_t>(m_MaxTexels) / 4)
    {
        return false;
    }
    std::fill(offsets.begin(), offsets.end(), -1);
    for (std::size_t n = 0; n < asset->nodes.size(); ++n)
    {
        const auto& node = asset->nodes[n];
        if (!selected(n) || !node.visible || node.mesh < 0)
        {
            continue;
        }
        GLint palette = 0;
        GLint jointCount = 0;
        if (node.skin >= 0)
        {
            const auto& skin = asset->skins[node.skin];
            jointCount = static_cast<GLint>(skin.joints.size());
            if (offsets[node.skin] < 0)
            {
                offsets[node.skin] = static_cast<int>(m_Palettes.size());
                for (std::size_t j = 0; j < skin.joints.size(); ++j)
                {
                    m_Palettes.push_back(
                        ModelMath::Multiply(pose.global[skin.joints[j]], skin.inverseBind[j]));
                }
            }
            palette = offsets[node.skin];
        }
        for (const auto& range : geometry->meshes[node.mesh])
        {
            if (!range.count)
            {
                continue;
            }
            Instance instance;
            instance.origin = {p.x, p.y, p.scale * p.zoom, p.depth};
            instance.rotation = {std::cos(p.yaw), std::sin(p.yaw), p.scale, 0};
            instance.geometry = {range.first, range.count, palette, jointCount};
            instance.cloth = style.cloth;
            instance.skin = style.skin;
            instance.tint = style.tint;
            // Skin matrices already map mesh-local coordinates into the glTF scene.
            // Rigid nodes use their own global matrix exactly once.
            instance.node = node.skin >= 0 ? ModelMath::Identity() : pose.global[n];
            GLsizei budget = 96;
            while (budget < range.count)
            {
                budget *= 2;
            }
            if (m_Batches.empty() || budget > m_Batches.back().budget * 2 ||
                m_Batches.back().budget > budget * 2)
            {
                m_Batches.push_back({m_Instances.size(), 0, budget});
            }
            m_Batches.back().budget = std::max(m_Batches.back().budget, budget);
            ++m_Batches.back().count;
            m_Instances.push_back(instance);
            FrameProfiler::Add(FrameProfiler::Counter::UsefulVertices, range.count);
        }
    }
    return true;
}

void ModelRenderer::Attributes(std::size_t first)
{
    const std::size_t base = first * sizeof(Instance);
    const std::size_t offsets[] = {offsetof(Instance, origin),
                                   offsetof(Instance, rotation),
                                   offsetof(Instance, geometry),
                                   offsetof(Instance, cloth),
                                   offsetof(Instance, skin),
                                   offsetof(Instance, tint)};
    for (GLuint i = 0; i < 6; ++i)
    {
        const auto pointer = reinterpret_cast<void*>(base + offsets[i]);
        if (i == 2)
        {
            glVertexAttribIPointer(i + 1, 4, GL_INT, sizeof(Instance), pointer);
        }
        else
        {
            glVertexAttribPointer(i + 1, 4, GL_FLOAT, GL_FALSE, sizeof(Instance), pointer);
        }
    }
    for (GLuint i = 0; i < 4; ++i)
    {
        glVertexAttribPointer(7 + i,
                              4,
                              GL_FLOAT,
                              GL_FALSE,
                              sizeof(Instance),
                              reinterpret_cast<void*>(base + offsetof(Instance, node) + i * 16));
    }
}

void ModelRenderer::Flush(int width, int height, bool hdr)
{
    if (m_Instances.empty())
    {
        return;
    }
    FrameProfiler::Scope timer(FrameProfiler::Cpu::Flush);
    const auto upload =
        [](GLuint buffer, GLenum target, const void* data, std::size_t bytes, std::size_t& capacity)
    {
        glBindBuffer(target, buffer);
        if (bytes > capacity)
        {
            capacity = std::max(bytes, std::max<std::size_t>(65536, capacity * 2));
            glBufferData(target, static_cast<GLsizeiptr>(capacity), nullptr, GL_DYNAMIC_DRAW);
            FrameProfiler::Add(FrameProfiler::Counter::BufferGrowths);
        }
        if (bytes)
        {
            glBufferSubData(target, 0, static_cast<GLsizeiptr>(bytes), data);
        }
        FrameProfiler::Add(FrameProfiler::Counter::UploadBytes, bytes);
    };
    if (m_Dirty)
    {
        upload(m_VertexBuffer,
               GL_TEXTURE_BUFFER,
               m_Vertices.data(),
               m_Vertices.size() * sizeof(GltfVertex),
               m_VertexCapacity);
        m_Dirty = false;
    }
    // A nonempty identity palette keeps the sampler backed for static models too.
    if (m_Palettes.empty())
    {
        m_Palettes.push_back(ModelMath::Identity());
    }
    upload(m_PoseBuffer,
           GL_TEXTURE_BUFFER,
           m_Palettes.data(),
           m_Palettes.size() * sizeof(ModelMath::Mat4),
           m_PoseCapacity);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_BUFFER, m_VertexTexture);
    glTexBuffer(GL_TEXTURE_BUFFER, GL_RGBA32F, m_VertexBuffer);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_BUFFER, m_PoseTexture);
    glTexBuffer(GL_TEXTURE_BUFFER, GL_RGBA32F, m_PoseBuffer);
    glUseProgram(m_Program);
    glUniform1i(glGetUniformLocation(m_Program, "u_Vertices"), 0);
    glUniform1i(glGetUniformLocation(m_Program, "u_Poses"), 1);
    glUniform2f(glGetUniformLocation(m_Program, "u_Viewport"),
                static_cast<float>(width),
                static_cast<float>(height));
    glUniform1i(glGetUniformLocation(m_Program, "u_Hdr"), hdr ? 1 : 0);
    glBindVertexArray(m_Vao);
    upload(m_InstancesBuffer,
           GL_ARRAY_BUFFER,
           m_Instances.data(),
           m_Instances.size() * sizeof(Instance),
           m_InstanceCapacity);
    // Begin a local 3D depth layer between 2D painter-order barriers.
    glDepthMask(GL_TRUE);
    glClearDepth(1);
    glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDisable(GL_CULL_FACE);
    for (const auto& batch : m_Batches)
    {
        Attributes(batch.first);
        FrameProfiler::DrawArraysInstanced(
            GL_TRIANGLES, 0, batch.budget, batch.count, FrameProfiler::Counter::WorldDraws);
        FrameProfiler::Add(FrameProfiler::Counter::SubmittedVertices,
                           static_cast<std::uint64_t>(batch.budget) * batch.count);
    }
    FrameProfiler::Add(FrameProfiler::Counter::Instances, m_Instances.size());
    FrameProfiler::Add(FrameProfiler::Counter::Flushes);
    glDisable(GL_DEPTH_TEST);
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glActiveTexture(GL_TEXTURE0);
    m_Instances.clear();
    m_Palettes.clear();
    m_Batches.clear();
}

void ModelRenderer::ClearAssets()
{
    m_Uploaded.clear();
    m_Vertices.clear();
    m_Instances.clear();
    m_Palettes.clear();
    m_Batches.clear();
    m_Dirty = false;
}

bool ModelRenderer::Prepare(std::shared_ptr<const GltfAsset> asset)
{
    if (!m_Ready || !asset)
    {
        return false;
    }
    std::size_t matrices = 0;
    for (const auto& node : asset->nodes)
    {
        if (node.visible && node.mesh >= 0 && node.skin >= 0)
        {
            matrices += asset->skins[node.skin].joints.size();
        }
    }
    return matrices <= static_cast<std::size_t>(m_MaxTexels) / 4 && Upload(asset) != nullptr;
}
