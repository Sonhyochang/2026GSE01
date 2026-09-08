#include "stdafx.h"
#include "Renderer.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <fstream>
#include <iostream>
#include <iterator>

std::wstring Renderer::ExecutableDirectory()
{
    std::vector<wchar_t> path(32768);
    const DWORD count = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (!count || count >= path.size()) return L".\\";
    const std::wstring full(path.data(), count);
    return full.substr(0, full.find_last_of(L"\\/") + 1);
}

GLuint Renderer::LoadShader(const wchar_t* filename, GLenum type)
{
    const std::wstring path = ExecutableDirectory() + L"Shaders\\" + filename;
    std::ifstream file(path.c_str(), std::ios::binary);
    if (!file) { std::wcerr << L"Cannot open shader: " << path << L"\n"; return 0; }
    const std::string source((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    const char* data = source.c_str();
    GLuint shader = glCreateShader(type);
    if (!shader) return 0;
    glShaderSource(shader, 1, &data, nullptr);
    glCompileShader(shader);
    GLint ok = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[4096] = {};
        glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
        std::cerr << "Shader compile failed: " << log << '\n';
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

Renderer::Renderer(int width, int height)
{
    Resize(width, height);
    const GLuint vs = LoadShader(L"SolidRect.vs", GL_VERTEX_SHADER);
    const GLuint fs = LoadShader(L"SolidRect.fs", GL_FRAGMENT_SHADER);
    if (!vs || !fs) { if (vs) glDeleteShader(vs); if (fs) glDeleteShader(fs); return; }
    m_Program = glCreateProgram();
    if (m_Program) {
        glAttachShader(m_Program, vs);
        glAttachShader(m_Program, fs);
        glLinkProgram(m_Program);
    }
    glDeleteShader(vs);
    glDeleteShader(fs);
    if (!m_Program) return;
    GLint ok = GL_FALSE;
    glGetProgramiv(m_Program, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[4096] = {};
        glGetProgramInfoLog(m_Program, sizeof(log), nullptr, log);
        std::cerr << "Shader link failed: " << log << '\n';
        glDeleteProgram(m_Program); m_Program = 0; return;
    }
    m_Viewport = glGetUniformLocation(m_Program, "u_Viewport");
    m_LinearOutput = glGetUniformLocation(m_Program, "u_LinearOutput");
    glGenVertexArrays(1, &m_Vao);
    glGenBuffers(1, &m_Vbo);
    glBindVertexArray(m_Vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_Vbo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, r)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, emission)));
    glBindVertexArray(0);
    m_Vertices.reserve(100000);
    // A separate memory DC avoids making GDI calls on the double-buffered window DC.
    // https://learn.microsoft.com/ko-kr/windows/win32/api/wingdi/nf-wingdi-wglusefontbitmapsw
    m_FontDC = CreateCompatibleDC(nullptr);
    for (int i=0; i<2; ++i) {
        m_Fonts[i].handle = CreateFontW(i ? -19 : -16, 0, 0, 0, FW_NORMAL,
            FALSE, FALSE, FALSE, HANGEUL_CHARSET, OUT_DEFAULT_PRECIS,
            CLIP_DEFAULT_PRECIS, NONANTIALIASED_QUALITY, DEFAULT_PITCH, L"Malgun Gothic");
    }
    if (!m_FontDC || !m_Fonts[0].handle || !m_Fonts[1].handle)
        std::cerr << "Cannot initialize the Windows Korean font renderer.\n";
    m_PostProcess.Initialize(m_Width,m_Height);
}

Renderer::~Renderer()
{
    for (auto& font : m_Fonts) {
        for (const auto& glyph : font.glyphs) if (glyph.second) glDeleteLists(glyph.second,1);
        if (font.handle) DeleteObject(font.handle);
    }
    if (m_FontDC) DeleteDC(m_FontDC);
    if (m_Vbo) glDeleteBuffers(1, &m_Vbo);
    if (m_Vao) glDeleteVertexArrays(1, &m_Vao);
    if (m_Program) glDeleteProgram(m_Program);
}

void Renderer::Resize(int width, int height)
{
    m_Width = std::max(1, width); m_Height = std::max(1, height);
    m_PostProcess.Resize(m_Width,m_Height);
    glViewport(0, 0, m_Width, m_Height);
}

