#include "stdafx.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "FrameProfiler.h"
#include "PostProcess.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <locale>
#include <mutex>
#include <sstream>
#include <thread>
#include <system_error>
#include <utility>

namespace
{
    using Clock = std::chrono::steady_clock;
    using Counter = FrameProfiler::Counter;
    using Cpu = FrameProfiler::Cpu;
    constexpr std::size_t CounterCount = static_cast<std::size_t>(Counter::Count);
    constexpr std::size_t CpuCount = static_cast<std::size_t>(Cpu::Count);
    constexpr const char* CounterNames[] = {"drawcalls",
                                            "world_draws",
                                            "ui_draws",
                                            "copy_draws",
                                            "extract_draws",
                                            "blur_draws",
                                            "composite_draws",
                                            "instances",
                                            "reference_batches",
                                            "useful_vertices",
                                            "submitted_vertices",
                                            "upload_bytes",
                                            "buffer_growths",
                                            "flushes",
                                            "text_barriers",
                                            "world_barriers",
                                            "explicit_barriers",
                                            "text_strings",
                                            "glyph_calls",
                                            "glyph_misses",
                                            "mesh_builds",
                                            "scene_visited",
                                            "scene_culled",
                                            "scene_drawn",
                                            "gpu_skipped",
                                            "triangles",
                                            "quads",
                                            "ellipses",
                                            "rings"};
    constexpr const char* CpuNames[] = {"update_ms",
                                        "scene_update_ms",
                                        "scene_draw_ms",
                                        "gather_sort_ms",
                                        "flush_ms",
                                        "upload_ms",
                                        "postprocess_ms",
                                        "text_ms",
                                        "swap_ms"};
    static_assert(std::size(CounterNames) == CounterCount);
    static_assert(std::size(CpuNames) == CpuCount);

    struct Block
    {
        int stream;
        std::string text;
    };

    // Bounded producer queue: the render thread never waits for disk I/O.
    class LogWriter
    {
    public:
        bool Open(const std::filesystem::path& prefix)
        {
            const wchar_t* suffixes[] = {L"_frames.csv", L"_gpu.csv", L"_events.log"};
            for (int i = 0; i < 3; ++i)
            {
                auto path = prefix;
                path += suffixes[i];
                m_Files[i].open(path, std::ios::binary);
                if (!m_Files[i])
                {
                    for (auto& file : m_Files)
                    {
                        file.close();
                    }
                    return false;
                }
            }
            try
            {
                m_Thread = std::thread(
                    [this]
                    {
                        Run();
                    });
            }
            catch (const std::system_error&)
            {
                for (auto& file : m_Files)
                {
                    file.close();
                }
                return false;
            }
            return true;
        }

        void Submit(int stream, std::string text)
        {
            if (text.empty() || !m_Thread.joinable())
            {
                return;
            }
            std::lock_guard<std::mutex> lock(m_Mutex);
            if (m_Queue.size() >= 32)
            {
                ++dropped;
                return;
            }
            m_Queue.push_back({stream, std::move(text)});
            m_Ready.notify_one();
        }

        void Close()
        {
            if (!m_Thread.joinable())
            {
                return;
            }
            {
                std::lock_guard<std::mutex> lock(m_Mutex);
                m_Stop = true;
            }
            m_Ready.notify_one();
            m_Thread.join();
            for (auto& file : m_Files)
            {
                file.close();
            }
        }

        ~LogWriter()
        {
            Close();
        }

        std::atomic<std::uint64_t> dropped{0};
        std::atomic<bool> failed{false};

    private:
        void Run()
        {
            for (;;)
            {
                Block block;
                {
                    std::unique_lock<std::mutex> lock(m_Mutex);
                    m_Ready.wait(lock,
                                 [this]
                                 {
                                     return m_Stop || !m_Queue.empty();
                                 });
                    if (m_Queue.empty() && m_Stop)
                    {
                        return;
                    }
                    block = std::move(m_Queue.front());
                    m_Queue.pop_front();
                }
                auto& file = m_Files[block.stream];
                file << block.text;
                file.flush();
                if (!file)
                {
                    failed = true;
                }
            }
        }

