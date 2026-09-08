#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "Dependencies/glew.h"
#include "PostProcess.h"
#include <string>
#include <vector>
#include <unordered_map>

struct Point { float x, y; };
// Authored RGB is display-space; emission multiplies linear radiance in the HDR world pass.
struct Color { float r, g, b, a = 1.0f, emission = 1.0f; };

// Screen-space triangles are batched in painter order, starting at top left.
class Renderer
{
public:
    Renderer(int width, int height);
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;
    bool IsInitialized() const { return m_Program != 0 && m_FontDC && m_Fonts[0].handle && m_Fonts[1].handle; }
    void Resize(int width, int height);
    void Begin();
    void FinishWorld();
    PostProcess& Effects() { return m_PostProcess; }
    void Flush();
    void Triangle(Point a, Point b, Point c, Color color);
    void Quad(Point a, Point b, Point c, Point d, Color color);
    void Rect(float x, float y, float width, float height, Color color);
    void Ellipse(float x, float y, float rx, float ry, Color color);
    void Line(Point a, Point b, Color color, float thickness = 1.0f);
    void Text(float x, float y, const std::string& text, Color color, bool large = false);
    void TextWrapped(float x, float y, float width, float lineHeight, const std::string& text, Color color);
    int Width() const { return m_Width; }
    int Height() const { return m_Height; }
    static std::wstring ExecutableDirectory();
private:
    struct Vertex { float x, y, r, g, b, a, emission; };
    GLuint LoadShader(const wchar_t* filename, GLenum type);
    static std::wstring DecodeUtf8(const std::string& text);
    void WideText(float x, float y, const std::wstring& text, Color color, bool large);
    struct Font {
        HFONT handle = nullptr;
        std::unordered_map<wchar_t, GLuint> glyphs;
    };
    HDC m_FontDC = nullptr;
    Font m_Fonts[2];
    GLuint m_Program = 0, m_Vbo = 0, m_Vao = 0;
    GLint m_Viewport = -1;
    GLint m_LinearOutput = -1;
    PostProcess m_PostProcess;
    bool m_RenderingHdr = false;
    int m_Width = 1, m_Height = 1;
    std::vector<Vertex> m_Vertices;
};
