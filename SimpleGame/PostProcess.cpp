#include "stdafx.h"
#include "Renderer.h"
#include "PostProcess.h"
#include "ShaderProgram.h"
#include "FrameProfiler.h"
#include <algorithm>
#include <iostream>

GLuint PostProcess::CreateProgram(const wchar_t* fragmentFile)
{
    return ShaderProgram::Load(
        Renderer::ExecutableDirectory() + L"Shaders", L"PostProcess.vs", fragmentFile);
}

bool PostProcess::Initialize(int width, int height)
{
    m_FilterProgram = CreateProgram(L"PostFilter.fs");
    m_CompositeProgram = CreateProgram(L"PostComposite.fs");
    if (!m_FilterProgram || !m_CompositeProgram)
    {
        std::cerr << "Post-processing unavailable; rendering directly.\n";
        return false;
    }
    glGenVertexArrays(1, &m_Vao);
    if (!m_Vao)
    {
        return false;
    }
    m_Filter = {glGetUniformLocation(m_FilterProgram, "u_Source"),
                glGetUniformLocation(m_FilterProgram, "u_Texel"),
                glGetUniformLocation(m_FilterProgram, "u_Direction"),
                glGetUniformLocation(m_FilterProgram, "u_Mode"),
                glGetUniformLocation(m_FilterProgram, "u_Threshold")};
    m_Composite = {glGetUniformLocation(m_CompositeProgram, "u_Scene"),
                   glGetUniformLocation(m_CompositeProgram, "u_Blurred"),
                   glGetUniformLocation(m_CompositeProgram, "u_Bloom"),
                   glGetUniformLocation(m_CompositeProgram, "u_Exposure"),
                   glGetUniformLocation(m_CompositeProgram, "u_BloomStrength"),
                   glGetUniformLocation(m_CompositeProgram, "u_VignetteStrength"),
                   glGetUniformLocation(m_CompositeProgram, "u_EdgeBlurStrength")};
    Resize(width, height);
    return m_Ready;
}

bool PostProcess::Allocate(Target& target, int width, int height, bool depth)
{
    target.width = width;
    target.height = height;
    glGenTextures(1, &target.texture);
    glBindTexture(GL_TEXTURE_2D, target.texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, width, height, 0, GL_RGBA, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenFramebuffers(1, &target.fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, target.fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target.texture, 0);
    if (depth)
    {
        glGenRenderbuffers(1, &target.depth);
        glBindRenderbuffer(GL_RENDERBUFFER, target.depth);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);
        glFramebufferRenderbuffer(
            GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, target.depth);
        glBindRenderbuffer(GL_RENDERBUFFER, 0);
        if (!target.depth)
        {
            return false;
        }
    }
    glDrawBuffer(GL_COLOR_ATTACHMENT0);
    return target.texture && target.fbo &&
           glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
}

void PostProcess::Release(Target& target)
{
    if (target.fbo)
    {
        glDeleteFramebuffers(1, &target.fbo);
    }
    if (target.texture)
    {
        glDeleteTextures(1, &target.texture);
    }
    if (target.depth)
    {
        glDeleteRenderbuffers(1, &target.depth);
    }
    target = Target{};
}

void PostProcess::ReleaseTargets()
{
    Release(m_Scene);
    for (auto& target : m_Blurred)
    {
        Release(target);
    }
    for (auto& target : m_Bloom)
    {
        Release(target);
    }
    m_Ready = false;
}

PostProcess::~PostProcess()
{
    ReleaseTargets();
    if (m_Vao)
    {
        glDeleteVertexArrays(1, &m_Vao);
    }
    if (m_FilterProgram)
    {
        glDeleteProgram(m_FilterProgram);
    }
    if (m_CompositeProgram)
    {
        glDeleteProgram(m_CompositeProgram);
    }
}

