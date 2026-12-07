#include "stdafx.h"
#include "FrameProfiler.h"
#include "LevelOne.h"
#include "LevelOneHud.h"
#include "SceneView.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <stdexcept>

LevelOne::LevelOne(Renderer& renderer, const float& fireArrowCooldown)
    : m_Renderer(renderer),
      m_FireArrowCooldown(fireArrowCooldown)
{
}

LevelOne::~LevelOne()
{
    m_Scene.Clear();
}

LevelOne::State LevelOne::GetState() const
{
    return m_State;
}

bool LevelOne::Active() const
{
    return m_State != State::Dormant;
}

SceneGraph& LevelOne::Scene()
{
    return m_Scene;
}

const SceneGraph& LevelOne::Scene() const
{
    return m_Scene;
}

NavigationMap& LevelOne::Navigation()
{
    return m_Map;
}

ActorId LevelOne::DynamicRoot() const
{
    return m_DynamicRoot;
}

bool LevelOne::CombatActive() const
{
    return m_State == State::Farming || m_State == State::Boss;
}

bool LevelOne::HasFailed() const
{
    return m_State == State::Defeated;
}

void LevelOne::Fail()
{
    m_State = State::Defeated;
}

PlayerActor& LevelOne::Player()
{
    auto* player = dynamic_cast<PlayerActor*>(m_Scene.Find(m_PlayerId));
    if (!player)
    {
        throw std::logic_error("Player is unavailable outside an active expedition");
    }
    return *player;
}

const PlayerActor& LevelOne::Player() const
{
    const auto* player = dynamic_cast<const PlayerActor*>(m_Scene.Find(m_PlayerId));
    if (!player)
    {
        throw std::logic_error("Player is unavailable outside an active expedition");
    }
    return *player;
}

double LevelOne::DistanceTravelled() const
{
    return Active() ? Player().stats.distance : m_LastDistance;
}

double LevelOne::RunningDistance() const
{
    return Active() ? Player().stats.running : m_LastRunning;
}

void LevelOne::Start()
{
    m_Scene.Clear();
    m_Seed = static_cast<std::uint32_t>(
        std::chrono::high_resolution_clock::now().time_since_epoch().count());
    m_Random.seed(m_Seed);
    m_Camera = {};
    m_Time = 0;
    m_Zoom = 1;
    m_SpawnTimer = 3;
    m_BossKilled = false;
    m_LastDistance = 0;
    m_LastRunning = 0;
    m_Map.Generate(m_Random);
    BuildScene();
    m_State = State::Farming;
    Message("첫 파밍: 적에게 다가가면 자동 발사합니다. 사거리 원을 유지하며 움직이세요.");
}

void LevelOne::BuildScene()
{
    const ActorId terrain = m_Scene.Spawn<Actor>(0, "Terrain").Id();
    const ActorId scenery = m_Scene.Spawn<Actor>(0, "Scenery").Id();
    m_DynamicRoot = m_Scene.Spawn<Actor>(0, "Gameplay").Id();
    for (int i = 0; i < NavigationMap::Side * NavigationMap::Side; ++i)
    {
        const ActorPosition position = NavigationMap::CellPosition(i);
        const auto tile = m_Map.Tiles()[i];
        m_Scene.Spawn<TileActor>(terrain, position, tile);
        if (tile.terrain == NavigationMap::Terrain::Tree ||
            tile.terrain == NavigationMap::Terrain::Rock)
        {
            m_Scene.Spawn<PropActor>(scenery,
                                     position,
                                     tile.terrain == NavigationMap::Terrain::Tree
                                         ? PropActor::Kind::Tree
                                         : PropActor::Kind::Rock);
        }
    }
    const ActorId camp = m_Scene.Spawn<Actor>(scenery, "Camp").Id();
    m_Scene.Spawn<PropActor>(camp, ActorPosition{-2, 2}, PropActor::Kind::Campfire);
    m_Scene.Spawn<RingActor>(camp, *this, RingActor::Kind::Camp);
    auto& arena = m_Scene.Spawn<Actor>(scenery, "Boss arena");
    arena.SetLocalPosition(m_Map.BossPosition());
    m_AltarId = m_Scene.Spawn<PropActor>(arena.Id(), ActorPosition{}, PropActor::Kind::Altar).Id();
    m_ArenaRingId = m_Scene.Spawn<RingActor>(arena.Id(), *this, RingActor::Kind::Arena).Id();
    m_PlayerId = m_Scene.Spawn<PlayerActor>(m_DynamicRoot, *this).Id();
    m_Scene.Spawn<WeaponActor>(m_PlayerId, *this);
    auto& range = m_Scene.Spawn<RingActor>(m_PlayerId, *this, RingActor::Kind::PlayerRange);
    m_RangeId = range.Id();
    range.showRange = m_RangeVisible;
    m_Scene.Spawn<LevelOneHud>(0, *this);
}