        std::ofstream m_Files[3];
        std::mutex m_Mutex;
        std::condition_variable m_Ready;
        std::deque<Block> m_Queue;
        std::thread m_Thread;
        bool m_Stop = false;
    } writer;

    struct Query
    {
        GLuint id = 0;
        std::uint64_t frame = 0;
        bool pending = false;
    };

    std::array<Query, 8> queries;
    int activeQuery = -1;
    bool initialized = false;
    bool inFrame = false;
    bool fileLogging = false;
    std::uint64_t frameId = 0;
    std::array<std::uint64_t, CounterCount> counters{};
    std::array<double, CpuCount> cpu{}, pendingCpu{};
    Clock::time_point sessionStart, frameStart, previousFrame, windowStart;
    double intervalMs = 0;
    std::uint64_t windowFrames = 0, totalDraws = 0, minDraws = 0, maxDraws = 0;
    double gpuSum = 0;
    std::uint64_t gpuSamples = 0;
    int scene = 0, width = 0, height = 0, effects = 0;
    std::uint32_t seed = 0;
    float zoom = 1;
    double cameraX = 0, cameraY = 0;
    PostProcessSettings effectSettings;
    bool mixed = true, hdr = false;
    std::string frameRows, gpuRows;

    double Milliseconds(Clock::duration duration)
    {
        return std::chrono::duration<double, std::milli>(duration).count();
    }

    void PollGpu()
    {
        for (auto& query : queries)
        {
            if (!query.pending)
            {
                continue;
            }
            GLint ready = GL_FALSE;
            glGetQueryObjectiv(query.id, GL_QUERY_RESULT_AVAILABLE, &ready);
            if (!ready)
            {
                continue;
            }
            GLuint64 nanoseconds = 0;
            glGetQueryObjectui64v(query.id, GL_QUERY_RESULT, &nanoseconds);
            const double ms = static_cast<double>(nanoseconds) / 1000000.0;
            gpuRows += std::to_string(query.frame) + "," + std::to_string(ms) + "\n";
            gpuSum += ms;
            ++gpuSamples;
            query.pending = false;
        }
    }

    void SubmitRows()
    {
        writer.Submit(0, std::move(frameRows));
        writer.Submit(1, std::move(gpuRows));
        frameRows.clear();
        gpuRows.clear();
    }
} // namespace

FrameProfiler::Scope::Scope(Cpu section)
    : m_Section(section),
      m_Start(Clock::now())
{
}

FrameProfiler::Scope::~Scope()
{
    auto& values = inFrame ? cpu : pendingCpu;
    values[static_cast<std::size_t>(m_Section)] += Milliseconds(Clock::now() - m_Start);
}

