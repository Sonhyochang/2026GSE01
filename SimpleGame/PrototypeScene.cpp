#include "stdafx.h"
#include "Prototype.h"
#include "RenderActor.h"
#include "TempleArchitecture.h"
#include "FrameProfiler.h"
#include <cmath>

void Prototype::CreateScene()
{
    std::vector<std::pair<ActorPosition, std::string>> landmarks = {
        {LivingWorld::Forest, "솔그늘 숲 · 사냥 / 채집"},
        {LivingWorld::HuntingGround, "북녘 사냥터"},
        {LivingWorld::Battlefield, "폐전장 · 원혼"},
        {LivingWorld::Temple, "수행 마당 · M 수행"}};
    for (const auto& village : LivingWorld::Villages())
    {
        landmarks.emplace_back(village.center, std::string(village.name) + " · 시장 / 역참");
        landmarks.emplace_back(LivingWorld::FarmFor(village.id),
                               std::string(village.name) + " 농경지");
        landmarks.emplace_back(LivingWorld::BoardFor(village), "의뢰 게시판");
        landmarks.emplace_back(LivingWorld::MarketFor(village.id), "장터 상점");
        if (std::string(village.id) != "solnae")
        {
            landmarks.emplace_back(LivingWorld::MeditationFor(village.id), "수행 마당");
        }
    }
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
    for (const auto& village : LivingWorld::Villages())
    {
        m_Scene.Spawn<RenderActor>(0,
                                   "Bandit shelters",
                                   village.banditCamp,
                                   ActorLayer::World,
                                   [this](const Actor& actor, const SceneView& view)
                                   {
                                       const auto camp = actor.WorldPosition();
                                       for (double x : {-2.3, 2.4})
                                       {
                                           const double y = camp.y - 3.0;
                                           const auto p = view.Project({camp.x + x, y},
                                                                       Elevation(camp.x + x, y));
                                           const float z = view.zoom;
                                           auto& r = view.renderer;
                                           r.Triangle({p.x, p.y - 34 * z},
                                                      {p.x - 22 * z, p.y + 4 * z},
                                                      {p.x + 16 * z, p.y + 12 * z},
                                                      {0.41f, 0.28f, 0.19f, 1});
                                           r.Quad({p.x, p.y - 34 * z},
                                                  {p.x + 26 * z, p.y - 41 * z},
                                                  {p.x + 42 * z, p.y + 5 * z},
                                                  {p.x + 16 * z, p.y + 12 * z},
                                                  {0.58f, 0.41f, 0.25f, 1});
                                       }
                                   });
        m_Scene.Spawn<RenderActor>(
            0,
            "Market stall",
            ActorPosition{village.center.x + 4.5, village.center.y - 0.5},
            ActorLayer::World,
            [this](const Actor& actor, const SceneView& view)
            {
                const auto asset = view.renderer.Assets().Slot("building", 5);
                if (!asset.empty() &&
                    view.Model(asset,
                               actor.WorldPosition(),
                               Elevation(actor.WorldPosition().x, actor.WorldPosition().y),
                               0.48f * actor.WorldScale()))
                {
                    return;
                }
                auto& r = view.renderer;
                const auto p =
                    view.Project(actor.WorldPosition(),
                                 Elevation(actor.WorldPosition().x, actor.WorldPosition().y));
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
                    r.Ellipse(p.x - 17 * z + i * 11 * z,
                              p.y - 12 * z,
                              5 * z,
                              4 * z,
                              {0.7f, 0.6f, 0.34f, 1});
                }
            });
    }
    m_Scene.Spawn<RenderActor>(0,
                               "NPC name labels",
                               ActorPosition{},
                               ActorLayer::Overlay,
                               [this](const Actor&, const SceneView& view)
                               {
                                   m_LivingWorld.DrawLabels(view);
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
                    const auto& bow = m_LivingWorld.PlayerBow();
                    const float yaw = bow.Active() ? bow.yaw : m_PlayerYaw;
                    const float scale = BowMotion::ModelScale * actor.WorldScale();
                    BowHands hands;
                    if (!view.renderer.Appearance("__player__",
                                                  "",
                                                  view.ModelAt(p, Elevation(p.x, p.y), scale, yaw),
                                                  m_PlayerClip,
                                                  m_PlayerAnimationTime,
                                                  {1, 1, 1, 1},
                                                  &bow,
                                                  &hands))
                    {
                        DrawPerson(view.Project(p, Elevation(p.x, p.y) * actor.WorldScale()),
                                   {0.72f, 0.62f, 0.43f, 1},
                                   true,
                                   view.zoom * actor.WorldScale());
                    }
                    DrawHeldBow(view, p, Elevation(p.x, p.y), scale, yaw, bow, hands);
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
                    const auto asset =
                        view.renderer.Assets().Slot("tree", static_cast<int>(tile.detail % 4) + 1);
                    if (!asset.empty() &&
                        view.Model(
                            asset, actor.WorldPosition(), tile.height, 0.6f * actor.WorldScale()))
                    {
                        return;
                    }
                    DrawTree(view.Project(actor.WorldPosition(), tile.height * actor.WorldScale()),
                             tile.detail,
                             view.zoom * actor.WorldScale());
                });
        }
        if (tile.rock)
        {
            m_Scene.Spawn<RenderActor>(
                ground.Id(),
                "Rock",
                ActorPosition{},
                ActorLayer::World,
                [tile](const Actor& actor, const SceneView& view)
                {
                    const auto asset =
                        view.renderer.Assets().Slot("rock", static_cast<int>(tile.detail % 3) + 1);
                    if (!asset.empty() &&
                        view.Model(
                            asset, actor.WorldPosition(), tile.height, 0.5f * actor.WorldScale()))
                    {
                        return;
                    }
                    auto& r = view.renderer;
                    const Point p =
                        view.Project(actor.WorldPosition(), tile.height * actor.WorldScale());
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
            const auto design = TempleArchitecture::ForSite(tile.x, tile.y);
            const int courtyardSide =
                TempleArchitecture::CourtyardRadiusForSite(tile.x, tile.y) * 2 + 1;
            FrameProfiler::Event(
                "temple_loaded x=" + std::to_string(tile.x) + " y=" + std::to_string(tile.y) +
                " name=" + design.name +
                " style=" + std::to_string(static_cast<int>(design.style)) + " actors=" +
                std::to_string(design.partCount +
                               (design.style == TempleArchitecture::Style::Coastal ? 3 : 2)) +
                " courtyard=" + std::to_string(courtyardSide) + "x" +
                std::to_string(courtyardSide) + " buddha=" +
                ((design.style == TempleArchitecture::Style::GrandHall ||
                  design.style == TempleArchitecture::Style::Coastal)
                     ? "1"
                     : "0") +
                " renderer=" +
                (design.style == TempleArchitecture::Style::Coastal ? "glb" : "cached_primitives"));
            if (design.style == TempleArchitecture::Style::Coastal)
            {
                auto& terrace = m_Scene.Spawn<RenderActor>(
                    ground.Id(),
                    "해암사 바위 기단",
                    ActorPosition{},
                    ActorLayer::GroundEffect,
                    [height = tile.height](const Actor& actor, const SceneView& view)
                    {
                        view.Model("Coastal_RockTerrace",
                                   actor.WorldPosition(),
                                   height,
                                   actor.WorldScale());
                    });
                terrace.visibilityMargin = 550;
            }
            auto& hall = m_Scene.Spawn<RenderActor>(
                ground.Id(),
                design.name,
                design.hallOffset,
                ActorLayer::World,
                [design, height = tile.height](const Actor& actor, const SceneView& view)
                {
                    if (design.style == TempleArchitecture::Style::Coastal &&
                        view.Model(
                            "Coastal_MainHall", actor.WorldPosition(), height, actor.WorldScale()))
                    {
                        return;
                    }
                    TempleArchitecture::DrawMain(
                        view.renderer,
                        view.Project(actor.WorldPosition(), height * actor.WorldScale()),
                        design,
                        view.zoom * actor.WorldScale());
                });
            hall.visibilityMargin = design.style == TempleArchitecture::Style::Coastal ? 450 : 350;

            // Separate actors preserve depth ordering against travellers and NPCs in the yard.
            for (unsigned i = 0; i < design.partCount; ++i)
            {
                const auto& part = design.parts[i];
                const bool buddha = part.feature == TempleArchitecture::Feature::Buddha;
                auto& ornament = m_Scene.Spawn<RenderActor>(
                    ground.Id(),
                    buddha ? (design.style == TempleArchitecture::Style::Coastal ? "해암사 관음상"
                                                                                 : "월명사 대불")
                           : "Temple ornament",
                    part.offset,
                    part.feature == TempleArchitecture::Feature::Bridge ? ActorLayer::GroundEffect
                                                                        : ActorLayer::World,
                    [design, feature = part.feature, height = tile.height](const Actor& actor,
                                                                           const SceneView& view)
                    {
                        if (design.style == TempleArchitecture::Style::Coastal)
                        {
                            const char* model =
                                feature == TempleArchitecture::Feature::SideHall
                                    ? "Coastal_SideHall"
                                : feature == TempleArchitecture::Feature::StonePagoda
                                    ? "Coastal_StonePagoda"
                                : feature == TempleArchitecture::Feature::Buddha
                                    ? "Coastal_StandingBuddha"
                                    : "Coastal_ThreeArchBridge";
                            if (view.Model(
                                    model, actor.WorldPosition(), height, actor.WorldScale()))
                            {
                                return;
                            }
                        }
                        TempleArchitecture::DrawPart(
                            view.renderer,
                            view.Project(actor.WorldPosition(), height * actor.WorldScale()),
                            feature,
                            design,
                            view.zoom * actor.WorldScale());
                    });
                ornament.visibilityMargin = buddha ? 320.0f
                                            : design.style == TempleArchitecture::Style::Coastal
                                                ? 280.0f
                                                : 180.0f;
            }

            const std::string label = std::string(design.name) + " · " + design.character;
            m_Scene.Spawn<RenderActor>(
                ground.Id(),
                "Temple name",
                ActorPosition{},
                ActorLayer::Overlay,
                [this, design, label](const Actor& actor, const SceneView& view)
                {
                    if (view.Visible(actor.WorldPosition(), 350 * actor.WorldScale()))
                    {
                        const float height =
                            design.style == TempleArchitecture::Style::Coastal     ? 220.0f
                            : design.style == TempleArchitecture::Style::Tower     ? 310.0f
                            : design.style == TempleArchitecture::Style::GrandHall ? 280.0f
                                                                                   : 225.0f;
                        const auto p =
                            view.Project(actor.WorldPosition(), height * actor.WorldScale());
                        view.renderer.Text(p.x - 95, p.y, label, {0.85f, 0.78f, 0.57f, 0.9f});
                    }
                    const auto site = actor.WorldPosition();
                    const auto door = TempleArchitecture::Entrance(design);
                    const ActorPosition entry{site.x + door.x, site.y + door.y};
                    if (ActorDistance({m_X, m_Y}, entry) <= 6 && view.Visible(entry, 80))
                    {
                        const float height = Elevation(entry.x, entry.y);
                        const Point floor = view.Project(entry, height + 1);
                        const Point title = view.Project(entry, height + 23);
                        const bool atTempleEntrance =
                            TempleArchitecture::AtEntrance(design, {m_X - site.x, m_Y - site.y});
                        const Color gold{0.93f, 0.77f, 0.42f, atTempleEntrance ? 1.0f : 0.75f};
                        view.renderer.Ring(
                            floor.x, floor.y, 16 * view.zoom, 8 * view.zoom, gold, 2 * view.zoom);
                        view.renderer.Text(title.x - 31,
                                           title.y,
                                           atTempleEntrance ? "E 법당 입장" : "법당 입구",
                                           gold);
                    }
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
    if (m_HeirActors.size() != m_Heirs.size() && m_Time >= m_HeirRetryAt)
    {
        m_HeirRetryAt = m_Time + 5;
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
            if (id)
            {
                m_HeirActors.emplace(heir.id, id);
            }
        }
    }
    m_Scene.CollectGarbage();
}

void Prototype::UpdatePlayerActor(Actor& actor, float dt)
{
    const auto position = actor.WorldPosition();
    double x = position.x;
    double y = position.y;
    if (!m_Dialogue && !m_LivingWorld.VillageMenuOpen())
    {
        const float sx = (m_Keys['d'] ? 1.0f : 0) - (m_Keys['a'] ? 1.0f : 0);
        const float sy = (m_Keys['s'] ? 1.0f : 0) - (m_Keys['w'] ? 1.0f : 0);
        double dx = sx + sy;
        double dy = sy - sx;
        const double length = std::hypot(dx, dy);
        if (length > 0)
        {
            const bool running = m_Keys[' '];
            const double speed =
                running ? LivingWorld::PlayerRunSpeed : LivingWorld::PlayerWalkSpeed;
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
    const bool moving = std::hypot(x - position.x, y - position.y) > 0.000001;
    const std::string clip = moving ? (m_Keys[' '] ? "run" : "walk") : "idle";
    if (moving)
    {
        m_PlayerYaw =
            std::atan2(static_cast<float>(x - position.x), static_cast<float>(y - position.y));
    }
    if (m_PlayerClip != clip)
    {
        m_PlayerClip = clip;
        m_PlayerAnimationTime = 0;
    }
    else
    {
        m_PlayerAnimationTime += dt;
    }
    if (!moving && m_LivingWorld.PlayerBow().Active())
    {
        m_PlayerYaw = m_LivingWorld.PlayerBow().yaw;
    }
    m_LivingWorld.SetTravelFacing(m_PlayerYaw);
    actor.SetWorldPosition({x, y});
    m_X = x;
    m_Y = y;
}
