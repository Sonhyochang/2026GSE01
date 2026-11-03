#pragma once
#include "Dependencies/glew.h"
#include <chrono>
#include <cstdint>
#include <string>

struct PostProcessSettings;

// Render-thread instrumentation. The background writer only receives completed text blocks.
namespace FrameProfiler
{
    enum class Counter
    {
        DrawCalls,
        WorldDraws,
        UiDraws,
        CopyDraws,
        ExtractDraws,
        BlurDraws,
        CompositeDraws,
        Instances,
        ReferenceBatches,
        UsefulVertices,
        SubmittedVertices,
        UploadBytes,
        BufferGrowths,
        Flushes,
        TextBarriers,
        WorldBarriers,
        ExplicitBarriers,
        TextStrings,
        GlyphCalls,
        GlyphMisses,
        MeshBuilds,
        SceneVisited,
        SceneCulled,
        SceneDrawn,
        GpuSkipped,
        Triangles,
        Quads,
        Ellipses,
        Rings,
        Count
    };

    enum class Cpu
    {
        Update,
        SceneUpdate,
        SceneDraw,
        GatherSort,
        Flush,
        Upload,
        PostProcess,
        Text,
        Swap,
        Count
    };

    class Scope
    {
    public:
        explicit Scope(Cpu section);
        ~Scope();
        Scope(const Scope&) = delete;
        Scope& operator=(const Scope&) = delete;

    private:
        Cpu m_Section;
        std::chrono::steady_clock::time_point m_Start;
    };

    void Initialize(const std::wstring& directory);
    void Shutdown();
    void Event(const std::string& message);
    void Add(Counter counter, std::uint64_t amount = 1);
    void SetScene(int scene, std::uint32_t seed, float zoom, double cameraX, double cameraY);
    void SetRenderState(bool mixed,
                        int width,
                        int height,
                        bool hdr,
                        int effectMask,
                        const PostProcessSettings& settings);
    void BeginFrame();
    void DiscardPendingCpu();
    void EndGpu();
    void EndFrame();
    void
    DrawArrays(GLenum mode, GLint first, GLsizei count, Counter pass = Counter::CompositeDraws);
    void DrawArraysInstanced(GLenum mode,
                             GLint first,
                             GLsizei count,
                             GLsizei instances,
                             Counter pass = Counter::WorldDraws);
} // namespace FrameProfiler
