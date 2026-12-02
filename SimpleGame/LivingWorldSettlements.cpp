#include "stdafx.h"
#include "LivingWorld.h"
#include "RenderActor.h"
#include "TempleArchitecture.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace
{
    Color Shade(Color color, float amount)
    {
        return {color.r * amount, color.g * amount, color.b * amount, color.a, color.emission};
    }

    double RoadDistance(ActorPosition p, ActorPosition a, ActorPosition b)
    {
        const double dx = b.x - a.x;
        const double dy = b.y - a.y;
        const double length = dx * dx + dy * dy;
        const double t =
            length > 0 ? std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / length, 0.0, 1.0) : 0;
        return std::hypot(p.x - a.x - t * dx, p.y - a.y - t * dy);
    }
} // namespace

const std::array<WorldVillage, 7>& LivingWorld::Villages()
{
    // A hub and six neighbors. Neighbor-center travel is 55.6~56 tiles / 2.8 tiles/s.
    static const std::array<WorldVillage, 7> villages = {
        {{"solnae", "솔내마을", {0, 0}, 20, 65, 60, 60},
         {"haedam", "해담마을", {-56, 0}, 20, 95, 40, 30},
         {"cheongwol", "청월마을", {-28, 48}, 20, 45, 40, 95},
         {"baramjae", "바람재마을", {28, 48}, 20, 50, 95, 35},
         {"sanmil", "산밀마을", {-28, -48}, 20, 40, 90, 50},
         {"yeonha", "연하마을", {28, -48}, 20, 85, 50, 70},
         {"byeolmaru", "별마루마을", {56, 0}, 20, 70, 70, 80}}};
    return villages;
}

const WorldVillage& LivingWorld::VillageById(const std::string& id)
{
    for (const auto& village : Villages())
    {
        if (id == village.id)
        {
            return village;
        }
    }
    return Villages().front();
}

const WorldVillage& LivingWorld::NearestVillage(ActorPosition position)
{
    return *std::min_element(Villages().begin(),
                             Villages().end(),
                             [position](const auto& a, const auto& b)
                             {
                                 return ActorDistance(position, a.center) <
                                        ActorDistance(position, b.center);
                             });
}

ActorPosition LivingWorld::MarketFor(const std::string& id)
{
    const auto p = VillageById(id).center;
    return {p.x + 2, p.y + 1};
}

ActorPosition LivingWorld::ForageFor(const std::string& id)
{
    const auto p = VillageById(id).center;
    return {p.x + Forest.x, p.y + Forest.y};
}

ActorPosition LivingWorld::FarmFor(const std::string& id)
{
    const auto center = VillageById(id).center;
    return {center.x + FarmOffset.x, center.y + FarmOffset.y};
}

ActorPosition LivingWorld::MeditationFor(const std::string& id)
{
    if (id == "solnae")
    {
        return Temple;
    }
    const auto p = VillageById(id).center;
    return {p.x - 4, p.y - 4};
}

const std::vector<std::pair<ActorPosition, ActorPosition>>& LivingWorld::Roads()
{
    static const auto roads = []
    {
        std::vector<std::pair<ActorPosition, ActorPosition>> result;
        const auto& villages = Villages();
        for (std::size_t i = 0; i < villages.size(); ++i)
        {
            const auto p = villages[i].center;
            for (std::size_t j = i + 1; j < villages.size(); ++j)
            {
                if (ActorDistance(p, villages[j].center) <= 57)
                {
                    result.push_back({p, villages[j].center});
                }
            }
            result.push_back({{p.x - 20, p.y}, {p.x + 20, p.y}});
            result.push_back({{p.x, p.y - 20}, FarmFor(villages[i].id)});
            for (const auto offset : {Forest, HuntingGround, Battlefield})
            {
                result.push_back({p, {p.x + offset.x, p.y + offset.y}});
            }
        }
        return result;
    }();
    return roads;
}

bool LivingWorld::VillageFloor(double x, double y)
{
    for (const auto& village : Villages())
    {
        if (std::abs(x - village.center.x) <= village.radius &&
            std::abs(y - village.center.y) <= village.radius)
        {
            return true;
        }
    }
    return false;
}

