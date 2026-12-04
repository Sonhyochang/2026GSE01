/*
Copyright 2022 Lee Taek Hee (Tech University of Korea)

This program is free software: you can redistribute it and/or modify
it under the terms of the What The Hell License. Do it plz.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY.
*/
#include "stdafx.h"
#include "Renderer.h"
#include "Prototype.h"
#include "FrameProfiler.h"
#define GLFW_INCLUDE_NONE
#include "Dependencies/GLFW/3.4/include/GLFW/glfw3.h"
#include <array>
#include <chrono>
#include <cmath>
#include <cstring>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <mmsystem.h>

namespace
{
    std::unique_ptr<Renderer> renderer;
    std::unique_ptr<Prototype> game;
    std::array<unsigned char, GLFW_KEY_LAST + 1> heldKeys{};
    using Clock = std::chrono::steady_clock;

    class TimerResolution
    {
    public:
        explicit TimerResolution(bool requested)
            : m_Enabled(requested && timeBeginPeriod(1) == TIMERR_NOERROR)
        {
        }

        ~TimerResolution()
        {
            if (m_Enabled)
            {
                timeEndPeriod(1);
            }
        }

        TimerResolution(const TimerResolution&) = delete;
        TimerResolution& operator=(const TimerResolution&) = delete;

    private:
        bool m_Enabled;
    };

    bool minimized = false;
    double wheelRemainder = 0;

    void ClearInput()
    {
        heldKeys.fill(0);
        wheelRemainder = 0;
        if (game)
        {
            game->ClearInput();
        }
    }

    unsigned char GameKey(int key, int mods)
    {
        // Game controls use physical key positions, independent of IME/text composition.
        if (key >= GLFW_KEY_A && key <= GLFW_KEY_Z)
        {
            return static_cast<unsigned char>('a' + key - GLFW_KEY_A);
        }
        if (key >= GLFW_KEY_0 && key <= GLFW_KEY_9)
        {
            return static_cast<unsigned char>('0' + key - GLFW_KEY_0);
        }
        switch (key)
        {
            case GLFW_KEY_SPACE:
                return ' ';
            case GLFW_KEY_TAB:
                return '\t';
            case GLFW_KEY_EQUAL:
                return mods & GLFW_MOD_SHIFT ? '+' : '=';
            case GLFW_KEY_KP_ADD:
                return '+';
            case GLFW_KEY_MINUS:
            case GLFW_KEY_KP_SUBTRACT:
                return '-';
            case GLFW_KEY_LEFT_BRACKET:
                return '[';
            case GLFW_KEY_RIGHT_BRACKET:
                return ']';
            default:
                return 0;
        }
    }

    void Key(GLFWwindow* window, int key, int, int action, int mods)
    {
        if (action == GLFW_REPEAT)
        {
            return;
        }
        if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS)
        {
            glfwSetWindowShouldClose(window, GLFW_TRUE);
            return;
        }
        if (action == GLFW_PRESS && key == GLFW_KEY_F7 && game)
        {
            game->VisitCoastalTemple();
            return;
        }
        if (action == GLFW_PRESS && renderer)
        {
            if (key == GLFW_KEY_F8)
            {
                renderer->ReloadAssets();
            }
            if (key == GLFW_KEY_F9)
            {
                renderer->ToggleBatching();
            }
        }
        if (key < 0 || key > GLFW_KEY_LAST || !game)
        {
            return;
        }
        if (action == GLFW_RELEASE)
        {
            // Release the symbol captured on press, even if Shift was released first.
            if (heldKeys[key])
            {
                game->Key(heldKeys[key], false);
            }
            heldKeys[key] = 0;
        }
        else if (action == GLFW_PRESS)
        {
            const auto mapped = GameKey(key, mods);
            heldKeys[key] = mapped;
            if (mapped)
            {
                game->Key(mapped, true);
            }
        }
    }

    void Resize(GLFWwindow*, int width, int height)
    {
        // GLFW reports framebuffer pixels separately from logical window coordinates (HiDPI).
        if (renderer && width > 0 && height > 0)
        {
            renderer->Resize(width, height);
        }
    }

    void Focus(GLFWwindow*, int focused)
    {
        if (!focused)
        {
            ClearInput();
        }
    }

    void Iconify(GLFWwindow*, int iconified)
    {
        minimized = iconified != 0;
        ClearInput();
        FrameProfiler::Event(minimized ? "window_minimized simulation_hz=20" : "window_restored");
    }

    void Scroll(GLFWwindow*, double, double dy)
    {
        if (!game || !std::isfinite(dy))
        {
            return;
        }
        wheelRemainder += dy;
        // Preserve fractional touchpad scrolling without allocating an event queue.
        while (wheelRemainder >= 1)
        {
            game->Zoom(1);
            wheelRemainder -= 1;
        }
        while (wheelRemainder <= -1)
        {
            game->Zoom(-1);
            wheelRemainder += 1;
        }
    }

    void Shutdown()
    {
        if (game)
        {
            game->Save();
        }
        game.reset();
        // GPU objects and profiler queries must be released with a current context.
        renderer.reset();
        FrameProfiler::Shutdown();
    }
} // namespace

