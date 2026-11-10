#pragma once
#include "AssetLibrary.h"
#include "Dependencies/glew.h"
#include <unordered_map>

struct ModelProjection
{
    float x = 0;
    float y = 0;
    float zoom = 1;
    float scale = 0.5f;
    float yaw = 0;
    float depth = 0;
};

class ModelRenderer
{
public:
    ~ModelRenderer();
    bool Initialize(const std::wstring& shaderDirectory);
    bool Prepare(std::shared_ptr<const GltfAsset> asset);
    bool Queue(std::shared_ptr<const GltfAsset> asset,
               const GltfPose& pose,
               const ModelProjection& projection,
               const ModelStyle& style,
               const std::vector<int>* selectedNodes = nullptr);
    void Flush(int width, int height, bool hdr);
    void ClearAssets();

private:
    struct Range
    {
        GLint first = 0;
        GLsizei count = 0;
    };

    struct Uploaded
    {
        std::shared_ptr<const GltfAsset> owner;
        std::vector<std::vector<Range>> meshes;
    };

    struct Instance
    {
        ModelMath::Vec4 origin{};
        ModelMath::Vec4 rotation{};
        std::array<GLint, 4> geometry{};
        ModelMath::Vec4 cloth{};
        ModelMath::Vec4 skin{};
        ModelMath::Vec4 tint{};
        ModelMath::Mat4 node = ModelMath::Identity();
    };

    struct Batch
    {
        std::size_t first = 0;
        GLsizei count = 0;
        GLsizei budget = 0;
    };

    const Uploaded* Upload(std::shared_ptr<const GltfAsset> asset);
    void Attributes(std::size_t first);
    GLuint m_Program = 0;
    GLuint m_Vao = 0;
    GLuint m_VertexBuffer = 0;
    GLuint m_VertexTexture = 0;
    GLuint m_PoseBuffer = 0;
    GLuint m_PoseTexture = 0;
    GLuint m_InstancesBuffer = 0;
    GLint m_MaxTexels = 0;
    std::size_t m_VertexCapacity = 0;
    std::size_t m_PoseCapacity = 0;
    std::size_t m_InstanceCapacity = 0;
    bool m_Dirty = false;
    bool m_Ready = false;
    std::vector<GltfVertex> m_Vertices;
    std::vector<ModelMath::Mat4> m_Palettes;
    std::vector<Instance> m_Instances;
    std::vector<Batch> m_Batches;
    std::unordered_map<const GltfAsset*, Uploaded> m_Uploaded;
};
