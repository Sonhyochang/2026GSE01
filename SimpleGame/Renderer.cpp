#include "stdafx.h"
#include "Renderer.h"
#include "ShaderProgram.h"
#include "FrameProfiler.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iostream>

std::wstring Renderer::ExecutableDirectory()
{
    std::vector<wchar_t> path(32768);
    const DWORD count = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (!count || count >= path.size())
    {
        return L".\\";
    }
    const std::wstring full(path.data(), count);
    return full.substr(0, full.find_last_of(L"\\/") + 1);
}

Renderer::Renderer(int width, int height)
{
    Resize(width, height);
    m_Program =
        ShaderProgram::Load(ExecutableDirectory() + L"Shaders", L"SolidRect.vs", L"SolidRect.fs");
    if (!m_Program)
    {
        return;
    }

    if (!m_MeshCache.Initialize(ExecutableDirectory() + L"Cache"))
    {
        std::cerr << "Cannot initialize the mesh cache.\n";
        return;
    }

    static_assert(sizeof(Instance) == 64,
                  "Instance layout must match the vertex shader attributes.");
    glUseProgram(m_Program);
    glUniform1i(glGetUniformLocation(m_Program, "u_MeshVertices"), 0);
    glUseProgram(0);
    m_Viewport = glGetUniformLocation(m_Program, "u_Viewport");
    m_LinearOutput = glGetUniformLocation(m_Program, "u_LinearOutput");
    glGenVertexArrays(1, &m_Vao);
    glGenBuffers(1, &m_InstanceBuffer);
    if (!m_Vao || !m_InstanceBuffer)
    {
        std::cerr << "Cannot initialize the mesh instance buffer.\n";
        return;
    }

    glBindVertexArray(m_Vao);

    glBindBuffer(GL_ARRAY_BUFFER, m_InstanceBuffer);
    SetInstanceOffset(0);
    for (GLuint attribute = 1; attribute <= 8; ++attribute)
    {
        glEnableVertexAttribArray(attribute);
        glVertexAttribDivisor(attribute, 1);
    }

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    m_Instances.reserve(16384);
    m_Batches.reserve(1024);
    // A separate memory DC avoids making GDI calls on the double-buffered window DC.
    // https://learn.microsoft.com/ko-kr/windows/win32/api/wingdi/nf-wingdi-wglusefontbitmapsw
    m_FontDC = CreateCompatibleDC(nullptr);
    for (int i = 0; i < 2; ++i)
    {
        m_Fonts[i].handle = CreateFontW(i ? -19 : -16,
                                        0,
                                        0,
                                        0,
                                        FW_NORMAL,
                                        FALSE,
                                        FALSE,
                                        FALSE,
                                        HANGEUL_CHARSET,
                                        OUT_DEFAULT_PRECIS,
                                        CLIP_DEFAULT_PRECIS,
                                        NONANTIALIASED_QUALITY,
                                        DEFAULT_PITCH,
                                        L"Malgun Gothic");
    }
    if (!m_FontDC || !m_Fonts[0].handle || !m_Fonts[1].handle)
    {
        std::cerr << "Cannot initialize the Windows Korean font renderer.\n";
    }
    m_PostProcess.Initialize(m_Width, m_Height);
    m_Models.Initialize(ExecutableDirectory() + L"Shaders");
    m_Assets.Reload(ExecutableDirectory());
}

Renderer::~Renderer()
{
    for (auto& font : m_Fonts)
    {
        for (const auto& glyph : font.glyphs)
        {
            if (glyph.second)
            {
                glDeleteLists(glyph.second, 1);
            }
        }
        if (font.handle)
        {
            DeleteObject(font.handle);
        }
    }
    if (m_FontDC)
    {
        DeleteDC(m_FontDC);
    }
    if (m_InstanceBuffer)
    {
        glDeleteBuffers(1, &m_InstanceBuffer);
    }
    if (m_Vao)
    {
        glDeleteVertexArrays(1, &m_Vao);
    }
    if (m_Program)
    {
        glDeleteProgram(m_Program);
    }
}

void Renderer::Resize(int width, int height)
{
    m_Width = std::max(1, width);
    m_Height = std::max(1, height);
    m_PostProcess.Resize(m_Width, m_Height);
    glViewport(0, 0, m_Width, m_Height);
}