void FrameProfiler::Initialize(const std::wstring& directory)
{
    if (initialized)
    {
        return;
    }
    initialized = true;
    sessionStart = windowStart = Clock::now();
    SYSTEMTIME time{};
    GetLocalTime(&time);
    std::wostringstream name;
    name << L"perf_" << time.wYear << std::setfill(L'0') << std::setw(2) << time.wMonth
         << std::setw(2) << time.wDay << L'_' << std::setw(2) << time.wHour << std::setw(2)
         << time.wMinute << std::setw(2) << time.wSecond << L'_' << GetCurrentProcessId();
    std::error_code error;
    std::filesystem::create_directories(directory, error);
    fileLogging = !error && writer.Open(std::filesystem::path(directory) / name.str());
    writer.failed = !fileLogging;
    if (!fileLogging)
    {
        std::cerr << "[Perf] Cannot open log files; console logging remains active.\n";
    }
    std::string header = "frame_id,time_s,interval_ms,display_cpu_ms,scene,seed,zoom,mixed_batch,"
                         "width,height,hdr,effect_mask,camera_x,camera_y,exposure,bloom_strength,"
                         "bloom_threshold,bloom_radius,vignette_strength,edge_blur_strength";
    for (const char* column : CounterNames)
    {
        header += std::string(",") + column;
    }
    for (const char* column : CpuNames)
    {
        header += std::string(",") + column;
    }
    header += ",log_dropped_blocks,log_io_failed\n";
    writer.Submit(0, header);
    writer.Submit(1, "frame_id,gpu_ms\n");
    GLint bits = 0;
    glGetQueryiv(GL_TIME_ELAPSED, GL_QUERY_COUNTER_BITS, &bits);
    if (bits > 0)
    {
        for (auto& query : queries)
        {
            glGenQueries(1, &query.id);
        }
    }
    Event("schema=2 build=" __DATE__ " " __TIME__);
#ifdef _DEBUG
    Event("configuration=Debug");
#else
    Event("configuration=Release");
#endif
    for (const auto key : {GL_VENDOR, GL_RENDERER, GL_VERSION, GL_SHADING_LANGUAGE_VERSION})
    {
        const auto* value = glGetString(key);
        Event("GL " + std::to_string(key) + "=" +
              (value ? reinterpret_cast<const char*>(value) : "unknown"));
    }
    Event("GPU timer bits=" + std::to_string(bits) +
          "; async queries=8; file_logging=" + std::to_string(fileLogging));
    if (fileLogging)
    {
        std::wcout << L"[Perf] Session logs: "
                   << (std::filesystem::path(directory) / name.str()).wstring() << L"_*\n";
    }
    pendingCpu.fill(0);
}

void FrameProfiler::Event(const std::string& message)
{
    writer.Submit(
        2, std::to_string(Milliseconds(Clock::now() - sessionStart)) + " ms | " + message + "\n");
}

void FrameProfiler::Add(Counter counter, std::uint64_t amount)
{
    if (inFrame)
    {
        counters[static_cast<std::size_t>(counter)] += amount;
    }
}

void FrameProfiler::SetScene(
    int value, std::uint32_t valueSeed, float valueZoom, double valueCameraX, double valueCameraY)
{
    scene = value;
    seed = valueSeed;
    zoom = valueZoom;
    cameraX = valueCameraX;
    cameraY = valueCameraY;
}

void FrameProfiler::SetRenderState(bool valueMixed,
                                   int valueWidth,
                                   int valueHeight,
                                   bool valueHdr,
                                   int mask,
                                   const PostProcessSettings& settings)
{
    mixed = valueMixed;
    width = valueWidth;
    height = valueHeight;
    hdr = valueHdr;
    effects = mask;
    effectSettings = settings;
}

void FrameProfiler::BeginFrame()
{
    const auto now = Clock::now();
    intervalMs = frameId ? Milliseconds(now - previousFrame) : 0;
    previousFrame = frameStart = now;
    if (!frameId)
    {
        windowStart = now;
    }
    ++frameId;
    counters.fill(0);
    cpu = pendingCpu;
    pendingCpu.fill(0);
    inFrame = true;
    PollGpu();
    for (std::size_t i = 0; i < queries.size(); ++i)
    {
        auto& query = queries[i];
        if (query.id && !query.pending)
        {
            query.frame = frameId;
            activeQuery = static_cast<int>(i);
            glBeginQuery(GL_TIME_ELAPSED, query.id);
            break;
        }
    }
    if (activeQuery < 0)
    {
        Add(Counter::GpuSkipped);
    }
}

void FrameProfiler::EndGpu()
{
    if (activeQuery < 0)
    {
        return;
    }
    glEndQuery(GL_TIME_ELAPSED);
    queries[activeQuery].pending = true;
    activeQuery = -1;
}

