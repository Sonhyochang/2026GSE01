#include "stdafx.h"
#include "GameplayActors.h"
#include "GameplayWorld.h"
#include "SceneView.h"
#include "GamePalette.h"
#include <algorithm>
#include <cmath>

using namespace GamePalette;

TileActor::TileActor(ActorPosition position, NavigationMap::Tile tile)
    : Actor("Terrain tile"),
      m_Tile(tile)
{
    SetLocalPosition(position);
    layer = ActorLayer::Ground;
}

PropActor::PropActor(ActorPosition position, Kind kind)
    : Actor("Scenery"),
      m_Kind(kind)
{
    SetLocalPosition(position);
    sortOrder = kind == Kind::Campfire ? 40 : kind == Kind::Altar ? 50 : 0;
}

void PropActor::Draw(const SceneView& view) const
{
    if (!view.Visible(WorldPosition()))
    {
        return;
    }
    auto& r = view.renderer;
    const Point p = view.Project(WorldPosition());
    const float z = view.zoom * WorldScale();
    switch (m_Kind)
    {
        case Kind::Tree:
            r.Rect(p.x - 3 * z, p.y - 36 * z, 6 * z, 37 * z, {0.22f, 0.20f, 0.14f, 1});
            r.Triangle({p.x - 23 * z, p.y - 15 * z},
                       {p.x, p.y - 69 * z},
                       {p.x + 23 * z, p.y - 15 * z},
                       {0.12f, 0.24f, 0.19f, 1});
            r.Triangle({p.x, p.y - 69 * z},
                       {p.x + 23 * z, p.y - 15 * z},
                       {p.x + 2 * z, p.y - 15 * z},
                       {0.18f, 0.31f, 0.23f, 1});
            break;
        case Kind::Rock:
            r.Quad({p.x - 18 * z, p.y},
                   {p.x - 7 * z, p.y - 19 * z},
                   {p.x + 13 * z, p.y - 16 * z},
                   {p.x + 20 * z, p.y + 3 * z},
                   {0.32f, 0.37f, 0.35f, 1});
            break;
        case Kind::Campfire:
            r.Line(
                {p.x - 12 * z, p.y}, {p.x + 12 * z, p.y + 6 * z}, {0.36f, 0.25f, 0.16f, 1}, 5 * z);
            r.Line(
                {p.x + 12 * z, p.y}, {p.x - 12 * z, p.y + 6 * z}, {0.28f, 0.20f, 0.14f, 1}, 5 * z);
            r.Triangle({p.x - 8 * z, p.y},
                       {p.x + std::sin(view.time * 4) * 3 * z, p.y - 24 * z},
                       {p.x + 8 * z, p.y},
                       {1, 0.54f, 0.17f, 1, 4.5f});
            break;
        case Kind::Altar:
            r.Rect(p.x - 18 * z, p.y - 48 * z, 36 * z, 48 * z, {0.34f, 0.35f, 0.32f, 1});
            r.Rect(p.x - 11 * z, p.y - 67 * z, 22 * z, 20 * z, {0.42f, 0.43f, 0.38f, 1});
            break;
    }
}

RingActor::RingActor(GameplayWorld& world, Kind kind)
    : Actor("Ground indicator"),
      m_World(world),
      m_Kind(kind)
{
    layer = ActorLayer::GroundEffect;
}

void RingActor::Draw(const SceneView& view) const
{
    if (m_Kind == Kind::Camp)
    {
        view.Ring(WorldPosition(), 2 * WorldScale(), {0.48f, 0.79f, 0.63f, 0.6f}, 2);
    }
    else if (m_Kind == Kind::Arena)
    {
        view.Ring(WorldPosition(), 3.5f * WorldScale(), awakened ? HealthColor : Muted, 2);
    }
    else
    {
        const auto& stats = m_World.Player().stats;
        if (showRange && m_World.CombatActive())
        {
            view.Ring(
                WorldPosition(), stats.AttackRange() * WorldScale(), {0.84f, 0.74f, 0.46f, 0.34f});
        }
        if (stats.magnetTimer > 0)
        {
            view.Ring(
                WorldPosition(), stats.PickupRange() * WorldScale(), {0.68f, 0.38f, 0.92f, 0.45f});
        }
    }
}

void TileActor::Draw(const SceneView& view) const
{

    const auto& tile = m_Tile;
    using Terrain = NavigationMap::Terrain;
    const int x = static_cast<int>(WorldPosition().x);
    const int y = static_cast<int>(WorldPosition().y);
    const Point p = view.Project(WorldPosition());
    if (p.x < -100 || p.x > view.renderer.Width() + 100 || p.y < -40 ||
        p.y > view.renderer.Height() + 100)
    {
        return;
    }
    auto& r = view.renderer;
    const float w = 32 * (view.zoom * WorldScale());
    const float h = 16 * (view.zoom * WorldScale());
    const float shade = 0.9f + (tile.variation % 12) * 0.012f;
    Color color{0.23f * shade, 0.31f * shade, 0.25f * shade, 1};
    if (tile.terrain == Terrain::Path)
    {
        color = {0.38f * shade, 0.37f * shade, 0.29f * shade, 1};
    }
    else if (tile.terrain == Terrain::Water)
    {
        color = {0.10f, 0.23f * shade, 0.28f * shade, 1};
    }
    r.Quad({p.x, p.y - h}, {p.x + w, p.y}, {p.x, p.y + h}, {p.x - w, p.y}, color);
    r.Line({p.x, p.y - h}, {p.x + w, p.y}, {color.r * 1.14f, color.g * 1.14f, color.b * 1.14f, 1});
    if (tile.terrain == Terrain::Water)
    {
        const float wave =
            std::sin(view.time + tile.variation % 17) * 3 * (view.zoom * WorldScale());
        r.Line({p.x - 9 * (view.zoom * WorldScale()), p.y + wave},
               {p.x + 10 * (view.zoom * WorldScale()), p.y + wave},
               {0.34f, 0.51f, 0.55f, 0.6f});
    }
    if (view.grid && (x % 8 == 0 || y % 8 == 0))
    {
        r.Line({p.x - w, p.y}, {p.x, p.y + h}, {0.40f, 0.62f, 0.57f, 0.23f});
    }
}
