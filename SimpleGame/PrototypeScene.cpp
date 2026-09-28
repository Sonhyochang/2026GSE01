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
    const std::pair<ActorPosition, const char*> landmarks[] = {
        {LivingWorld::Village, "솔내마을 · 시장"},
        {LivingWorld::Forest, "솔그늘 숲 · 사냥 / 채집"},
        {LivingWorld::HuntingGround, "북녘 사냥터"},
        {LivingWorld::Battlefield, "폐전장 · 원혼"},
        {LivingWorld::Temple, "월명사 · M 수행"}};
    for (const auto& landmark : landmarks)
    {
        const std::string label = landmark.second;
        m_Scene.Spawn<RenderActor>(0,
                                   label,
                                   landmark.first,
                                   ActorLayer::Overlay,
                                   [label](const Actor& actor, const SceneView& view)
                                   {
                                       if (!view.Visible(actor.WorldPosition(), 20))
                                       {
                                           return;
                                       }
                                       const auto p = view.Project(actor.WorldPosition(), 65);
                                       view.renderer.Text(
                                           p.x - 65, p.y, label, {0.82f, 0.75f, 0.52f, 0.8f});
                                   });
    }
    m_Scene.Spawn<RenderActor>(
        0,
        "Market stall",
        ActorPosition{3, -3},
        ActorLayer::World,
        [this](const Actor& actor, const SceneView& view)
        {
            auto& r = view.renderer;
            const auto p = view.Project(actor.WorldPosition(), Elevation(3, -3));
            const float z = view.zoom;
            r.Rect(p.x - 25 * z, p.y - 30 * z, 3 * z, 32 * z, {0.3f, 0.22f, 0.13f, 1});
            r.Rect(p.x + 22 * z, p.y - 30 * z, 3 * z, 32 * z, {0.3f, 0.22f, 0.13f, 1});
            r.Quad({p.x - 31 * z, p.y - 31 * z},
                   {p.x + 25 * z, p.y - 35 * z},
                   {p.x + 32 * z, p.y - 23 * z},
                   {p.x - 29 * z, p.y - 19 * z},
                   {0.55f, 0.32f, 0.19f, 1});
            r.Rect(p.x - 24 * z, p.y - 9 * z, 49 * z, 10 * z, {0.34f, 0.25f, 0.13f, 1});
            for (int i = 0; i < 4; ++i)
            {
                r.Ellipse(
                    p.x - 17 * z + i * 11 * z, p.y - 12 * z, 5 * z, 4 * z, {0.7f, 0.6f, 0.34f, 1});
            }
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
            const ActorId id = m_LivingWorld.AddHeir(heir.id,
                                                     {heir.x, heir.y},
                                                     heir.life.tone,
                                                     heir.life.shrines,
                                                     heir.life.talks,
                                                     heir.life.running > heir.life.distance * 0.5 &&
                                                         heir.life.distance > 3);
            m_HeirActors.emplace(heir.id, id);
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
