#include "stdafx.h"
#include "GltfAsset.h"
#include "FrameProfiler.h"
#define CGLTF_IMPLEMENTATION
#pragma warning(push, 0)
#pragma warning(disable : 4996)
#include "Dependencies/cgltf/cgltf.h"
#pragma warning(pop)
#include <cstdlib>
#include <cctype>
#include <fstream>
#include <numeric>
#include <stdexcept>

namespace
{
    using namespace ModelMath;

    void Require(bool condition, const char* message)
    {
        if (!condition)
        {
            throw std::runtime_error(message);
        }
    }

    cgltf_result Read(const cgltf_memory_options* memory,
                      const cgltf_file_options*,
                      const char* name,
                      cgltf_size* size,
                      void** output)
    {
        try
        {
            std::ifstream file(std::filesystem::u8path(name), std::ios::binary | std::ios::ate);
            if (!file)
            {
                return cgltf_result_file_not_found;
            }
            const auto length = file.tellg();
            if (length <= 0 || length > 512 * 1024 * 1024 ||
                (*size && *size > static_cast<cgltf_size>(length)))
            {
                return cgltf_result_io_error;
            }
            const cgltf_size bytes = *size ? *size : static_cast<cgltf_size>(length);
            void* data = memory->alloc_func ? memory->alloc_func(memory->user_data, bytes)
                                            : std::malloc(bytes);
            if (!data)
            {
                return cgltf_result_out_of_memory;
            }
            file.seekg(0);
            if (!file.read(static_cast<char*>(data), static_cast<std::streamsize>(bytes)))
            {
                if (memory->free_func)
                {
                    memory->free_func(memory->user_data, data);
                }
                else
                {
                    std::free(data);
                }
                return cgltf_result_io_error;
            }
            *output = data;
            *size = bytes;
            return cgltf_result_success;
        }
        catch (...)
        {
            return cgltf_result_io_error;
        }
    }

    void
    Release(const cgltf_memory_options* memory, const cgltf_file_options*, void* data, cgltf_size)
    {
        if (memory->free_func)
        {
            memory->free_func(memory->user_data, data);
        }
        else
        {
            std::free(data);
        }
    }

    std::vector<float> Unpack(const cgltf_accessor* accessor, cgltf_type type)
    {
        Require(accessor && accessor->count > 0 && accessor->count <= 2000000 &&
                    accessor->type == type,
                "invalid accessor count or element type");
        std::vector<float> values(accessor->count * cgltf_num_components(type));
        Require(cgltf_accessor_unpack_floats(accessor, values.data(), values.size()) ==
                    values.size(),
                "cannot unpack accessor");
        for (float value : values)
        {
            Require(std::isfinite(value), "non-finite accessor value");
        }
        return values;
    }

    const cgltf_accessor*
    Attribute(const cgltf_primitive& p, cgltf_attribute_type type, int set = 0)
    {
        for (cgltf_size i = 0; i < p.attributes_count; ++i)
        {
            if (p.attributes[i].type == type && p.attributes[i].index == set)
            {
                return p.attributes[i].data;
            }
        }
        return nullptr;
    }

