#include "stdafx.h"
#include "Prototype.h"
#include "RenderActor.h"
#include <cmath>

void Prototype::CreateScene()
{
    for (ActorPosition position : {ActorPosition{-3, 0}, ActorPosition{0, 3}})
    {
        m_Scene.Spawn<RenderActor>(
            0,
            "Village house",
            position,
            ActorLayer::World,
            [this](const Actor& actor, const SceneView& view)
            {
                const auto p = actor.WorldPosition();
                DrawHouse(view.Project(p, Elevation(p.x, p.y) * actor.WorldScale()),
                          false,
                          view.zoom * actor.WorldScale());
            });
    }
    m_Scene.Spawn<RenderActor>(0,
                               "Village keeper",
                               ActorPosition{2, 0},
                               ActorLayer::World,
                               [this](const Actor& actor, const SceneView& view)
                               {
                                   const auto p = actor.WorldPosition();
                                   DrawPerson(
                                       view.Project(p, Elevation(p.x, p.y) * actor.WorldScale()),
                                       {0.51f, 0.44f, 0.31f, 1},
                                       false,
                                       view.zoom * actor.WorldScale());
                               });
    m_PlayerActor =
        m_Scene
            .Spawn<RenderActor>(
                0,
                "Overworld player",
                ActorPosition{m_X, m_Y},
                ActorLayer::World,
                [this](const Actor& actor, const SceneView& view)
                {
                    const auto p = actor.WorldPosition();
                    DrawPerson(view.Project(p, Elevation(p.x, p.y) * actor.WorldScale()),
                               {0.72f, 0.62f, 0.43f, 1},
                               true,
                               view.zoom * actor.WorldScale());
                },
                [this](Actor& actor, float dt)
                {
                    UpdatePlayerActor(actor, dt);
                })
            .Id();
    m_Scene.Find(m_PlayerActor)->phase = ActorPhase::Player;
    m_Scene.Find(m_PlayerActor)->sortOrder = 30;
    for (int i = 0; i < 4; ++i)
    {
        m_Scene.Spawn<RenderActor>(
            0,
            "Mist band",
            ActorPosition{},
            ActorLayer::Atmosphere,
            [i](const Actor&, const SceneView& view)
            {
                auto& r = view.renderer;
                const float y = static_cast<float>(r.Height()) * 0.25f + i * 115;
                r.Ellipse(r.Width() * 0.5f + std::sin(view.time * 0.06f + i) * 210,
                          y,
                          r.Width() * 0.7f,
                          26,
                          {0.53f, 0.62f, 0.59f, 0.025f});
            });
    }
    m_Scene.Spawn<RenderActor>(0,
                               "Overworld HUD",
                               ActorPosition{},
                               ActorLayer::Hud,
                               [this](const Actor&, const SceneView&)
                               {
                                   DrawHud();
                               });
}

void Prototype::AddChunkActors(const Cell& cell, const Chunk& chunk)
{
    auto& root = m_Scene.Spawn<Actor>(0, "Chunk");
    const ActorPosition origin{static_cast<double>(cell.first * ChunkSize),
                               static_cast<double>(cell.second * ChunkSize)};
    root.SetLocalPosition(origin);
    m_ChunkActors.emplace(cell, root.Id());
    for (const Tile& tile : chunk.tiles)
    {
        auto& ground =
            m_Scene.Spawn<RenderActor>(root.Id(),
                                       "Overworld tile",
                                       ActorPosition{tile.x - origin.x, tile.y - origin.y},
                                       ActorLayer::Ground,
                                       [this, tile](const Actor& actor, const SceneView& view)
                                       {
                                           DrawTile(tile, view, actor);
                                       });
        if (tile.tree)
        {
            m_Scene.Spawn<RenderActor>(
                ground.Id(),
                "Tree",
                ActorPosition{},
                ActorLayer::World,
                [this, tile](const Actor& actor, const SceneView& view)
                {
                    DrawTree(view.Project(actor.WorldPosition(), tile.height * actor.WorldScale()),
                             tile.detail,
                             view.zoom * actor.WorldScale());
                });
        }
        if (tile.rock)
        {
            m_Scene.Spawn<RenderActor>(ground.Id(),
                                       "Rock",
                                       ActorPosition{},
                                       ActorLayer::World,
                                       [tile](const Actor& actor, const SceneView& view)
                                       {
                                           auto& r = view.renderer;
                                           const Point p =
                                               view.Project(actor.WorldPosition(),
                                                            tile.height * actor.WorldScale());
                                           const float z = view.zoom * actor.WorldScale();
                                           r.Quad({p.x - 13 * z, p.y},
                                                  {p.x - 5 * z, p.y - 15 * z},
                                                  {p.x + 10 * z, p.y - 12 * z},
                                                  {p.x + 16 * z, p.y + 3 * z},
                                                  {0.34f, 0.39f, 0.36f, 1});
                                           r.Triangle({p.x - 5 * z, p.y - 15 * z},
                                                      {p.x + 10 * z, p.y - 12 * z},
                                                      {p.x, p.y + 4 * z},
                                                      {0.45f, 0.48f, 0.40f, 1});
                                       });
        }
        if (tile.temple)
        {
            m_Scene.Spawn<RenderActor>(
                ground.Id(),
                "Temple",
                ActorPosition{},
                ActorLayer::World,
                [this, tile](const Actor& actor, const SceneView& view)
                {
                    DrawHouse(view.Project(actor.WorldPosition(), tile.height * actor.WorldScale()),
                              true,
                              view.zoom * actor.WorldScale());
                });
        }
        if (tile.ground == Ground::Road && Mod(tile.x + tile.y, 48) == 1 && Mod(tile.x, 5) == 0)
        {
            m_Scene.Spawn<RenderActor>(
                ground.Id(),
                "Lantern",
                ActorPosition{},
                ActorLayer::World,
                [tile](const Actor& actor, const SceneView& view)
                {
                    auto& r = view.renderer;
                    const auto position = actor.WorldPosition();
                    const Point p = view.Project(position, tile.height * actor.WorldScale());
                    const float z = view.zoom * actor.WorldScale();
                    const float pulse =
                        0.75f + 0.25f * std::sin(view.time * 2 + static_cast<float>(position.x));
                    r.Rect(p.x - 2 * z, p.y - 26 * z, 4 * z, 28 * z, {0.25f, 0.24f, 0.19f, 1});
                    r.Rect(p.x - 5 * z,
                           p.y - 29 * z,
                           10 * z,
                           9 * z,
                           {0.89f, 0.68f, 0.36f, 1, 5.0f * pulse});
                });
        }
    }
}