int main(int argc, char** argv)
{
    bool uncapped = false;
    bool vsync = false;
    for (int i = 1; i < argc; ++i)
    {
        if (std::strcmp(argv[i], "--uncapped") == 0)
        {
            uncapped = true;
        }
        else if (std::strcmp(argv[i], "--vsync") == 0)
        {
            vsync = true;
        }
        else
        {
            std::cerr << "Usage: SimpleGame.exe [--uncapped | --vsync]\n";
            return 1;
        }
    }
    if (uncapped && vsync)
    {
        std::cerr << "Choose either --uncapped or --vsync.\n";
        return 1;
    }
    TimerResolution timerResolution(!uncapped && !vsync);
    glfwSetErrorCallback(
        [](int code, const char* message)
        {
            std::cerr << "[GLFW] " << code << ": " << message << '\n';
        });
    if (!glfwInit())
    {
        return 1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_COMPAT_PROFILE);
    glfwWindowHint(GLFW_DOUBLEBUFFER, GLFW_TRUE);
    glfwWindowHint(GLFW_DEPTH_BITS, 24);
    glfwWindowHint(GLFW_SAMPLES, 0);
    // GDI Unicode bitmap fonts still require the compatibility profile.
    GLFWwindow* window =
        glfwCreateWindow(1280, 800, "2026GSE01 | The Lives We Leave | GLFW", nullptr, nullptr);
    if (!window)
    {
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    // Default: no implicit refresh-rate cap; the deadline below limits CPU use to 60 Hz.
    glfwSwapInterval(vsync ? 1 : 0);
    glewExperimental = GL_TRUE;
    const GLenum result = glewInit();
    if (result != GLEW_OK || !GLEW_VERSION_3_3)
    {
        std::cerr << "OpenGL 3.3 compatibility support is required.\n";
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }
    FrameProfiler::Initialize(Renderer::ExecutableDirectory() + L"Logs");
    int width = 0;
    int height = 0;
    glfwGetFramebufferSize(window, &width, &height);
    try
    {
        renderer = std::make_unique<Renderer>(width, height);
        if (!renderer->IsInitialized())
        {
            throw std::runtime_error(
                "Renderer initialization failed. Check Shaders beside the executable.");
        }
        game = std::make_unique<Prototype>(*renderer);
        glfwSetKeyCallback(window, Key);
        glfwSetFramebufferSizeCallback(window, Resize);
        glfwSetWindowFocusCallback(window, Focus);
        glfwSetWindowIconifyCallback(window, Iconify);
        glfwSetScrollCallback(window, Scroll);
        const std::string mode = vsync ? "vsync" : uncapped ? "uncapped" : "limit60";
        FrameProfiler::Event("framework=GLFW version=" + std::string(glfwGetVersionString()) +
                             " pacing=" + mode + " framebuffer=" + std::to_string(width) + "x" +
                             std::to_string(height));
        std::cout << "[Window] GLFW | pacing=" << mode << " | framebuffer=" << width << 'x'
                  << height << '\n'
                  << "WASD move | Space run | E talk | Q auto bow | J PK | Tab inspect | N roster "
                     "| I village log\n"
                  << "R sell | Y food | U upgrade | H heal | G gift | M meditate | X loot | Z eat\n"
                  << "T return | L expedition | P save | +/- or wheel zoom | Esc exit\n"
                  << "O/B/V/F post FX | [/ ] exposure | F7 coastal temple | F8 reload assets | F9 "
                     "batching\n";
        auto lastTick = Clock::now();
        auto nextFrame = lastTick;
        while (!glfwWindowShouldClose(window))
        {
            glfwPollEvents();
            // Input can wake this wait early; keep waiting to the same deadline.
            while (!glfwWindowShouldClose(window) && Clock::now() < nextFrame)
            {
                const double remaining =
                    std::chrono::duration<double>(nextFrame - Clock::now()).count();
                if (remaining <= 0)
                {
                    break;
                }
                // GLFW Win32 truncates seconds to integer milliseconds. Never request zero
                // for a sub-millisecond remainder, which would turn this wait into a spin.
                glfwWaitEventsTimeout(std::max(0.001, remaining));
            }
            if (glfwWindowShouldClose(window))
            {
                break;
            }
            const auto now = Clock::now();
            const float dt = std::chrono::duration<float>(now - lastTick).count();
            lastTick = now;
            glfwGetFramebufferSize(window, &width, &height);
            const bool drawable = !minimized && width > 0 && height > 0;
            {
                FrameProfiler::Scope updateTimer(FrameProfiler::Cpu::Update);
                game->Update(dt);
            }
            if (drawable)
            {
                FrameProfiler::BeginFrame();
                game->Draw();
                FrameProfiler::EndGpu();
                {
                    FrameProfiler::Scope swapTimer(FrameProfiler::Cpu::Swap);
                    glfwSwapBuffers(window);
                }
                FrameProfiler::EndFrame();
            }
            else
            {
                FrameProfiler::DiscardPendingCpu();
            }
            const double interval = !drawable ? 0.05 : (!uncapped && !vsync ? 1.0 / 60 : 0.0);
            nextFrame = now + std::chrono::duration_cast<Clock::duration>(
                                  std::chrono::duration<double>(interval));
        }
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        Shutdown();
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }
    Shutdown();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