bool LivingWorld::SettlementRoad(double x, double y)
{
    for (const auto& road : Roads())
    {
        if (RoadDistance({x, y}, road.first, road.second) <= 1.25)
        {
            return true;
        }
    }
    return false;
}

bool LivingWorld::SettlementFloor(double x, double y)
{
    if (VillageFloor(x, y) || SettlementRoad(x, y))
    {
        return true;
    }
    for (const auto& village : Villages())
    {
        if (std::abs(x - village.center.x - FarmOffset.x) <= 4 &&
            std::abs(y - village.center.y - FarmOffset.y) <= 3)
        {
            return true;
        }
        for (const auto offset : {Forest, HuntingGround, Battlefield})
        {
            if (std::abs(x - village.center.x - offset.x) <= 4 &&
                std::abs(y - village.center.y - offset.y) <= 4)
            {
                return true;
            }
        }
    }
    return false;
}

WorldHouse* LivingWorld::House(std::uint64_t id)
{
    return id && id <= m_Houses.size() ? &m_Houses[static_cast<std::size_t>(id - 1)] : nullptr;
}

const WorldHouse* LivingWorld::House(std::uint64_t id) const
{
    return id && id <= m_Houses.size() ? &m_Houses[static_cast<std::size_t>(id - 1)] : nullptr;
}

WorldHouse* LivingWorld::VacantHouse(const std::string& villageId)
{
    for (auto& house : m_Houses)
    {
        if (house.villageId == villageId && !house.resident && !house.reservedBy)
        {
            return &house;
        }
    }
    return nullptr;
}

bool LivingWorld::HousingBlocked(double x, double y) const
{
    const int cx = static_cast<int>(std::round(x));
    const int cy = static_cast<int>(std::round(y));
    for (int dy = -1; dy <= 1; ++dy)
    {
        for (int dx = -1; dx <= 1; ++dx)
        {
            const auto found = m_HouseCells.find({cx + dx, cy + dy});
            if (found == m_HouseCells.end())
            {
                continue;
            }
            const auto* house = House(found->second);
            if (std::abs(x - house->position.x) <= 0.94 && std::abs(y - house->position.y) <= 0.94)
            {
                return true;
            }
        }
    }
    return false;
}

std::uint64_t LivingWorld::CreateHouse(const std::string& villageId)
{
    const auto& village = VillageById(villageId);
    std::vector<ActorPosition> plots;
    for (int y = -18; y <= 18; y += 3)
    {
        for (int x = -18; x <= 18; x += 3)
        {
            if (std::abs(x) <= 6 && std::abs(y) <= 6)
            {
                continue;
            }
            plots.push_back({village.center.x + x, village.center.y + y});
        }
    }
    const auto hash = [](ActorPosition p)
    {
        return static_cast<std::uint32_t>(static_cast<int>(p.x)) * 73856093u ^
               static_cast<std::uint32_t>(static_cast<int>(p.y)) * 19349663u;
    };
    std::stable_sort(plots.begin(),
                     plots.end(),
                     [&](auto a, auto b)
                     {
                         return hash(a) < hash(b);
                     });
    for (const auto p : plots)
    {
        if (m_HouseCells.count({static_cast<int>(p.x), static_cast<int>(p.y)}))
        {
            continue;
        }
        const auto tx = static_cast<std::int64_t>(std::llround((p.x - 12) / 48)) * 48 + 12;
        const auto ty = static_cast<std::int64_t>(std::llround((p.y + 12) / 48)) * 48 - 12;
        const int radius = TempleArchitecture::CourtyardRadiusForSite(tx, ty) + 2;
        if (std::abs(p.x - tx) <= radius && std::abs(p.y - ty) <= radius)
        {
            continue;
        }
        bool clear = true;
        for (const auto& road : Roads())
        {
            if (RoadDistance(p, road.first, road.second) < 2.3)
            {
                clear = false;
                break;
            }
        }
        for (int dy = -1; clear && dy <= 1; ++dy)
        {
            for (int dx = -1; dx <= 1; ++dx)
            {
                if (!m_Walkable(p.x + dx, p.y + dy))
                {
                    clear = false;
                    break;
                }
            }
        }
        if (!clear)
        {
            continue;
        }
        const std::uint64_t id = m_Houses.size() + 1;
        m_Houses.push_back({id, villageId, p, {p.x + 1, p.y + 1}});
        m_HouseCells.emplace(std::make_pair(static_cast<int>(p.x), static_cast<int>(p.y)), id);
        m_Scene.Spawn<RenderActor>(0,
                                   "Resident house",
                                   p,
                                   ActorLayer::World,
                                   [this, id](const Actor&, const SceneView& view)
                                   {
                                       DrawHouse(id, view);
                                   });
        if (!m_NavWalkable.empty())
        {
            const int side = NavRadius * 2 + 1;
            for (int dy = -2; dy <= 2; ++dy)
            {
                for (int dx = -2; dx <= 2; ++dx)
                {
                    const int x = static_cast<int>(p.x) + dx;
                    const int y = static_cast<int>(p.y) + dy;
                    if (std::abs(x) <= NavRadius && std::abs(y) <= NavRadius)
                    {
                        m_NavWalkable[(y + NavRadius) * side + x + NavRadius] =
                            m_Walkable(x, y) ? 1 : 0;
                    }
                }
            }
        }
        return id;
    }
    return 0;
}

