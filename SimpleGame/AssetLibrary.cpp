#include "stdafx.h"
#include "AssetLibrary.h"
#include "FrameProfiler.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#pragma warning(push, 0)
#include "Dependencies/nlohmann/json.hpp"
#pragma warning(pop)
#include <fstream>
#include <iostream>

namespace
{
    using Json = nlohmann::json;

    Json ReadJson(const std::filesystem::path& path)
    {
        std::ifstream file(path, std::ios::binary | std::ios::ate);
        if (!file || file.tellg() > 16 * 1024 * 1024)
        {
            throw std::runtime_error("missing or oversized JSON: " + path.u8string());
        }
        file.seekg(0);
        return Json::parse(file);
    }

    std::filesystem::path FindRoot(const std::filesystem::path& executable)
    {
        std::vector<wchar_t> environment(32768);
        const DWORD length = GetEnvironmentVariableW(
            L"GSE_ASSET_ROOT", environment.data(), static_cast<DWORD>(environment.size()));
        if (length && length < environment.size())
        {
            return std::filesystem::path(std::wstring(environment.data(), length));
        }
        const auto packaged = executable / L"Assets" / L"lowpoly_kit_v1";
        for (auto root = executable; !root.empty(); root = root.parent_path())
        {
            const auto candidate = root / L"art" / L"lowpoly_kit_v1";
            if (std::filesystem::is_regular_file(candidate / L"asset_catalog.json"))
            {
                return candidate;
            }
            if (root == root.parent_path())
            {
                break;
            }
        }
        return packaged;
    }

    std::map<int, ModelMath::Vec4> Palettes(const Json& entries)
    {
        std::map<int, ModelMath::Vec4> result;
        for (const auto& entry : entries)
        {
            const auto rgb = entry.at("linear_rgb").get<std::array<float, 3>>();
            for (float c : rgb)
            {
                if (!std::isfinite(c) || c < 0)
                {
                    throw std::runtime_error("invalid linear palette color");
                }
            }
            if (!result
                     .emplace(entry.at("index").get<int>(),
                              ModelMath::Vec4{rgb[0], rgb[1], rgb[2], 1})
                     .second)
            {
                throw std::runtime_error("duplicate palette index");
            }
        }
        return result;
    }
} // namespace

bool AssetLibrary::Reload(const std::filesystem::path& executableDirectory)
{
    try
    {
        const auto root = std::filesystem::weakly_canonical(FindRoot(executableDirectory));
        const auto catalog = ReadJson(root / L"asset_catalog.json");
        if (catalog.at("schema_version") != 1 || catalog.at("glb_axes").at("up") != "+Y" ||
            catalog.at("glb_axes").at("forward") != "+Z")
        {
            throw std::runtime_error("unsupported catalog version or glTF axes");
        }
        std::map<std::string, std::filesystem::path> files;
        std::map<std::pair<std::string, int>, std::string> slots;
        for (const auto& entry : catalog.at("assets"))
        {
            const auto id = entry.at("mesh").get<std::string>();
            const auto relative = std::filesystem::u8path(entry.at("file").get<std::string>());
            const auto path = std::filesystem::weakly_canonical(root / relative);
            const auto within = path.lexically_relative(root);
            if (id.empty() || relative.is_absolute() || within.empty() || *within.begin() == ".." ||
                (path.extension() != L".glb" && path.extension() != L".gltf"))
            {
                throw std::runtime_error("invalid asset catalog path");
            }
            if (!files.emplace(id, path).second)
            {
                throw std::runtime_error("duplicate asset ID: " + id);
            }
            const int index = entry.at("index").get<int>();
            if (index <= 0 ||
                !slots.emplace(std::make_pair(entry.at("slot").get<std::string>(), index), id)
                     .second)
            {
                throw std::runtime_error("duplicate or nonpositive slot index");
            }
        }
        const auto cloth = Palettes(catalog.at("materials").at("cloth_palettes"));
        const auto skin = Palettes(catalog.at("materials").at("skin_palettes"));
        std::map<std::string, NpcAppearance> appearances;
        const auto presetsPath = root / L"npc_appearance_presets.json";
        if (std::filesystem::exists(presetsPath))
        {
            const auto presets = ReadJson(presetsPath);
            if (presets.at("schema_version") != 1)
            {
                throw std::runtime_error("unsupported appearance preset version");
            }
            for (const auto& entry : presets.at("presets"))
            {
                NpcAppearance appearance;
                appearance.key = entry.at("appearance_key").get<std::string>();
                appearance.sourceName = entry.at("name").get<std::string>();
                const auto& parts = entry.at("parts");
                for (const auto& slotEntry : catalog.at("slot_order"))
                {
                    const auto slot = slotEntry.get<std::string>();
                    const int index = parts.at(slot).get<int>();
                    if (index < 0)
                    {
                        throw std::runtime_error("negative part index");
                    }
                    if (!index)
                    {
                        continue;
                    }
                    appearance.assets.push_back(slots.at({slot, index}));
                }
                for (const auto& required : catalog.at("required_slots"))
                {
                    if (parts.at(required.get<std::string>()).get<int>() == 0)
                    {
                        throw std::runtime_error("missing required appearance part");
                    }
                }
                const auto& rules = catalog.at("compatibility");
                const int hair = parts.at("hair").get<int>();
                const int headwear = parts.at("headwear").get<int>();
                const auto allowed = headwear == 1   ? rules.at("headwear_1_allowed_hair")
                                     : headwear == 2 ? rules.at("headwear_2_allowed_hair")
                                                     : Json();
                if (!allowed.is_null() &&
                    std::find(allowed.begin(), allowed.end(), hair) == allowed.end())
                {
                    throw std::runtime_error("incompatible headwear and hair");
                }
                const auto& disallowed = rules.at("back_1_disallowed_hair");
                if (parts.at("back").get<int>() == 1 &&
                    std::find(disallowed.begin(), disallowed.end(), hair) != disallowed.end())
                {
                    throw std::runtime_error("incompatible quiver and hair");
                }
                appearance.style.cloth = cloth.at(entry.at("palette_index").get<int>());
                appearance.style.skin = skin.at(entry.at("skin_index").get<int>());
                if (!appearances.emplace(appearance.key, appearance).second)
                {
                    throw std::runtime_error("duplicate appearance key");
                }
            }
        }
        std::map<std::string, std::string> bindings;
        const auto bindingsJson = catalog.value("runtime_bindings", Json::object());
        for (const auto& entry : bindingsJson.items())
        {
            const auto id = entry.value().get<std::string>();
            if (!files.count(id))
            {
                throw std::runtime_error("runtime binding references unknown asset");
            }
            bindings.emplace(entry.key(), id);
        }
        m_Root = root;
        m_Files = std::move(files);
        m_Slots = std::move(slots);
        m_Appearances = std::move(appearances);
        m_Bindings = std::move(bindings);
        m_Cache.clear();
        m_Warnings.clear();
        const std::string message = "asset_catalog root=" + root.u8string() +
                                    " assets=" + std::to_string(m_Files.size()) +
                                    " appearances=" + std::to_string(m_Appearances.size());
        FrameProfiler::Event(message);
        std::cout << "[Assets] " << message << '\n';
        // Parse and validate once here; failed files are negatively cached until explicit reload.
        for (const auto& entry : m_Files)
        {
            Get(entry.first);
        }
        return true;
    }
    catch (const std::exception& e)
    {
        WarnOnce("catalog", std::string("catalog reload failed: ") + e.what());
        return false;
    }
}