void LevelOne::Stop()
{
    if (Active())
    {
        m_LastDistance = Player().stats.distance;
        m_LastRunning = Player().stats.running;
    }
    m_State = State::Dormant;
    m_Scene.Clear();
    m_PlayerId = 0;
}

void LevelOne::Message(const std::string& text)
{
    m_Message = text;
    m_MessageTimer = 6;
}

void LevelOne::AddText(ActorPosition position, const std::string& text, Color color)
{
    if (m_Scene.Actors<FloatingTextActor>().size() < 48)
    {
        m_Scene.Spawn<FloatingTextActor>(m_DynamicRoot, position, text, color);
    }
}

void LevelOne::SpawnEnemy()
{
    const auto enemies = m_Scene.Actors<EnemyActor>();
    if (enemies.size() >= MaxEnemies || m_Scene.Actors<DropActor>().size() >= MaxDrops - 4)
    {
        return;
    }
    std::vector<ActorPosition> candidates;
    for (ActorPosition cell : m_Map.SpawnCells())
    {
        const float distance = ActorDistance(cell, Player().WorldPosition());
        if (distance >= 7 && distance <= 11 && ActorDistance(cell, {0, 0}) > 4 &&
            ActorDistance(cell, m_Map.BossPosition()) > 2 && m_Map.Walkable(cell, 0.28f))
        {
            bool occupied = false;
            for (const auto* enemy : enemies)
            {
                occupied = occupied || ActorDistance(cell, enemy->WorldPosition()) < 1;
            }
            if (!occupied)
            {
                candidates.push_back(cell);
            }
        }
    }
    if (!candidates.empty())
    {
        const ActorPosition position = candidates[m_Random() % candidates.size()];
        const int variant = static_cast<int>(m_Random() % 3);
        m_Scene.Spawn<EnemyActor>(m_DynamicRoot, *this, position, variant);
    }
}

void LevelOne::WakeBoss()
{
    m_Scene.Spawn<EnemyActor>(m_DynamicRoot, *this, m_Map.BossPosition(), 0, true);
    if (auto* altar = m_Scene.Find(m_AltarId))
    {
        altar->SetVisible(false);
    }
    if (auto* ring = dynamic_cast<RingActor*>(m_Scene.Find(m_ArenaRingId)))
    {
        ring->awakened = true;
    }
    m_State = State::Boss;
    Message("폐허의 수문장이 깨어났습니다. 지도에 표시된 붉은 제단으로 향하세요.");
}

void LevelOne::EnemyDefeated(EnemyActor& enemy)
{
    if (!enemy.IsAlive() || enemy.health > 0)
    {
        return;
    }
    enemy.Destroy();
    if (enemy.boss)
    {
        m_BossKilled = true;
        Player().GainXp(100);
        Player().Collect(DropKind::Upgrade);
        return;
    }
    ++Player().stats.kills;
    Player().GainXp(8);
    const unsigned roll = m_Random() % 100;
    DropKind kind = roll < 22   ? DropKind::Upgrade
                    : roll < 45 ? DropKind::Heal
                    : roll < 85 ? DropKind::Soul
                                : DropKind::Magnet;
    if (Player().stats.kills <= 4)
    {
        kind = static_cast<DropKind>(Player().stats.kills - 1);
    }
    if (m_Scene.Actors<DropActor>().size() < MaxDrops)
    {
        m_Scene.Spawn<DropActor>(m_DynamicRoot, *this, enemy.WorldPosition(), kind);
    }
}

