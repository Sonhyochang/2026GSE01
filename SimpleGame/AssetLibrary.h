#pragma once
#include "GltfAsset.h"
#include <map>
#include <set>

struct ModelStyle
{
    ModelMath::Vec4 cloth{1, 1, 1, 0};
    ModelMath::Vec4 skin{1, 1, 1, 0};
    ModelMath::Vec4 tint{1, 1, 1, 1};
};

struct NpcAppearance
{
    std::string key;
    std::string sourceName;
    std::vector<std::string> assets;
    ModelStyle style;
    std::string riggedAsset;
    std::vector<int> selectedNodes;
};

// Catalog IDs and slot-local indices are authoring contracts, never Actor IDs.
class AssetLibrary
{
public:
    bool Reload(const std::filesystem::path& executableDirectory);
    std::shared_ptr<const GltfAsset> Get(const std::string& id);
    const NpcAppearance* Appearance(const std::string& key,
                                    const std::string& sourceName = "") const;
    std::string Slot(const std::string& slot, int index) const;
    std::string Binding(const std::string& role) const;
    void WarnOnce(const std::string& key, const std::string& message);
    const std::filesystem::path& Root() const;

private:
    void LoadRiggedCharacters();
    void LoadRiggedAnimals();
    void LoadCoastalTemple();
    std::filesystem::path m_Root;
    std::map<std::string, std::filesystem::path> m_Files;
    std::map<std::pair<std::string, int>, std::string> m_Slots;
    std::map<std::string, std::string> m_Bindings;
    std::map<std::string, NpcAppearance> m_Appearances;
    std::map<std::filesystem::path, std::shared_ptr<const GltfAsset>> m_Cache;
    std::set<std::string> m_Warnings;
};