void Renderer::Begin()
{
    m_Instances.clear();
    m_Batches.clear();
    m_LastMesh = MeshKind::Count;
    m_ReferenceBatches = 0;
    m_InWorld = true;
    m_RenderingHdr = m_PostProcess.BeginScene();
    const auto& settings = m_PostProcess.settings;
    FrameProfiler::SetRenderState(m_MixedBatching,
                                  m_Width,
                                  m_Height,
                                  m_RenderingHdr,
                                  (settings.bloom ? 1 : 0) | (settings.edgeBlur ? 2 : 0) |
                                      (settings.vignette ? 4 : 0),
                                  settings);
    glDisable(GL_FRAMEBUFFER_SRGB);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    const auto background = [this](float c)
    {
        return !m_RenderingHdr ? c
               : c <= 0.04045f ? c / 12.92f
                               : std::pow((c + 0.055f) / 1.055f, 2.4f);
    };
    glClearColor(background(0.045f), background(0.070f), background(0.083f), 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
}

void Renderer::FinishWorld()
{
    Flush(FlushReason::WorldEnd);
    if (m_RenderingHdr)
    {
        m_PostProcess.Composite();
    }
    m_RenderingHdr = false;
    m_InWorld = false;
    // Subsequent triangles and Windows font bitmaps go directly to the backbuffer.
}

void Renderer::Triangle(Point a, Point b, Point c, Color color)
{
    Queue(MeshKind::Triangle, a, b, c, a, color);
}

void Renderer::Quad(Point a, Point b, Point c, Point d, Color color)
{
    Queue(MeshKind::Quad, a, b, c, d, color);
}

void Renderer::Rect(float x, float y, float w, float h, Color color)
{
    Quad({x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}, color);
}

void Renderer::Ellipse(float x, float y, float rx, float ry, Color color)
{
    Queue(MeshKind::Ellipse,
          {x - rx, y - ry},
          {x + rx, y - ry},
          {x + rx, y + ry},
          {x - rx, y + ry},
          color);
}

void Renderer::Line(Point a, Point b, Color color, float thickness)
{
    const float dx = b.x - a.x;
    const float dy = b.y - a.y;
    const float length = std::sqrt(dx * dx + dy * dy);
    if (length < 0.001f)
    {
        return;
    }
    const float nx = -dy / length * thickness * 0.5f;
    const float ny = dx / length * thickness * 0.5f;
    Quad({a.x + nx, a.y + ny},
         {b.x + nx, b.y + ny},
         {b.x - nx, b.y - ny},
         {a.x - nx, a.y - ny},
         color);
}

void Renderer::Ring(float x, float y, float rx, float ry, Color color, float thickness)
{
    if (rx <= 0 || ry <= 0 || thickness <= 0)
    {
        return;
    }
    Queue(MeshKind::Ring,
          {x - rx, y - ry},
          {x + rx, y - ry},
          {x + rx, y + ry},
          {x - rx, y + ry},
          color,
          thickness);
}

void Renderer::ToggleBatching()
{
    Flush();
    m_MixedBatching = !m_MixedBatching;
    const std::string mode = m_MixedBatching ? "mixed" : "reference";
    FrameProfiler::Event("batch_mode=" + mode);
    std::cout << "[Perf] Batch mode: " << mode << '\n';
}

void Renderer::Queue(
    MeshKind mesh, Point a, Point b, Point c, Point d, Color color, float strokeWidth)
{
    m_Models.Flush(m_Width, m_Height, m_RenderingHdr);
    const auto& geometry = m_MeshCache.Get(mesh);
    // Preserve submission order. Small meshes share a vertex budget; padding is degenerate.
    // Keep the 384-vertex ring separate to avoid padding every world primitive to that size.
    if (mesh != m_LastMesh)
    {
        ++m_ReferenceBatches;
        m_LastMesh = mesh;
    }
    if (m_Batches.empty() ||
        (m_MixedBatching &&
         (m_Batches.back().mesh == MeshKind::Ring) != (mesh == MeshKind::Ring)) ||
        (!m_MixedBatching && m_Batches.back().mesh != mesh))
    {
        m_Batches.push_back({mesh, m_Instances.size(), 0, geometry.count});
    }
    m_Instances.push_back({a, b, c, d, color, geometry.first, geometry.count, strokeWidth});
    ++m_Batches.back().count;
    m_Batches.back().vertexBudget = std::max(m_Batches.back().vertexBudget, geometry.count);
    const FrameProfiler::Counter kinds[] = {FrameProfiler::Counter::Triangles,
                                            FrameProfiler::Counter::Quads,
                                            FrameProfiler::Counter::Ellipses,
                                            FrameProfiler::Counter::Rings};
    FrameProfiler::Add(kinds[static_cast<std::size_t>(mesh)]);
    FrameProfiler::Add(FrameProfiler::Counter::UsefulVertices, geometry.count);
}

void Renderer::SetInstanceOffset(std::size_t first)
{
    const std::size_t base = first * sizeof(Instance);
    const std::size_t offsets[] = {offsetof(Instance, a),
                                   offsetof(Instance, b),
                                   offsetof(Instance, c),
                                   offsetof(Instance, d),
                                   offsetof(Instance, color) + offsetof(Color, r),
                                   offsetof(Instance, color) + offsetof(Color, emission)};
    const GLint components[] = {2, 2, 2, 2, 4, 1};
    for (GLuint i = 0; i < 6; ++i)
    {
        glVertexAttribPointer(i + 1,
                              components[i],
                              GL_FLOAT,
                              GL_FALSE,
                              sizeof(Instance),
                              reinterpret_cast<void*>(base + offsets[i]));
    }
    glVertexAttribIPointer(7,
                           2,
                           GL_INT,
                           sizeof(Instance),
                           reinterpret_cast<void*>(base + offsetof(Instance, meshFirst)));
    glVertexAttribPointer(8,
                          1,
                          GL_FLOAT,
                          GL_FALSE,
                          sizeof(Instance),
                          reinterpret_cast<void*>(base + offsetof(Instance, strokeWidth)));
}

void Renderer::Flush(FlushReason reason)
{
    m_Models.Flush(m_Width, m_Height, m_RenderingHdr);
    if (m_Instances.empty() || !m_Program)
    {
        return;
    }

    FrameProfiler::Scope flushTimer(FrameProfiler::Cpu::Flush);
    FrameProfiler::Add(FrameProfiler::Counter::Flushes);
    FrameProfiler::Add(reason == FlushReason::Text ? FrameProfiler::Counter::TextBarriers
                       : reason == FlushReason::WorldEnd
                           ? FrameProfiler::Counter::WorldBarriers
                           : FrameProfiler::Counter::ExplicitBarriers);
    FrameProfiler::Add(FrameProfiler::Counter::Instances, m_Instances.size());
    FrameProfiler::Add(FrameProfiler::Counter::ReferenceBatches, m_ReferenceBatches);
    glUseProgram(m_Program);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_BUFFER, m_MeshCache.VertexTexture());
    glUniform2f(m_Viewport, static_cast<float>(m_Width), static_cast<float>(m_Height));
    glUniform1i(m_LinearOutput, m_RenderingHdr ? 1 : 0);
    glBindVertexArray(m_Vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_InstanceBuffer);
    const std::size_t bytes = m_Instances.size() * sizeof(Instance);
    {
        FrameProfiler::Scope uploadTimer(FrameProfiler::Cpu::Upload);
        if (bytes > m_InstanceCapacity)
        {
            FrameProfiler::Add(FrameProfiler::Counter::BufferGrowths);
            m_InstanceCapacity =
                std::max(bytes, std::max<std::size_t>(65536, m_InstanceCapacity * 2));
            glBufferData(GL_ARRAY_BUFFER,
                         static_cast<GLsizeiptr>(m_InstanceCapacity),
                         nullptr,
                         GL_STREAM_DRAW);
        }
        glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(bytes), m_Instances.data());
    }
    FrameProfiler::Add(FrameProfiler::Counter::UploadBytes, bytes);

    for (const Batch& batch : m_Batches)
    {
        SetInstanceOffset(batch.first);
        FrameProfiler::DrawArraysInstanced(GL_TRIANGLES,
                                           0,
                                           batch.vertexBudget,
                                           batch.count,
                                           m_InWorld ? FrameProfiler::Counter::WorldDraws
                                                     : FrameProfiler::Counter::UiDraws);
        FrameProfiler::Add(FrameProfiler::Counter::SubmittedVertices,
                           static_cast<std::uint64_t>(batch.vertexBudget) * batch.count);
    }

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    m_Instances.clear();
    m_Batches.clear();
    m_LastMesh = MeshKind::Count;
    m_ReferenceBatches = 0;
}