    GltfPrimitive ImportPrimitive(const cgltf_primitive& source)
    {
        Require(!source.has_draco_mesh_compression && !source.targets_count,
                "Draco and morph targets need a separate decoder/export profile");
        Require(source.type == cgltf_primitive_type_triangles, "export triangulated meshes");
        GltfPrimitive result;
        const auto* position = Attribute(source, cgltf_attribute_type_position);
        const auto positions = Unpack(position, cgltf_type_vec3);
        std::vector<GltfVertex> vertices(position->count);
        for (std::size_t i = 0; i < vertices.size(); ++i)
        {
            std::copy_n(positions.data() + i * 3, 3, vertices[i].position.begin());
        }
        const auto copy = [&](cgltf_attribute_type attr, int set, auto assign)
        {
            const auto* accessor = Attribute(source, attr, set);
            if (!accessor)
            {
                return false;
            }
            Require(accessor->count == vertices.size(), "attribute vertex counts differ");
            Require(accessor->type == cgltf_type_vec3 || accessor->type == cgltf_type_vec4,
                    "invalid vertex attribute shape");
            const auto values = Unpack(accessor, accessor->type);
            const std::size_t width = cgltf_num_components(accessor->type);
            for (std::size_t i = 0; i < vertices.size(); ++i)
            {
                assign(vertices[i], values.data() + i * width, width);
            }
            return true;
        };
        const bool normals = copy(cgltf_attribute_type_normal,
                                  0,
                                  [](auto& v, const float* values, std::size_t width)
                                  {
                                      Require(width == 3, "normal must be VEC3");
                                      std::copy_n(values, 3, v.normal.begin());
                                  });
        copy(cgltf_attribute_type_color,
             0,
             [](auto& v, const float* values, std::size_t width)
             {
                 std::copy_n(values, width, v.color.begin());
             });
        for (int set = 0; set < 2; ++set)
        {
            const bool joints = copy(cgltf_attribute_type_joints,
                                     set,
                                     [set](auto& v, const float* values, std::size_t width)
                                     {
                                         Require(width == 4, "joints must be VEC4");
                                         for (int j = 0; j < 4; ++j)
                                         {
                                             Require(values[j] >= 0 && values[j] <= 65535 &&
                                                         std::floor(values[j]) == values[j],
                                                     "invalid joint index");
                                             v.joints[set][j] = values[j];
                                         }
                                     });
            const bool weights = copy(cgltf_attribute_type_weights,
                                      set,
                                      [set](auto& v, const float* values, std::size_t width)
                                      {
                                          Require(width == 4, "weights must be VEC4");
                                          for (int j = 0; j < 4; ++j)
                                          {
                                              Require(values[j] >= 0, "negative skin weight");
                                              v.weights[set][j] = values[j];
                                          }
                                      });
            Require(joints == weights, "JOINTS and WEIGHTS must be paired");
            result.skinned = result.skinned || joints;
        }
        Require(!Attribute(source, cgltf_attribute_type_joints, 2),
                "maximum eight skin influences supported");
        if (result.skinned)
        {
            for (auto& v : vertices)
            {
                float sum = 0;
                for (const auto& set : v.weights)
                {
                    for (float w : set)
                    {
                        sum += w;
                    }
                }
                Require(std::isfinite(sum) && sum > 1e-8f, "skinned vertex has no positive weight");
                for (auto& set : v.weights)
                {
                    for (auto& w : set)
                    {
                        w /= sum;
                    }
                }
            }
        }
        const auto* m = source.material;
        Vec4 base{1, 1, 1, 1};
        Vec4 emission{0, 0, 0, -1};
        float replacement = 0;
        if (m)
        {
            Require(!m->pbr_metallic_roughness.base_color_texture.texture &&
                        !m->normal_texture.texture && !m->emissive_texture.texture &&
                        !m->pbr_metallic_roughness.metallic_roughness_texture.texture &&
                        !m->occlusion_texture.texture,
                    "textured materials need the texture rendering path; current kit uses color "
                    "factors");
            Require(m->alpha_mode != cgltf_alpha_mode_blend,
                    "BLEND materials need transparent sorting; use OPAQUE or MASK");
            if (m->has_pbr_metallic_roughness)
            {
                std::copy_n(m->pbr_metallic_roughness.base_color_factor, 4, base.begin());
            }
            const std::string name = m->name ? m->name : "";
            replacement = name == "MAT_Cloth" ? 1.0f : name == "MAT_Skin" ? 2.0f : 0.0f;
            const float strength =
                m->has_emissive_strength ? m->emissive_strength.emissive_strength : 1;
            for (int j = 0; j < 3; ++j)
            {
                emission[j] = m->emissive_factor[j] * strength;
            }
            if (m->alpha_mode == cgltf_alpha_mode_mask)
            {
                emission[3] = m->alpha_cutoff;
            }
        }
        for (auto& v : vertices)
        {
            for (int j = 0; j < 4; ++j)
            {
                v.color[j] *= base[j];
            }
            if (!m || m->alpha_mode == cgltf_alpha_mode_opaque)
            {
                v.color[3] = 1;
            }
            v.position[3] = replacement;
            v.normal[3] = m && m->unlit ? 1.0f : 0.0f;
            v.emissive = emission;
        }
        const std::size_t count = source.indices ? source.indices->count : vertices.size();
        Require(count > 0 && count % 3 == 0 && count <= 6000000, "invalid triangle index count");
        result.vertices.reserve(count);
        const auto indices =
            source.indices ? Unpack(source.indices, cgltf_type_scalar) : std::vector<float>{};
        for (std::size_t i = 0; i < count; ++i)
        {
            if (!indices.empty())
            {
                Require(indices[i] >= 0 && indices[i] < static_cast<float>(vertices.size()) &&
                            std::floor(indices[i]) == indices[i],
                        "invalid triangle index");
            }
            const std::size_t index = indices.empty() ? i : static_cast<std::size_t>(indices[i]);
            Require(index < vertices.size(), "triangle index exceeds vertex array");
            result.vertices.push_back(vertices[index]);
        }
        if (!normals)
        {
            for (std::size_t i = 0; i < count; i += 3)
            {
                const auto& a = result.vertices[i].position;
                const auto& b = result.vertices[i + 1].position;
                const auto& c = result.vertices[i + 2].position;
                Vec4 n{(b[1] - a[1]) * (c[2] - a[2]) - (b[2] - a[2]) * (c[1] - a[1]),
                       (b[2] - a[2]) * (c[0] - a[0]) - (b[0] - a[0]) * (c[2] - a[2]),
                       (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]),
                       0};
                const float length = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
                for (int j = 0; j < 3; ++j)
                {
                    n[j] = length > 1e-8f ? n[j] / length : (j == 1 ? 1.0f : 0.0f);
                }
                for (int j = 0; j < 3; ++j)
                {
                    std::copy_n(n.begin(), 3, result.vertices[i + j].normal.begin());
                }
            }
        }
        return result;
    }
} // namespace