void Renderer::Begin()
{
    m_Vertices.clear();
    m_RenderingHdr=m_PostProcess.BeginScene();
    glDisable(GL_FRAMEBUFFER_SRGB);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    const auto background=[this](float c) {
        return !m_RenderingHdr ? c : c<=0.04045f ? c/12.92f : std::pow((c+0.055f)/1.055f,2.4f);
    };
    glClearColor(background(0.045f), background(0.070f), background(0.083f), 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
}

void Renderer::FinishWorld()
{
    Flush();
    if (m_RenderingHdr) m_PostProcess.Composite();
    m_RenderingHdr=false;
    // Subsequent triangles and Windows font bitmaps go directly to the backbuffer.
}

void Renderer::Triangle(Point a, Point b, Point c, Color color)
{
    for (Point p : {a, b, c}) m_Vertices.push_back({p.x, p.y, color.r, color.g, color.b, color.a, color.emission});
}
void Renderer::Quad(Point a, Point b, Point c, Point d, Color color)
{
    Triangle(a, b, c, color); Triangle(a, c, d, color);
}
void Renderer::Rect(float x, float y, float w, float h, Color color)
{
    Quad({x,y}, {x+w,y}, {x+w,y+h}, {x,y+h}, color);
}
void Renderer::Ellipse(float x, float y, float rx, float ry, Color color)
{
    const int segments = 20;
    for (int i=0; i<segments; ++i) {
        const float a = i*6.2831853f/segments, b = (i+1)*6.2831853f/segments;
        Triangle({x,y}, {x+std::cos(a)*rx,y+std::sin(a)*ry}, {x+std::cos(b)*rx,y+std::sin(b)*ry}, color);
    }
}
void Renderer::Line(Point a, Point b, Color color, float thickness)
{
    const float dx=b.x-a.x, dy=b.y-a.y, length=std::sqrt(dx*dx+dy*dy);
    if (length < 0.001f) return;
    const float nx=-dy/length*thickness*0.5f, ny=dx/length*thickness*0.5f;
    Quad({a.x+nx,a.y+ny}, {b.x+nx,b.y+ny}, {b.x-nx,b.y-ny}, {a.x-nx,a.y-ny}, color);
}
void Renderer::Flush()
{
    if (m_Vertices.empty() || !m_Program) return;
    glUseProgram(m_Program);
    glUniform2f(m_Viewport, static_cast<float>(m_Width), static_cast<float>(m_Height));
    glUniform1i(m_LinearOutput,m_RenderingHdr ? 1 : 0);
    glBindVertexArray(m_Vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_Vbo);
    glBufferData(GL_ARRAY_BUFFER, m_Vertices.size()*sizeof(Vertex), m_Vertices.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(m_Vertices.size()));
    glBindVertexArray(0);
    m_Vertices.clear();
}
void Renderer::Text(float x, float y, const std::string& text, Color color, bool large)
{
    WideText(x,y,DecodeUtf8(text),color,large);
}

std::wstring Renderer::DecodeUtf8(const std::string& text)
{
    if (text.empty()) return {};
    const int bytes=static_cast<int>(text.size());
    const int count=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text.data(),bytes,nullptr,0);
    if (!count) return L"[Invalid UTF-8 text]";
    std::wstring wide(count,L'\0');
    MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text.data(),bytes,&wide[0],count);
    return wide;
}

void Renderer::WideText(float x, float y, const std::wstring& text, Color color, bool large)
{
    if (!m_FontDC || text.empty()) return;
    Font& font=m_Fonts[large ? 1 : 0];
    if (!font.handle) return;
    Flush();
    const HGDIOBJ previous=SelectObject(m_FontDC,font.handle);
    glUseProgram(0);
    glColor4f(color.r, color.g, color.b, color.a);
    glWindowPos2f(x, m_Height-y);
    for (wchar_t c : text) {
        auto found=font.glyphs.find(c);
        if (found==font.glyphs.end()) {
            GLuint list=glGenLists(1);
            if (list && !wglUseFontBitmapsW(m_FontDC,static_cast<DWORD>(c),1,list)) {
                std::cerr << "Cannot create font glyph: " << static_cast<unsigned>(c) << '\n';
                glDeleteLists(list,1); list=0;
            }
            found=font.glyphs.emplace(c,list).first;
        }
        if (found->second) glCallList(found->second);
        else {
            // Preserve spacing even if a driver cannot rasterize an individual glyph.
            SIZE extent{}; GetTextExtentPoint32W(m_FontDC,&c,1,&extent);
            glBitmap(0,0,0,0,static_cast<float>(extent.cx),0,nullptr);
        }
    }
    SelectObject(m_FontDC,previous);
}

void Renderer::TextWrapped(float x, float y, float width, float lineHeight, const std::string& text, Color color)
{
    if (!m_FontDC || !m_Fonts[0].handle) return;
    const std::wstring wide=DecodeUtf8(text);
    std::size_t offset=0;
    while (offset<wide.size()) {
        if (wide[offset]==L'\n') { ++offset; y+=lineHeight; continue; }
        const std::size_t newline=wide.find(L'\n',offset);
        const std::size_t end=newline==std::wstring::npos ? wide.size() : newline;
        const int length=static_cast<int>(end-offset);
        int fit=0; SIZE extent{};
        const HGDIOBJ previous=SelectObject(m_FontDC,m_Fonts[0].handle);
        const BOOL measured=GetTextExtentExPointW(m_FontDC,wide.data()+offset,length,
            std::max(1,static_cast<int>(width)),&fit,nullptr,&extent);
        SelectObject(m_FontDC,previous);
        if (!measured) return;
        std::size_t take=static_cast<std::size_t>(std::max(1,fit));
        if (take<static_cast<std::size_t>(length)) {
            const auto space=wide.find_last_of(L" \t",offset+take-1);
            if (space!=std::wstring::npos && space>offset) take=space-offset;
        }
        WideText(x,y,wide.substr(offset,take),color,false);
        offset+=take;
        while (offset<wide.size() && (wide[offset]==L' ' || wide[offset]==L'\t')) ++offset;
        if (offset<wide.size() && wide[offset]==L'\n') ++offset;
        y+=lineHeight;
    }
}