void LivingWorld::InitializeHousing()
{
    for (const auto& village : Villages())
    {
        int count = 0;
        while (count < 36 && CreateHouse(village.id))
        {
            ++count;
        }
        if (count < InitialResidents)
        {
            throw std::runtime_error("Insufficient residential plots for village: " +
                                     std::string(village.id));
        }
        const ActorPosition post{village.center.x + 1, village.center.y + 2};
        m_Scene.Spawn<RenderActor>(0,
                                   "Village herb field",
                                   FarmFor(village.id),
                                   ActorLayer::GroundEffect,
                                   [this](const Actor& actor, const SceneView& view)
                                   {
                                       const auto center = actor.WorldPosition();
                                       if (!view.Visible(center, 260))
                                       {
                                           return;
                                       }
                                       const float height = Elevation(center) + 1;
                                       const auto project = [&](double x, double y)
                                       {
                                           return view.Project({center.x + x, center.y + y},
                                                               height);
                                       };
                                       view.renderer.Quad(project(-3.5, -2.5),
                                                          project(3.5, -2.5),
                                                          project(3.5, 2.5),
                                                          project(-3.5, 2.5),
                                                          {0.30f, 0.21f, 0.13f, 1});
                                       for (int row = -2; row <= 2; row += 2)
                                       {
                                           view.renderer.Line(project(-3.3, row),
                                                              project(3.3, row),
                                                              {0.45f, 0.32f, 0.19f, 1},
                                                              3 * view.zoom);
                                           for (int plant = -3; plant <= 3; ++plant)
                                           {
                                               const auto tip = project(plant, row);
                                               view.renderer.Ellipse(tip.x,
                                                                     tip.y - 2 * view.zoom,
                                                                     5 * view.zoom,
                                                                     3 * view.zoom,
                                                                     {0.39f, 0.54f, 0.25f, 1});
                                           }
                                       }
                                   });
        m_Scene.Spawn<RenderActor>(
            0,
            "Village post box",
            post,
            ActorLayer::World,
            [this](const Actor& actor, const SceneView& view)
            {
                const auto p =
                    view.Project(actor.WorldPosition(), Elevation(actor.WorldPosition()));
                const float z = view.zoom;
                view.renderer.Rect(
                    p.x - 2 * z, p.y - 34 * z, 4 * z, 35 * z, {0.32f, 0.23f, 0.15f, 1});
                view.renderer.Rect(
                    p.x - 12 * z, p.y - 34 * z, 24 * z, 16 * z, {0.56f, 0.28f, 0.18f, 1});
                view.renderer.Line({p.x - 8 * z, p.y - 25 * z},
                                   {p.x + 8 * z, p.y - 25 * z},
                                   {0.93f, 0.78f, 0.49f, 1},
                                   2 * z);
            });
    }
}