std::shared_ptr<const GltfAsset> GltfAsset::Load(const std::filesystem::path& file)
{
    cgltf_options options{};
    options.file.read = Read;
    options.file.release = Release;
    cgltf_data* parsed = nullptr;
    const auto utf8 = file.u8string();
    Require(cgltf_parse_file(&options, utf8.c_str(), &parsed) == cgltf_result_success,
            "cannot parse glTF/GLB");
    std::unique_ptr<cgltf_data, decltype(&cgltf_free)> data(parsed, cgltf_free);
    Require(cgltf_load_buffers(&options, data.get(), utf8.c_str()) == cgltf_result_success,
            "cannot load glTF buffers");
    Require(cgltf_validate(data.get()) == cgltf_result_success, "glTF validation failed");
    Require(data->nodes_count <= 16384 && data->meshes_count <= 4096 && data->skins_count <= 1024,
            "asset exceeds import limits");
    for (cgltf_size i = 0; i < data->extensions_required_count; ++i)
    {
        const std::string extension = data->extensions_required[i];
        Require(extension == "KHR_materials_unlit" ||
                    extension == "KHR_materials_emissive_strength" ||
                    extension == "KHR_mesh_quantization",
                "unsupported required glTF extension");
    }
    auto result = std::make_shared<GltfAsset>();
    result->meshes.resize(data->meshes_count);
    for (cgltf_size mesh = 0; mesh < data->meshes_count; ++mesh)
    {
        const auto& source = data->meshes[mesh];
        for (cgltf_size p = 0; p < source.primitives_count; ++p)
        {
            result->meshes[mesh].push_back(ImportPrimitive(source.primitives[p]));
        }
    }
    result->nodes.resize(data->nodes_count);
    for (cgltf_size i = 0; i < data->nodes_count; ++i)
    {
        const auto& src = data->nodes[i];
        auto& node = result->nodes[i];
        node.name = src.name ? src.name : "";
        node.parent = src.parent ? static_cast<int>(src.parent - data->nodes) : -1;
        node.mesh = src.mesh ? static_cast<int>(src.mesh - data->meshes) : -1;
        node.skin = src.skin ? static_cast<int>(src.skin - data->skins) : -1;
        node.matrixAuthored = src.has_matrix != 0;
        std::copy_n(src.translation, 3, node.translation.begin());
        std::copy_n(src.rotation, 4, node.rotation.begin());
        std::copy_n(src.scale, 3, node.scale.begin());
        cgltf_node_transform_local(&src, node.matrix.data());
        for (float value : node.matrix)
        {
            Require(std::isfinite(value), "invalid node transform");
        }
    }
    // Parent-before-child traversal is independent of the order in the glTF node array.
    std::vector<std::vector<int>> children(result->nodes.size());
    for (std::size_t i = 0; i < result->nodes.size(); ++i)
    {
        const int parent = result->nodes[i].parent;
        if (parent < 0)
        {
            result->hierarchy.push_back(static_cast<int>(i));
        }
        else
        {
            children[parent].push_back(static_cast<int>(i));
        }
    }
    for (std::size_t i = 0; i < result->hierarchy.size(); ++i)
    {
        const auto& next = children[result->hierarchy[i]];
        result->hierarchy.insert(result->hierarchy.end(), next.begin(), next.end());
    }
    Require(result->hierarchy.size() == result->nodes.size(), "node hierarchy contains a cycle");
    const cgltf_scene* scene = data->scene          ? data->scene
                               : data->scenes_count ? &data->scenes[0]
                                                    : nullptr;
    if (scene)
    {
        for (cgltf_size i = 0; i < scene->nodes_count; ++i)
        {
            result->nodes[scene->nodes[i] - data->nodes].visible = true;
        }
    }
    for (int i : result->hierarchy)
    {
        auto& node = result->nodes[i];
        node.visible =
            !scene || node.visible || (node.parent >= 0 && result->nodes[node.parent].visible);
    }
    for (cgltf_size i = 0; i < data->skins_count; ++i)
    {
        const auto& src = data->skins[i];
        Require(src.joints_count > 0 && src.joints_count <= 1024,
                "skin joint count outside 1..1024");
        GltfSkin skin;
        skin.name = src.name ? src.name : "";
        const auto matrices = src.inverse_bind_matrices
                                  ? Unpack(src.inverse_bind_matrices, cgltf_type_mat4)
                                  : std::vector<float>{};
        Require(matrices.empty() || src.inverse_bind_matrices->count >= src.joints_count,
                "missing inverse bind matrices");
        for (cgltf_size j = 0; j < src.joints_count; ++j)
        {
            skin.joints.push_back(static_cast<int>(src.joints[j] - data->nodes));
            auto inverse = Identity();
            if (!matrices.empty())
            {
                std::copy_n(matrices.data() + j * 16, 16, inverse.begin());
            }
            skin.inverseBind.push_back(inverse);
        }
        result->skins.push_back(std::move(skin));
    }
    for (const auto& node : result->nodes)
    {
        if (node.mesh < 0)
        {
            continue;
        }
        for (const auto& primitive : result->meshes[node.mesh])
        {
            Require(node.skin < 0 || primitive.skinned,
                    "skin node requires weighted mesh primitives");
            if (node.skin < 0)
            {
                continue;
            }
            for (const auto& vertex : primitive.vertices)
            {
                for (int set = 0; set < 2; ++set)
                {
                    for (int j = 0; j < 4; ++j)
                    {
                        Require(vertex.weights[set][j] == 0 ||
                                    vertex.joints[set][j] < result->skins[node.skin].joints.size(),
                                "vertex references a missing joint");
                    }
                }
            }
        }
    }
    for (cgltf_size i = 0; i < data->animations_count; ++i)
    {
        const auto& src = data->animations[i];
        GltfClip clip;
        clip.name = src.name ? src.name : "clip_" + std::to_string(i);
        for (cgltf_size c = 0; c < src.channels_count; ++c)
        {
            const auto& channel = src.channels[c];
            Require(channel.target_node && channel.sampler, "animation has no target or sampler");
            Require(channel.target_path == cgltf_animation_path_type_translation ||
                        channel.target_path == cgltf_animation_path_type_rotation ||
                        channel.target_path == cgltf_animation_path_type_scale,
                    "only TRS animation channels are supported");
            GltfTrack track;
            track.node = static_cast<int>(channel.target_node - data->nodes);
            Require(!result->nodes[track.node].matrixAuthored,
                    "animated nodes must use TRS instead of matrix");
            track.path = channel.target_path == cgltf_animation_path_type_rotation
                             ? GltfTrack::Path::Rotation
                         : channel.target_path == cgltf_animation_path_type_scale
                             ? GltfTrack::Path::Scale
                             : GltfTrack::Path::Translation;
            const auto& sampler = *channel.sampler;
            track.interpolation = sampler.interpolation == cgltf_interpolation_type_cubic_spline
                                      ? GltfTrack::Interpolation::CubicSpline
                                  : sampler.interpolation == cgltf_interpolation_type_step
                                      ? GltfTrack::Interpolation::Step
                                      : GltfTrack::Interpolation::Linear;
            track.times = Unpack(sampler.input, cgltf_type_scalar);
            for (std::size_t k = 0; k < track.times.size(); ++k)
            {
                Require(track.times[k] >= 0 && (!k || track.times[k] > track.times[k - 1]),
                        "key times must be nonnegative and increasing");
            }
            const bool rotation = track.path == GltfTrack::Path::Rotation;
            const auto values =
                Unpack(sampler.output, rotation ? cgltf_type_vec4 : cgltf_type_vec3);
            const int components = rotation ? 4 : 3;
            const std::size_t count =
                track.times.size() *
                (track.interpolation == GltfTrack::Interpolation::CubicSpline ? 3 : 1);
            Require(sampler.output->count == count,
                    "animation output count does not match key times");
            track.values.resize(count);
            for (std::size_t k = 0; k < count; ++k)
            {
                std::copy_n(values.data() + k * components, components, track.values[k].begin());
            }
            clip.duration = std::max(clip.duration, track.times.back());
            clip.tracks.push_back(std::move(track));
        }
        result->clips.push_back(std::move(clip));
    }
    result->Sample(-1, 0, false, result->bindPose);
    return result;
}

