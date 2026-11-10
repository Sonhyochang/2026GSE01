#pragma once
#include "ModelMath.h"
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

struct GltfVertex
{
    ModelMath::Vec4 position{}; // w: 0 shared, 1 cloth, 2 skin.
    ModelMath::Vec4 normal{};   // w: unlit flag.
    ModelMath::Vec4 color{1, 1, 1, 1};
    ModelMath::Vec4 emissive{}; // w: alpha cutoff; negative for opaque.
    ModelMath::Vec4 joints[2]{};
    ModelMath::Vec4 weights[2]{};
};

struct GltfPrimitive
{
    std::vector<GltfVertex> vertices; // Expanded indexed triangles; immutable after import.
    bool skinned = false;
};

struct GltfNode
{
    std::string name;
    int parent = -1;
    int mesh = -1;
    int skin = -1;
    bool visible = false;
    bool matrixAuthored = false;
    ModelMath::Vec4 translation{};
    ModelMath::Vec4 rotation{0, 0, 0, 1};
    ModelMath::Vec4 scale{1, 1, 1, 0};
    ModelMath::Mat4 matrix = ModelMath::Identity();
};

struct GltfSkin
{
    std::string name;
    std::vector<int> joints;
    std::vector<ModelMath::Mat4> inverseBind;
};

struct GltfTrack
{
    enum class Path
    {
        Translation,
        Rotation,
        Scale
    };
    enum class Interpolation
    {
        Step,
        Linear,
        CubicSpline
    };
    int node = -1;
    Path path = Path::Translation;
    Interpolation interpolation = Interpolation::Linear;
    std::vector<float> times;
    std::vector<ModelMath::Vec4> values;
};

struct GltfClip
{
    std::string name;
    float duration = 0;
    std::vector<GltfTrack> tracks;
};

struct GltfPose
{
    std::vector<ModelMath::Mat4> global;
    std::vector<ModelMath::Mat4> local;
    std::vector<ModelMath::Vec4> translations;
    std::vector<ModelMath::Vec4> rotations;
    std::vector<ModelMath::Vec4> scales;
};

class GltfAsset
{
public:
    static std::shared_ptr<const GltfAsset> Load(const std::filesystem::path& file);
    void Sample(int clip, float time, bool loop, GltfPose& pose) const;
    int FindClip(const std::string& name) const;
    std::vector<GltfNode> nodes;
    std::vector<std::vector<GltfPrimitive>> meshes;
    std::vector<GltfSkin> skins;
    std::vector<GltfClip> clips;
    std::vector<int> hierarchy;
    GltfPose bindPose;
};

// Playback owns time/pose; the shared asset owns immutable geometry and clips.
class ModelAnimator
{
public:
    void Bind(std::shared_ptr<const GltfAsset> asset);
    bool Play(const std::string& clip, bool loop = true, float speed = 1);
    void Update(float dt);
    const GltfPose& Pose() const;

private:
    std::shared_ptr<const GltfAsset> m_Asset;
    GltfPose m_Pose;
    int m_Clip = -1;
    float m_Time = 0;
    float m_Speed = 1;
    bool m_Loop = true;
};