void PostProcess::Resize(int width, int height)
{
    width = std::max(1, width);
    height = std::max(1, height);
    if (m_Ready && width == m_Width && height == m_Height)
    {
        return;
    }
    m_Width = width;
    m_Height = height;
    if (!m_FilterProgram || !m_CompositeProgram || !m_Vao)
    {
        return;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    ReleaseTargets();
    glActiveTexture(GL_TEXTURE0);
    GLint maxTexture = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxTexture);
    if (width > maxTexture || height > maxTexture)
    {
        std::cerr << "Window exceeds HDR texture size limit; rendering directly.\n";
        return;
    }
    bool ok = Allocate(m_Scene, width, height, true);
    const int halfWidth = std::max(1, (width + 1) / 2);
    const int halfHeight = std::max(1, (height + 1) / 2);
    for (auto& target : m_Blurred)
    {
        if (ok)
        {
            ok = Allocate(target, halfWidth, halfHeight);
        }
    }
    for (auto& target : m_Bloom)
    {
        if (ok)
        {
            ok = Allocate(target, halfWidth, halfHeight);
        }
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    if (!ok)
    {
        ReleaseTargets();
        std::cerr << "HDR framebuffer allocation failed; rendering directly.\n";
    }
    else
    {
        m_Ready = true;
    }
}

bool PostProcess::BeginScene()
{
    const bool active = settings.enabled && m_Ready;
    glBindFramebuffer(GL_FRAMEBUFFER, active ? m_Scene.fbo : 0);
    glViewport(0, 0, m_Width, m_Height);
    return active;
}

void PostProcess::Filter(GLuint source,
                         int sourceWidth,
                         int sourceHeight,
                         const Target& target,
                         int mode,
                         float dx,
                         float dy)
{
    glBindFramebuffer(GL_FRAMEBUFFER, target.fbo);
    glViewport(0, 0, target.width, target.height);
    glUseProgram(m_FilterProgram);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, source);
    glUniform1i(m_Filter.source, 0);
    glUniform2f(m_Filter.texel, 1.0f / sourceWidth, 1.0f / sourceHeight);
    glUniform2f(m_Filter.direction, dx, dy);
    glUniform1i(m_Filter.mode, mode);
    glUniform1f(m_Filter.threshold, settings.bloomThreshold);
    FrameProfiler::DrawArrays(GL_TRIANGLES,
                              0,
                              3,
                              mode == 0   ? FrameProfiler::Counter::CopyDraws
                              : mode == 1 ? FrameProfiler::Counter::ExtractDraws
                                          : FrameProfiler::Counter::BlurDraws);
}

void PostProcess::Blur(Target (&targets)[2], int iterations, float radius)
{
    radius = std::max(0.5f, std::min(3.0f, radius));
    for (int i = 0; i < iterations; ++i)
    {
        Filter(targets[0].texture, targets[0].width, targets[0].height, targets[1], 2, radius, 0);
        Filter(targets[1].texture, targets[1].width, targets[1].height, targets[0], 2, 0, radius);
    }
}

void PostProcess::Composite()
{
    FrameProfiler::Scope timer(FrameProfiler::Cpu::PostProcess);
    if (!m_Ready)
    {
        return;
    }
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_FRAMEBUFFER_SRGB); // The final shader applies the display transfer exactly once.
    glBindVertexArray(m_Vao);
    if (settings.edgeBlur)
    {
        Filter(m_Scene.texture, m_Width, m_Height, m_Blurred[0], 0, 0, 0);
        Blur(m_Blurred, 2);
    }
    if (settings.bloom)
    {
        Filter(m_Scene.texture, m_Width, m_Height, m_Bloom[0], 1, 0, 0);
        Blur(m_Bloom, 4, settings.bloomRadius);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, m_Width, m_Height);
    glUseProgram(m_CompositeProgram);
    // Bind initialized scene data when a filter is disabled; never sample an undefined target.
    const GLuint textures[] = {m_Scene.texture,
                               settings.edgeBlur ? m_Blurred[0].texture : m_Scene.texture,
                               settings.bloom ? m_Bloom[0].texture : m_Scene.texture};
    for (int i = 0; i < 3; ++i)
    {
        glActiveTexture(GL_TEXTURE0 + i);
        glBindTexture(GL_TEXTURE_2D, textures[i]);
    }
    glUniform1i(m_Composite.scene, 0);
    glUniform1i(m_Composite.blurred, 1);
    glUniform1i(m_Composite.bloom, 2);
    glUniform1f(m_Composite.exposure, settings.exposure);
    glUniform1f(m_Composite.bloomStrength, settings.bloom ? settings.bloomStrength : 0);
    glUniform1f(m_Composite.vignetteStrength, settings.vignette ? settings.vignetteStrength : 0);
    glUniform1f(m_Composite.edgeBlurStrength, settings.edgeBlur ? settings.edgeBlurStrength : 0);
    FrameProfiler::DrawArrays(GL_TRIANGLES, 0, 3);
    for (int i = 2; i >= 0; --i)
    {
        glActiveTexture(GL_TEXTURE0 + i);
        glBindTexture(GL_TEXTURE_2D, 0);
    }
    glBindVertexArray(0);
    glUseProgram(0);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}