int GltfAsset::FindClip(const std::string& name) const
{
    const auto equal = [](const std::string& a, const std::string& b)
    {
        return a.size() == b.size() && std::equal(a.begin(),
                                                  a.end(),
                                                  b.begin(),
                                                  [](unsigned char x, unsigned char y)
                                                  {
                                                      return std::tolower(x) == std::tolower(y);
                                                  });
    };
    for (std::size_t i = 0; i < clips.size(); ++i)
    {
        if (equal(clips[i].name, name))
        {
            return static_cast<int>(i);
        }
    }
    // Rig prefixes are authoring IDs. Simulation movement must use the in-place variant.
    const std::string wanted = equal(name, "walk")  ? "Walk_IP"
                               : equal(name, "run") ? "Run_IP"
                                                    : name;
    for (std::size_t i = 0; i < clips.size(); ++i)
    {
        const auto separator = clips[i].name.rfind("__");
        const auto suffix =
            separator == std::string::npos ? clips[i].name : clips[i].name.substr(separator + 2);
        if (equal(suffix, wanted))
        {
            return static_cast<int>(i);
        }
    }
    return -1;
}

void GltfAsset::Sample(int index, float time, bool loop, GltfPose& pose) const
{
    auto& local = pose.local;
    local.clear();
    local.reserve(nodes.size());
    for (const auto& node : nodes)
    {
        local.push_back(node.matrix);
    }
    if (index >= 0 && index < static_cast<int>(clips.size()))
    {
        const auto& clip = clips[index];
        time = std::isfinite(time) ? std::max(0.0f, time) : 0;
        time = loop && clip.duration > 0 ? std::fmod(time, clip.duration)
                                         : std::min(time, clip.duration);
        auto& translations = pose.translations;
        auto& rotations = pose.rotations;
        auto& scales = pose.scales;
        translations.clear();
        rotations.clear();
        scales.clear();
        translations.reserve(nodes.size());
        rotations.reserve(nodes.size());
        scales.reserve(nodes.size());
        for (const auto& node : nodes)
        {
            translations.push_back(node.translation);
            rotations.push_back(node.rotation);
            scales.push_back(node.scale);
        }
        for (const auto& track : clip.tracks)
        {
            const auto upper = std::upper_bound(track.times.begin(), track.times.end(), time);
            const std::size_t a = upper == track.times.begin()
                                      ? 0
                                      : static_cast<std::size_t>(upper - track.times.begin() - 1);
            const std::size_t b = std::min(a + 1, track.times.size() - 1);
            const float dt = track.times[b] - track.times[a];
            const float t = dt > 0 ? std::clamp((time - track.times[a]) / dt, 0.0f, 1.0f) : 0;
            const bool cubic = track.interpolation == GltfTrack::Interpolation::CubicSpline;
            Vec4 value = track.values[a * (cubic ? 3 : 1) + (cubic ? 1 : 0)];
            if (cubic && a != b)
            {
                const float t2 = t * t;
                const float t3 = t2 * t;
                for (int j = 0; j < 4; ++j)
                {
                    value[j] = (2 * t3 - 3 * t2 + 1) * value[j] +
                               (t3 - 2 * t2 + t) * dt * track.values[a * 3 + 2][j] +
                               (-2 * t3 + 3 * t2) * track.values[b * 3 + 1][j] +
                               (t3 - t2) * dt * track.values[b * 3][j];
                }
            }
            else if (track.interpolation == GltfTrack::Interpolation::Linear)
            {
                if (track.path == GltfTrack::Path::Rotation)
                {
                    value = Slerp(value, track.values[b], t);
                }
                else
                {
                    for (int j = 0; j < 4; ++j)
                    {
                        value[j] = value[j] * (1 - t) + track.values[b][j] * t;
                    }
                }
            }
            if (track.path == GltfTrack::Path::Translation)
            {
                translations[track.node] = value;
            }
            else if (track.path == GltfTrack::Path::Scale)
            {
                scales[track.node] = value;
            }
            else
            {
                rotations[track.node] = Normalize(value);
            }
        }
        for (std::size_t i = 0; i < nodes.size(); ++i)
        {
            if (!nodes[i].matrixAuthored)
            {
                local[i] = Compose(translations[i], rotations[i], scales[i]);
            }
        }
    }
    pose.global.resize(nodes.size());
    for (int i : hierarchy)
    {
        pose.global[i] =
            nodes[i].parent < 0 ? local[i] : Multiply(pose.global[nodes[i].parent], local[i]);
    }
}