void FrameProfiler::EndFrame()
{
    if (!inFrame)
    {
        return;
    }
    EndGpu();
    const auto now = Clock::now();
    inFrame = false;
    const auto drawCalls = counters[static_cast<std::size_t>(Counter::DrawCalls)];
    ++windowFrames;
    totalDraws += drawCalls;
    minDraws = windowFrames == 1 ? drawCalls : std::min(minDraws, drawCalls);
    maxDraws = std::max(maxDraws, drawCalls);
    std::ostringstream row;
    row.imbue(std::locale::classic());
    row << std::fixed << std::setprecision(4) << frameId << ','
        << Milliseconds(now - sessionStart) / 1000.0 << ',' << intervalMs << ','
        << Milliseconds(now - frameStart) << ',' << scene << ',' << seed << ',' << zoom << ','
        << mixed << ',' << width << ',' << height << ',' << hdr << ',' << effects << ',' << cameraX
        << ',' << cameraY << ',' << effectSettings.exposure << ',' << effectSettings.bloomStrength
        << ',' << effectSettings.bloomThreshold << ',' << effectSettings.bloomRadius << ','
        << effectSettings.vignetteStrength << ',' << effectSettings.edgeBlurStrength;
    for (const auto value : counters)
    {
        row << ',' << value;
    }
    for (const auto value : cpu)
    {
        row << ',' << value;
    }
    row << ',' << writer.dropped.load() << ',' << writer.failed.load() << '\n';
    frameRows += row.str();
    const double elapsed = Milliseconds(now - windowStart) / 1000.0;
    if (elapsed < 1.0 && frameRows.size() < 262144)
    {
        return;
    }
    SubmitRows();
    if (elapsed < 1.0)
    {
        return;
    }
    std::ostringstream line;
    line << std::fixed << std::setprecision(1) << "[Perf] FPS=" << windowFrames / elapsed
         << " | frame_ms(avg)=" << elapsed * 1000.0 / windowFrames
         << " | drawcalls/frame(last/avg/min/max)=" << drawCalls << '/'
         << double(totalDraws) / windowFrames << '/' << minDraws << '/' << maxDraws
         << " | frames=" << windowFrames << " | batch=" << (mixed ? "mixed" : "reference")
         << " | instances(last)=" << counters[static_cast<std::size_t>(Counter::Instances)]
         << " | upload_KB(last)="
         << counters[static_cast<std::size_t>(Counter::UploadBytes)] / 1024.0
         << " | gpu_ms(ready_avg)=" << (gpuSamples ? gpuSum / gpuSamples : -1.0)
         << " | log_drop=" << writer.dropped.load() << " | log_error=" << writer.failed.load();
    std::cout << line.str() << '\n';
    Event(line.str());
    windowStart = now;
    windowFrames = totalDraws = minDraws = maxDraws = gpuSamples = 0;
    gpuSum = 0;
}

void FrameProfiler::Shutdown()
{
    if (!initialized)
    {
        return;
    }
    EndGpu();
    PollGpu();
    std::uint64_t pending = 0;
    for (auto& query : queries)
    {
        pending += query.pending ? 1 : 0;
        if (query.id)
        {
            glDeleteQueries(1, &query.id);
        }
        query = {};
    }
    SubmitRows();
    Event("shutdown pending_gpu_samples=" + std::to_string(pending) +
          " dropped_blocks=" + std::to_string(writer.dropped.load()) +
          " io_failed=" + std::to_string(writer.failed.load()));
    writer.Close();
    if (writer.failed.load() || writer.dropped.load())
    {
        std::cerr << "[Perf] Log incomplete: dropped_blocks=" << writer.dropped.load()
                  << " io_failed=" << writer.failed.load() << '\n';
    }
    initialized = false;
}

void FrameProfiler::DrawArrays(GLenum mode, GLint first, GLsizei count, Counter pass)
{
    glDrawArrays(mode, first, count);
    Add(Counter::DrawCalls);
    Add(pass);
}

void FrameProfiler::DrawArraysInstanced(
    GLenum mode, GLint first, GLsizei count, GLsizei instances, Counter pass)
{
    glDrawArraysInstanced(mode, first, count, instances);
    Add(Counter::DrawCalls);
    Add(pass);
}

void FrameProfiler::DiscardPendingCpu()
{
    // Minimized simulation has no displayed frame to charge these scopes to.
    pendingCpu.fill(0);
}