void Renderer::Text(float x, float y, const std::string& text, Color color, bool large)
{
    WideText(x, y, DecodeUtf8(text), color, large);
}

std::wstring Renderer::DecodeUtf8(const std::string& text)
{
    if (text.empty())
    {
        return {};
    }
    const int bytes = static_cast<int>(text.size());
    const int count =
        MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), bytes, nullptr, 0);
    if (!count)
    {
        return L"[Invalid UTF-8 text]";
    }
    std::wstring wide(count, L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), bytes, &wide[0], count);
    return wide;
}

void Renderer::WideText(float x, float y, const std::wstring& text, Color color, bool large)
{
    if (!m_FontDC || text.empty())
    {
        return;
    }
    Font& font = m_Fonts[large ? 1 : 0];
    if (!font.handle)
    {
        return;
    }
    Flush(FlushReason::Text);
    FrameProfiler::Scope textTimer(FrameProfiler::Cpu::Text);
    FrameProfiler::Add(FrameProfiler::Counter::TextStrings);
    const HGDIOBJ previous = SelectObject(m_FontDC, font.handle);
    glUseProgram(0);
    glColor4f(color.r, color.g, color.b, color.a);
    glWindowPos2f(x, m_Height - y);
    for (wchar_t c : text)
    {
        auto found = font.glyphs.find(c);
        if (found == font.glyphs.end())
        {
            FrameProfiler::Add(FrameProfiler::Counter::GlyphMisses);
            GLuint list = glGenLists(1);
            if (list && !wglUseFontBitmapsW(m_FontDC, static_cast<DWORD>(c), 1, list))
            {
                std::cerr << "Cannot create font glyph: " << static_cast<unsigned>(c) << '\n';
                glDeleteLists(list, 1);
                list = 0;
            }
            found = font.glyphs.emplace(c, list).first;
        }
        if (found->second)
        {
            FrameProfiler::Add(FrameProfiler::Counter::GlyphCalls);
            glCallList(found->second);
        }
        else
        {
            // Preserve spacing even if a driver cannot rasterize an individual glyph.
            SIZE extent{};
            GetTextExtentPoint32W(m_FontDC, &c, 1, &extent);
            glBitmap(0, 0, 0, 0, static_cast<float>(extent.cx), 0, nullptr);
        }
    }
    SelectObject(m_FontDC, previous);
}

