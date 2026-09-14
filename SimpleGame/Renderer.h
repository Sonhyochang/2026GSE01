#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "Dependencies/glew.h"
#include "PostProcess.h"
#include "MeshCache.h"
#include <string>
#include <vector>
#include <unordered_map>

struct Point
{
    float x;
    float y;
};

// Authored RGB is display-space; emission multiplies linear radiance in the HDR world pass.
struct Color
{
    float r;
    float g;
    float b;
    float a = 1.0f;
    float emission = 1.0f;
};

// Cached unit meshes are instanced in painter order, starting at top left.
class Renderer
{
public:
    Renderer(int width, int height);
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    bool IsInitialized() const
    {
        return m_Program != 0 && m_Vao != 0 && m_InstanceBuffer != 0 &&
               m_MeshCache.VertexBuffer() != 0 && m_FontDC && m_Fonts[0].handle &&
               m_Fonts[1].handle;
    }

    void Resize(int width, int height);
    void Begin();
    void FinishWorld();

    PostProcess& Effects()
    {
        return m_PostProcess;
    }

    void Flush();
    void Triangle(Point a, Point b, Point c, Color color);
    void Quad(Point a, Point b, Point c, Point d, Color color);
    void Rect(float x, float y, float width, float height, Color color);
    void Ellipse(float x, float y, float rx, float ry, Color color);
    void Line(Point a, Point b, Color color, float thickness = 1.0f);
    void Text(float x, float y, const std::string& text, Color color, bool large = false);
    void TextWrapped(
        float x, float y, float width, float lineHeight, const std::string& text, Color color);

    int Width() const
    {
        return m_Width;
    }

    int Height() const
    {
        return m_Height;
    }

    static std::wstring ExecutableDirectory();

private:
    struct Instance
    {
        Point a;
        Point b;
        Point c;
        Point d;
        Color color;
    };

    struct Batch
    {
        MeshKind mesh;
        std::size_t first;
        GLsizei count;
    };

    void Queue(MeshKind mesh, Point a, Point b, Point c, Point d, Color color);
    void SetInstanceOffset(std::size_t first);
    static std::wstring DecodeUtf8(const std::string& text);
    void WideText(float x, float y, const std::wstring& text, Color color, bool large);

    struct Font
    {
        HFONT handle = nullptr;
        std::unordered_map<wchar_t, GLuint> glyphs;
    };

    HDC m_FontDC = nullptr;
    Font m_Fonts[2];
    GLuint m_Program = 0;
    GLuint m_InstanceBuffer = 0;
    GLuint m_Vao = 0;
    std::size_t m_InstanceCapacity = 0;
    GLint m_Viewport = -1;
    GLint m_LinearOutput = -1;
    PostProcess m_PostProcess;
    MeshCache m_MeshCache;
    bool m_RenderingHdr = false;
    int m_Width = 1;
    int m_Height = 1;
    std::vector<Instance> m_Instances;
    std::vector<Batch> m_Batches;
};
