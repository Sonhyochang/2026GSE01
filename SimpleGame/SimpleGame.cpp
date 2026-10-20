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
#include "Dependencies/freeglut.h"
#include <chrono>
#include <iostream>
#include <memory>

namespace
{
    std::unique_ptr<Renderer> renderer;
    std::unique_ptr<Prototype> game;
    using Clock = std::chrono::steady_clock;
    Clock::time_point lastTick;

    void Display()
    {
        if (!game)
        {
            return;
        }
        FrameProfiler::BeginFrame();
        game->Draw();
        FrameProfiler::EndGpu();
        {
            FrameProfiler::Scope swapTimer(FrameProfiler::Cpu::Swap);
            glutSwapBuffers();
        }
        FrameProfiler::EndFrame();
    }

    void Resize(int width, int height)
    {
        if (renderer)
        {
            renderer->Resize(width, height);
        }
    }

    void Close()
    {
        if (game)
        {
            game->Save();
        }
        game.reset();
        // freeglut invokes this callback before destroying the OpenGL context.
        renderer.reset();
        FrameProfiler::Shutdown();
    }

    void KeyDown(unsigned char key, int, int)
    {
        if (key == 27)
        {
            Close();
            glutLeaveMainLoop();
            return;
        }
        if (game)
        {
            game->Key(key, true);
        }
    }

    void SpecialKey(int key, int, int)
    {
        if (renderer && key == GLUT_KEY_F8)
        {
            renderer->ReloadAssets();
        }
        if (renderer && key == GLUT_KEY_F9)
        {
            renderer->ToggleBatching();
        }
    }

    void KeyUp(unsigned char key, int, int)
    {
        if (game)
        {
            game->Key(key, false);
        }
    }

    void MouseWheel(int, int direction, int, int)
    {
        if (game)
        {
            game->Zoom(direction);
        }
    }

    void Visibility(int state)
    {
        if (game && state != GLUT_VISIBLE)
        {
            game->ClearInput();
        }
    }

    void Tick(int)
    {
        if (!game)
        {
            return;
        }
        const auto now = Clock::now();
        const float dt = std::chrono::duration<float>(now - lastTick).count();
        lastTick = now;
        // Do not keep walking if the release event went to another application.
        DWORD foregroundProcess = 0;
        GetWindowThreadProcessId(GetForegroundWindow(), &foregroundProcess);
        if (foregroundProcess != GetCurrentProcessId())
        {
            game->ClearInput();
        }
        {
            FrameProfiler::Scope updateTimer(FrameProfiler::Cpu::Update);
            game->Update(dt);
        }
        glutPostRedisplay();
        glutTimerFunc(16, Tick, 0);
    }
} // namespace

int main(int argc, char** argv)
{
    glutInit(&argc, argv);
    glutInitContextVersion(3, 3);
    // Compatibility is required for the Windows Unicode bitmap font display lists.
    glutInitContextProfile(GLUT_COMPATIBILITY_PROFILE);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA | GLUT_DEPTH);
    glutInitWindowSize(1280, 800);
    glutCreateWindow("2026GSE01 | The Lives We Leave | Rendering Prototype");
    glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE, GLUT_ACTION_GLUTMAINLOOP_RETURNS);
    glewExperimental = GL_TRUE;
    const GLenum result = glewInit();
    if (result != GLEW_OK || !GLEW_VERSION_3_3)
    {
        std::cerr << "OpenGL 3.3 compatibility support is required.\n";
        return 1;
    }
    FrameProfiler::Initialize(Renderer::ExecutableDirectory() + L"Logs");
    renderer = std::make_unique<Renderer>(1280, 800);
    if (!renderer->IsInitialized())
    {
        std::cerr
            << "Renderer initialization failed. Check the Shaders folder beside the executable.\n";
        renderer.reset();
        FrameProfiler::Shutdown();
        return 1;
    }
    game = std::make_unique<Prototype>(*renderer);
    std::cout
        << "WASD: move | Space: run | E: interact | C: chunks | +/-: zoom\n"
        << "L: level 1 farming expedition | Auto-fire in range | G: range | T: return from camp\n"
        << "1/2/3: express emotion | K: prototype death | P: save | Esc: exit\n"
        << "O: post FX | B: bloom | V: vignette | F: edge blur | [/]: exposure | 0: reset FX\n"
        << "Open world: Auto bow attack | Q toggle auto-fire | J PK | Tab inspect NPC | N roster | "
           "T return to village\n"
        << "R sell | Y buy food | U upgrade | H heal | G gift | M meditate | X loot | Z eat\n"
        << "NPC: instant respawn | Boar: 5 seconds | Spirit: 7 seconds\n"
        << "F8: reload GLB catalog and models | F9: toggle mixed/reference batching for profiling\n"
        << "Dialogue is local scripted text. No AI service is connected.\n";
    glutDisplayFunc(Display);
    glutReshapeFunc(Resize);
    glutKeyboardFunc(KeyDown);
    glutKeyboardUpFunc(KeyUp);
    glutSpecialFunc(SpecialKey);
    glutMouseWheelFunc(MouseWheel);
    glutVisibilityFunc(Visibility);
    glutCloseFunc(Close);
    glutIgnoreKeyRepeat(1);
    lastTick = Clock::now();
    glutTimerFunc(16, Tick, 0);
    glutMainLoop();
    return 0;
}