void Renderer::TextWrapped(
    float x, float y, float width, float lineHeight, const std::string& text, Color color)
{
    if (!m_FontDC || !m_Fonts[0].handle)
    {
        return;
    }
    const std::wstring wide = DecodeUtf8(text);
    std::size_t offset = 0;
    while (offset < wide.size())
    {
        if (wide[offset] == L'\n')
        {
            ++offset;
            y += lineHeight;
            continue;
        }
        const std::size_t newline = wide.find(L'\n', offset);
        const std::size_t end = newline == std::wstring::npos ? wide.size() : newline;
        const int length = static_cast<int>(end - offset);
        int fit = 0;
        SIZE extent{};
        const HGDIOBJ previous = SelectObject(m_FontDC, m_Fonts[0].handle);
        const BOOL measured = GetTextExtentExPointW(m_FontDC,
                                                    wide.data() + offset,
                                                    length,
                                                    std::max(1, static_cast<int>(width)),
                                                    &fit,
                                                    nullptr,
                                                    &extent);
        SelectObject(m_FontDC, previous);
        if (!measured)
        {
            return;
        }
        std::size_t take = static_cast<std::size_t>(std::max(1, fit));
        if (take < static_cast<std::size_t>(length))
        {
            const auto space = wide.find_last_of(L" \t", offset + take - 1);
            if (space != std::wstring::npos && space > offset)
            {
                take = space - offset;
            }
        }
        WideText(x, y, wide.substr(offset, take), color, false);
        offset += take;
        while (offset < wide.size() && (wide[offset] == L' ' || wide[offset] == L'\t'))
        {
            ++offset;
        }
        if (offset < wide.size() && wide[offset] == L'\n')
        {
            ++offset;
        }
        y += lineHeight;
    }
}

AssetLibrary& Renderer::Assets()
{
    return m_Assets;
}