void ModelAnimator::Bind(std::shared_ptr<const GltfAsset> asset)
{
    if (m_Asset == asset)
    {
        return;
    }
    m_Asset = std::move(asset);
    m_Clip = -1;
    m_Time = 0;
    m_Pose = m_Asset ? m_Asset->bindPose : GltfPose{};
}

bool ModelAnimator::Play(const std::string& name, bool loop, float speed)
{
    const int clip = m_Asset ? m_Asset->FindClip(name) : -1;
    if (clip < 0 || !std::isfinite(speed) || speed < 0)
    {
        return false;
    }
    m_Clip = clip;
    m_Time = 0;
    m_Loop = loop;
    m_Speed = speed;
    m_Asset->Sample(m_Clip, m_Time, m_Loop, m_Pose);
    return true;
}

void ModelAnimator::Update(float dt)
{
    if (!m_Asset || m_Clip < 0 || !std::isfinite(dt) || dt < 0)
    {
        return;
    }
    const float duration = m_Asset->clips[m_Clip].duration;
    const double next = double(m_Time) + double(dt) * m_Speed;
    m_Time = m_Loop && duration > 0 ? static_cast<float>(std::fmod(next, duration))
                                    : static_cast<float>(std::min(next, double(duration)));
    m_Asset->Sample(m_Clip, m_Time, m_Loop, m_Pose);
}

const GltfPose& ModelAnimator::Pose() const
{
    return m_Pose;
}
