#pragma once
#include "Dependencies/glew.h"

struct PostProcessSettings
{
    bool enabled = true;
    bool bloom = true;
    bool vignette = true;
    bool edgeBlur = true;
    float exposure = 1.15f;
    float bloomStrength = 0.50f;
    float bloomThreshold = 1.0f;
    float bloomRadius = 1.5f; // Filter sampling scale; independent of peripheral scene blur.
    float vignetteStrength = 0.36f;
    float edgeBlurStrength = 0.75f;
};

// HDR scene -> half-resolution filters -> tone-mapped default framebuffer.
// UI is drawn after Composite(), outside the post-processing chain.
class PostProcess
{
public:
    PostProcess() = default;
    ~PostProcess();
    PostProcess(const PostProcess&) = delete;
    PostProcess& operator=(const PostProcess&) = delete;
    bool Initialize(int width, int height);
    void Resize(int width, int height);
    bool BeginScene();
    void Composite();

    bool Ready() const
    {
        return m_Ready;
    }

    PostProcessSettings settings;

private:
    struct Target
    {
        GLuint fbo = 0;
        GLuint texture = 0;
        GLuint depth = 0;
        int width = 0;
        int height = 0;
    };

    struct FilterUniforms
    {
        GLint source;
        GLint texel;
        GLint direction;
        GLint mode;
        GLint threshold;
    } m_Filter{};

    struct CompositeUniforms
    {
        GLint scene;
        GLint blurred;
        GLint bloom;
        GLint exposure;
        GLint bloomStrength;
        GLint vignetteStrength;
        GLint edgeBlurStrength;
    } m_Composite{};

    static GLuint CreateProgram(const wchar_t* fragmentFile);
    static bool Allocate(Target& target, int width, int height, bool depth = false);
    static void Release(Target& target);
    void ReleaseTargets();
    void Filter(GLuint source,
                int sourceWidth,
                int sourceHeight,
                const Target& target,
                int mode,
                float dx,
                float dy);
    void Blur(Target (&targets)[2], int iterations, float radius = 1.0f);
    Target m_Scene;
    Target m_Blurred[2];
    Target m_Bloom[2];
    GLuint m_FilterProgram = 0;
    GLuint m_CompositeProgram = 0;
    GLuint m_Vao = 0;
    int m_Width = 1;
    int m_Height = 1;
    bool m_Ready = false;
};