bool Renderer::ReloadAssets()
{
    Flush();
    if (!m_Assets.Reload(ExecutableDirectory()))
    {
        return false;
    }
    m_Models.ClearAssets();
    return true;
}

bool Renderer::Model(const std::string& id,
                     const ModelProjection& projection,
                     const ModelStyle& style,
                     const std::string& clip,
                     float time,
                     const GltfPose* supplied)
{
    if (!std::isfinite(projection.scale) || projection.scale <= 0 ||
        !std::isfinite(projection.zoom) || projection.zoom <= 0 || !std::isfinite(projection.x) ||
        !std::isfinite(projection.y) || !std::isfinite(projection.depth) ||
        !std::isfinite(projection.yaw))
    {
        return false;
    }
    const auto asset = m_Assets.Get(id);
    if (!asset)
    {
        return false;
    }
    const GltfPose* pose = supplied ? supplied : &asset->bindPose;
    if (!supplied && !clip.empty())
    {
        int index = asset->FindClip(clip);
        const bool striking = clip == "animal_strike";
        if (striking && index < 0)
        {
            index = asset->FindClip("attack");
        }
        const bool proceduralStrike = striking && index < 0;
        if (index < 0)
        {
            index = asset->FindClip("idle");
        }
        if (index >= 0)
        {
            asset->Sample(index, time, !striking, m_ModelPose);
            if (proceduralStrike)
            {
                PoseAnimalStrike(*asset, m_ModelPose, time);
            }
            pose = &m_ModelPose;
        }
    }
    if (!m_Instances.empty())
    {
        Flush();
    }
    if (m_Models.Queue(asset, *pose, projection, style))
    {
        return true;
    }
    // Exhaustion of this frame's pose palette can be handled by ending the current run.
    m_Models.Flush(m_Width, m_Height, m_RenderingHdr);
    if (m_Models.Queue(asset, *pose, projection, style))
    {
        return true;
    }
    m_Assets.WarnOnce("gpu:" + id, "model GPU cache/palette unavailable: " + id);
    return false;
}

bool Renderer::Appearance(const std::string& key,
                          const std::string& sourceName,
                          const ModelProjection& projection,
                          const std::string& clip,
                          float time,
                          const ModelMath::Vec4& tint,
                          const BowMotion* bow,
                          BowHands* hands)
{
    const auto* appearance = m_Assets.Appearance(key, sourceName);
    if (!appearance)
    {
        m_Assets.WarnOnce("appearance:" + key,
                          "appearance binding missing or source name differs: " + key);
        return false;
    }
    if (!appearance->riggedAsset.empty())
    {
        const auto asset = m_Assets.Get(appearance->riggedAsset);
        if (!asset || !m_Models.Prepare(asset))
        {
            return false;
        }
        int index = asset->FindClip(clip);
        if (index < 0)
        {
            index = asset->FindClip("idle");
        }
        const GltfPose* pose = &asset->bindPose;
        if (index >= 0)
        {
            asset->Sample(index, time, true, m_ModelPose);
            if (bow && hands)
            {
                PoseArcher(*asset, m_ModelPose, *bow, *hands);
            }
            pose = &m_ModelPose;
        }
        auto style = appearance->style;
        style.tint = tint;
        const auto* selection =
            appearance->selectedNodes.empty() ? nullptr : &appearance->selectedNodes;
        if (!m_Instances.empty())
        {
            Flush();
        }
        if (m_Models.Queue(asset, *pose, projection, style, selection))
        {
            return true;
        }
        m_Models.Flush(m_Width, m_Height, m_RenderingHdr);
        return m_Models.Queue(asset, *pose, projection, style, selection);
    }
    // Resolve the whole outfit before submitting any of it, so a missing part uses one fallback.
    for (const auto& id : appearance->assets)
    {
        if (!m_Assets.Get(id))
        {
            return false;
        }
        if (!m_Models.Prepare(m_Assets.Get(id)))
        {
            m_Assets.WarnOnce("gpu:" + id, "model GPU cache/palette unavailable: " + id);
            return false;
        }
    }
    auto style = appearance->style;
    style.tint = tint;
    for (const auto& id : appearance->assets)
    {
        if (!Model(id, projection, style, clip, time))
        {
            return false;
        }
    }
    return !appearance->assets.empty();
}