int LivingWorld::Residents(const std::string& villageId, bool includeReserved) const
{
    int count = 0;
    for (const auto id : m_Npcs)
    {
        const auto* npc = Npc(id);
        if (npc && npc->state.villageId == villageId)
        {
            ++count;
        }
        if (includeReserved && npc && npc->state.migrationTarget == villageId)
        {
            ++count;
        }
    }
    return count;
}

int LivingWorld::Vacancies(const std::string& villageId) const
{
    return static_cast<int>(std::count_if(m_Houses.begin(),
                                          m_Houses.end(),
                                          [&](const auto& h)
                                          {
                                              return h.villageId == villageId && !h.resident &&
                                                     !h.reservedBy;
                                          }));
}

void LivingWorld::DrawHouse(std::uint64_t id, const SceneView& view) const
{
    const auto* house = House(id);
    if (!house)
    {
        return;
    }
    const auto asset = view.renderer.Assets().Slot("building", id % 3 == 0 ? 2 : 1);
    if (!asset.empty() && view.Model(asset, house->position, Elevation(house->position), 0.48f))
    {
        return;
    }
    auto& r = view.renderer;
    const Point p = view.Project(house->position, Elevation(house->position));
    const float z = view.zoom;
    const float w = 40.0f * z;
    const float h = 34.0f * z;
    r.Ellipse(p.x, p.y + 8 * z, w * 1.2f, 18 * z, {0.025f, 0.035f, 0.035f, 0.4f});
    r.Quad({p.x - w * 0.8f, p.y - h},
           {p.x, p.y - h - 15 * z},
           {p.x + w * 0.8f, p.y - h},
           {p.x, p.y - h + 16 * z},
           {0.42f, 0.37f, 0.26f, 1});
    r.Quad({p.x - w * 0.8f, p.y - h},
           {p.x, p.y - h + 16 * z},
           {p.x, p.y + 12 * z},
           {p.x - w * 0.8f, p.y - 5 * z},
           {0.39f, 0.32f, 0.23f, 1});
    r.Quad({p.x, p.y - h + 16 * z},
           {p.x + w * 0.8f, p.y - h},
           {p.x + w * 0.8f, p.y - 5 * z},
           {p.x, p.y + 12 * z},
           {0.51f, 0.43f, 0.29f, 1});
    r.Rect(p.x + 5 * z, p.y - 22 * z, 12 * z, 24 * z, {0.17f, 0.17f, 0.13f, 1});
    r.Rect(p.x - 22 * z, p.y - 23 * z, 10 * z, 10 * z, {0.80f, 0.54f, 0.25f, 1, 2.8f});
    const Color roof{0.32f, 0.29f, 0.20f, 1};
    r.Quad({p.x - w, p.y - h + 4 * z},
           {p.x - 8 * z, p.y - h - 33 * z},
           {p.x + w, p.y - h - 8 * z},
           {p.x + 7 * z, p.y - h + 21 * z},
           roof);
    r.Triangle({p.x - w, p.y - h + 4 * z},
               {p.x - w - 8 * z, p.y - h - 5 * z},
               {p.x - w + 19 * z, p.y - h - 2 * z},
               roof);
    r.Triangle({p.x + w, p.y - h - 8 * z},
               {p.x + w + 8 * z, p.y - h - 17 * z},
               {p.x + w - 18 * z, p.y - h - 13 * z},
               roof);
    r.Line({p.x - 8 * z, p.y - h - 33 * z},
           {p.x + w, p.y - h - 8 * z},
           {0.48f, 0.52f, 0.43f, 1},
           2 * z);
    for (int i = 1; i < 7; ++i)
    {
        const float t = i / 7.0f;
        r.Line({p.x - w + (w - 8 * z) * t, p.y - h + 4 * z - 37 * z * t},
               {p.x + 7 * z + (w - 7 * z) * t, p.y - h + 21 * z - 29 * z * t},
               Shade(roof, 1.28f),
               z);
    }
}