std::shared_ptr<const GltfAsset> AssetLibrary::Get(const std::string& id)
{
    const auto entry = m_Files.find(id);
    if (entry == m_Files.end())
    {
        return {};
    }
    const auto cached = m_Cache.find(entry->second);
    if (cached != m_Cache.end())
    {
        return cached->second;
    }
    std::shared_ptr<const GltfAsset> asset;
    try
    {
        const auto start = std::chrono::steady_clock::now();
        asset = GltfAsset::Load(entry->second);
        for (const auto& clip : asset->clips)
        {
            FrameProfiler::Event("asset_clip id=" + id + " name=" + clip.name +
                                 " duration_s=" + std::to_string(clip.duration) +
                                 " tracks=" + std::to_string(clip.tracks.size()));
        }
        std::size_t vertices = 0;
        for (const auto& mesh : asset->meshes)
        {
            for (const auto& primitive : mesh)
            {
                vertices += primitive.vertices.size();
            }
        }
        FrameProfiler::Event("asset_loaded id=" + id + " vertices=" + std::to_string(vertices) +
                             " skins=" + std::to_string(asset->skins.size()) +
                             " clips=" + std::to_string(asset->clips.size()) + " import_ms=" +
                             std::to_string(std::chrono::duration<double, std::milli>(
                                                std::chrono::steady_clock::now() - start)
                                                .count()));
    }
    catch (const std::exception& e)
    {
        WarnOnce(id,
                 "asset_failed id=" + id + " file=" + entry->second.u8string() +
                     " reason=" + e.what());
    }
    m_Cache.emplace(entry->second, asset);
    return asset;
}

const NpcAppearance* AssetLibrary::Appearance(const std::string& key,
                                              const std::string& sourceName) const
{
    const auto found = m_Appearances.find(key);
    return found == m_Appearances.end() ||
                   (!sourceName.empty() && found->second.sourceName != sourceName)
               ? nullptr
               : &found->second;
}

std::string AssetLibrary::Slot(const std::string& slot, int index) const
{
    const auto found = m_Slots.find({slot, index});
    return found == m_Slots.end() ? "" : found->second;
}

std::string AssetLibrary::Binding(const std::string& role) const
{
    const auto found = m_Bindings.find(role);
    return found == m_Bindings.end() ? "" : found->second;
}

void AssetLibrary::WarnOnce(const std::string& key, const std::string& message)
{
    if (m_Warnings.insert(key).second)
    {
        FrameProfiler::Event(message);
        std::cerr << "[Assets] " << message << '\n';
    }
}

const std::filesystem::path& AssetLibrary::Root() const
{
    return m_Root;
}