void Prototype::SyncScene()
{
    if (!m_PlayerActor)
    {
        CreateScene();
    }
    // No lambdas retain references into the chunk map or the growable inheritor vector.
    for (auto it = m_ChunkActors.begin(); it != m_ChunkActors.end();)
    {
        if (!m_Chunks.count(it->first))
        {
            if (auto* actor = m_Scene.Find(it->second))
            {
                actor->Destroy();
            }
            it = m_ChunkActors.erase(it);
        }
        else
        {
            ++it;
        }
    }
    for (const auto& entry : m_Chunks)
    {
        if (!m_ChunkActors.count(entry.first))
        {
            AddChunkActors(entry.first, entry.second);
        }
    }
    if (m_HeirActors.size() != m_Heirs.size())
    {
        for (const auto& heir : m_Heirs)
        {
            if (m_HeirActors.count(heir.id))
            {
                continue;
            }
            const Color color = heir.life.tone == 1   ? Color{0.38f, 0.40f, 0.58f, 1}
                                : heir.life.tone == 2 ? Color{0.56f, 0.29f, 0.22f, 1}
                                                      : Color{0.35f, 0.60f, 0.48f, 1};
            auto& actor = m_Scene.Spawn<RenderActor>(
                0,
                "Inheritor",
                ActorPosition{heir.x, heir.y},
                ActorLayer::World,
                [this, color](const Actor& actor, const SceneView& view)
                {
                    const auto position = actor.WorldPosition();
                    const Point p = view.Project(
                        position, Elevation(position.x, position.y) * actor.WorldScale());
                    const float z = view.zoom * actor.WorldScale();
                    DrawPerson(p, color, false, z);
                    const float y = p.y - 53 * z;
                    view.renderer.Quad({p.x, y - 4 * z},
                                       {p.x + 3 * z, y},
                                       {p.x, y + 4 * z},
                                       {p.x - 3 * z, y},
                                       {0.57f, 0.85f, 0.77f, 1});
                });
            actor.sortOrder = 20;
            m_HeirActors.emplace(heir.id, actor.Id());
        }
    }
    m_Scene.CollectGarbage();
}

void Prototype::UpdatePlayerActor(Actor& actor, float dt)
{
    const auto position = actor.WorldPosition();
    double x = position.x;
    double y = position.y;
    if (!m_Dialogue)
    {
        const float sx = (m_Keys['d'] ? 1.0f : 0) - (m_Keys['a'] ? 1.0f : 0);
        const float sy = (m_Keys['s'] ? 1.0f : 0) - (m_Keys['w'] ? 1.0f : 0);
        double dx = sx + sy;
        double dy = sy - sx;
        const double length = std::hypot(dx, dy);
        if (length > 0)
        {
            const bool running = m_Keys[' '];
            const double speed = running ? 5.0 : 2.8;
            dx = dx / length * speed * dt;
            dy = dy / length * speed * dt;
            const double beforeX = x;
            const double beforeY = y;
            if (Walkable(x + dx, y))
            {
                x += dx;
            }
            if (Walkable(x, y + dy))
            {
                y += dy;
            }
            const double moved = std::hypot(x - beforeX, y - beforeY);
            m_Life.distance += moved;
            if (running)
            {
                m_Life.running += moved;
            }
        }
    }
    actor.SetWorldPosition({x, y});
    m_X = x;
    m_Y = y;
}
