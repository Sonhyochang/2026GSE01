#include "stdafx.h"
#include "FrameProfiler.h"
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <sstream>

namespace
{
    using Clock = std::chrono::steady_clock;
    constexpr double LogIntervalSeconds = 1.0;
    Clock::time_point windowStart;
    bool started = false;
    bool inFrame = false;
    std::uint64_t drawCalls = 0;
    std::uint64_t frames = 0;
    std::uint64_t totalDrawCalls = 0;
    std::uint64_t minDrawCalls = 0;
    std::uint64_t maxDrawCalls = 0;

    void RecordDrawCall()
    {
        if (inFrame)
        {
            ++drawCalls;
        }
    }
} // namespace

void FrameProfiler::BeginFrame()
{
    if (!started)
    {
        windowStart = Clock::now();
        started = true;
    }
    drawCalls = 0;
    inFrame = true;
}

void FrameProfiler::EndFrame()
{
    if (!inFrame)
    {
        return;
    }
    inFrame = false;
    ++frames;
    totalDrawCalls += drawCalls;
    minDrawCalls = frames == 1 ? drawCalls : std::min(minDrawCalls, drawCalls);
    maxDrawCalls = frames == 1 ? drawCalls : std::max(maxDrawCalls, drawCalls);
    const auto now = Clock::now();
    const double elapsed = std::chrono::duration<double>(now - windowStart).count();
    if (elapsed < LogIntervalSeconds)
    {
        return;
    }

    // Wall-clock throughput includes update, scheduling and SwapBuffers waits; this is not GPU time.
    const double count = static_cast<double>(frames);
    std::ostringstream line;
    line << std::fixed << std::setprecision(1) << "[Perf] FPS=" << count / elapsed
         << " | frame_ms(avg)=" << elapsed * 1000.0 / count
         << " | drawcalls/frame(last/avg/min/max)=" << drawCalls << '/'
         << static_cast<double>(totalDrawCalls) / count << '/' << minDrawCalls << '/'
         << maxDrawCalls << " | frames=" << frames;
    std::cout << line.str() << std::endl;

    windowStart = now;
    frames = 0;
    totalDrawCalls = 0;
    minDrawCalls = 0;
    maxDrawCalls = 0;
}

void FrameProfiler::DrawArrays(GLenum mode, GLint first, GLsizei count)
{
    glDrawArrays(mode, first, count);
    RecordDrawCall();
}

void FrameProfiler::DrawArraysInstanced(GLenum mode, GLint first, GLsizei count, GLsizei instances)
{
    glDrawArraysInstanced(mode, first, count, instances);
    RecordDrawCall();
}