void LevelOne::ResolveCombat()
{
    for (auto* enemy : m_Scene.Actors<EnemyActor>())
    {
        if (enemy->health <= 0)
        {
            EnemyDefeated(*enemy);
        }
    }
    if (m_BossKilled && !HasFailed())
    {
        m_State = State::Cleared;
        for (auto* enemy : m_Scene.Actors<EnemyActor>())
        {
            enemy->Destroy();
        }
        for (auto* shot : m_Scene.Actors<ProjectileActor>())
        {
            shot->Destroy();
        }
        for (auto* warning : m_Scene.Actors<WarningActor>())
        {
            warning->Destroy();
        }
        Player().stats.health = Player().stats.MaxHealth();
        Player().stats.magnetTimer = 20;
        Player().target = 0;
        Player().bow = {};
        Message("레벨 1 클리어! 수문장을 쓰러뜨렸습니다. 남은 보상을 줍고 T로 마을에 돌아가세요.");
    }
    else if (m_State == State::Farming && Player().stats.kills >= BossRequirement)
    {
        WakeBoss();
    }
}

void LevelOne::Update(float dt, const std::array<bool, 256>& keys)
{
    if (!Active() || m_State == State::Leaving || HasFailed())
    {
        return;
    }
    dt = std::clamp(dt, 0.0f, 0.05f);
    m_Time += dt;
    m_MessageTimer = std::max(0.0f, m_MessageTimer - dt);
    m_Scene.Update(ActorPhase::Effect, dt);
    Player().SetInput(keys);
    m_Scene.Update(ActorPhase::Player, dt);
    const ActorPosition player = Player().WorldPosition();
    const float blend = 1 - std::exp(-8 * dt);
    m_Camera.x += (player.x - m_Camera.x) * blend;
    m_Camera.y += (player.y - m_Camera.y) * blend;
    if (CombatActive())
    {
        m_SpawnTimer -= dt;
        if (m_SpawnTimer <= 0)
        {
            SpawnEnemy();
            m_SpawnTimer =
                m_State == State::Boss ? 3.6f : std::max(1.3f, 2.8f - Player().stats.kills * 0.07f);
        }
        m_Map.UpdateFlow(player, dt);
        m_Scene.Update(ActorPhase::Enemy, dt);
        if (!HasFailed())
        {
            m_Scene.Update(ActorPhase::Hazard, dt);
        }
        if (!HasFailed())
        {
            m_Scene.Update(ActorPhase::Weapon, dt);
            m_Scene.Update(ActorPhase::Projectile, dt);
            ResolveCombat();
        }
    }
    if (!HasFailed())
    {
        m_Scene.Update(ActorPhase::Pickup, dt);
    }
    m_Scene.CollectGarbage();
}

void LevelOne::Key(unsigned char key)
{
    if (!Active())
    {
        return;
    }
    if (key == 'c')
    {
        m_MapVisible = !m_MapVisible;
    }
    if (key == 'g')
    {
        m_RangeVisible = !m_RangeVisible;
        if (auto* ring = dynamic_cast<RingActor*>(m_Scene.Find(m_RangeId)))
        {
            ring->showRange = m_RangeVisible;
        }
    }
    if (key == 't')
    {
        if (m_State == State::Cleared || ActorDistance(Player().WorldPosition(), {0, 0}) <= 2)
        {
            m_State = State::Leaving;
        }
        else
        {
            Message("중앙 야영지에서 T로 귀환할 수 있습니다. 클리어 후에는 어디서나 가능합니다.");
        }
    }
    if (key == 'p')
    {
        Message(
            "이번 파밍 원정은 재실행 시 초기화됩니다. 기존 마을과 전승 기록은 별도로 보존됩니다.");
    }
}

void LevelOne::Zoom(int direction)
{
    m_Zoom = std::clamp(m_Zoom + direction * 0.1f, 0.8f, 1.6f);
}

void LevelOne::Draw()
{
    if (!Active())
    {
        return;
    }
    const SceneView view{m_Renderer, m_Camera, m_Zoom, m_Time, m_MapVisible};
    FrameProfiler::SetScene(2, m_Seed, m_Zoom, m_Camera.x, m_Camera.y);
    m_Renderer.Begin();
    m_Scene.Draw(view, ActorLayer::Ground, ActorLayer::Atmosphere);
    m_Renderer.FinishWorld();
    m_Scene.Draw(view, ActorLayer::Overlay, ActorLayer::Hud);
    m_Renderer.Flush();
}
