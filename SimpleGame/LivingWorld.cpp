#include "stdafx.h"
#include "LivingWorld.h"
#include "FrameProfiler.h"
#include <algorithm>
#include <cmath>
#include <queue>
#include <limits>
#include <sstream>

namespace
{
    using W = NpcWeight;
    constexpr int Side = LivingWorld::NavRadius * 2 + 1;

    int Cell(ActorPosition p)
    {
        const int x = static_cast<int>(std::round(p.x)), y = static_cast<int>(std::round(p.y));
        if (std::abs(x) > LivingWorld::NavRadius || std::abs(y) > LivingWorld::NavRadius)
        {
            return -1;
        }
        return (y + LivingWorld::NavRadius) * Side + x + LivingWorld::NavRadius;
    }

    ActorPosition PointAt(int cell)
    {
        return {double(cell % Side - LivingWorld::NavRadius),
                double(cell / Side - LivingWorld::NavRadius)};
    }

    std::array<float, 15> Weights(NpcJob job)
    {
        switch (job)
        {
            case NpcJob::Hunter:
                return {80, 60, 45, 15, 55, 95, 70, 20, 20, 40, 35, 45, 45, 40, 15};
            case NpcJob::Raider:
                return {65, 90, 85, 100, 20, 30, 60, 5, 5, 30, 25, 95, 5, 15, 100};
            case NpcJob::Merchant:
                return {90, 100, 10, 5, 100, 5, 40, 15, 25, 35, 75, 85, 40, 90, 10};
            case NpcJob::Monk:
                return {55, 5, 10, 0, 15, 5, 35, 100, 100, 60, 25, 0, 100, 55, 0};
            case NpcJob::Courier:
                return {85, 45, 5, 0, 45, 5, 95, 10, 10, 70, 90, 0, 70, 95, 0};
            case NpcJob::Guard:
                return {65, 25, 70, 0, 15, 10, 30, 15, 30, 100, 20, 10, 35, 30, 0};
            default:
                return {75, 60, 30, 15, 50, 35, 45, 35, 35, 45, 40, 55, 45, 50, 15};
        }
    }
} // namespace

void NpcState::ChangeWeight(NpcWeight weight, float delta)
{
    auto& value = weights[static_cast<int>(weight)];
    value = std::clamp(value + delta, 0.0f, 100.0f);
}

WorldNpcActor::WorldNpcActor(LivingWorld& world,
                             std::string name,
                             ActorPosition position,
                             NpcState initial)
    : Actor(std::move(name)),
      state(std::move(initial)),
      m_World(world)
{
    SetLocalPosition(position);
    phase = ActorPhase::Enemy;
}

void WorldNpcActor::Update(float dt)
{
    m_World.UpdateNpc(*this, dt);
}

void WorldNpcActor::Draw(const SceneView& view) const
{
    m_World.DrawNpc(*this, view);
}

WorldAnimalActor::WorldAnimalActor(LivingWorld& world,
                                   ActorPosition position,
                                   bool isSpirit,
                                   const char* speciesRole,
                                   const char* displayName)
    : Actor(isSpirit ? "전장 원혼" : displayName),
      species(isSpirit ? "spirit" : speciesRole),
      spirit(isSpirit),
      home(position),
      m_World(world)
{
    hp = spirit ? 75.0f : 45.0f;
    SetLocalPosition(position);
    phase = ActorPhase::Hazard;
}

void WorldAnimalActor::Update(float dt)
{
    const auto before = WorldPosition();
    const bool wasDead = hp <= 0;
    m_World.UpdateAnimal(*this, dt);
    if (hp <= 0 || wasDead)
    {
        strike = {};
        animationTime = 0;
        visualClip = "idle";
        return;
    }
    const auto after = WorldPosition();
    if (strike.target)
    {
        visualClip = "animal_strike";
        animationTime = strike.time;
        return;
    }
    const bool moving = ActorDistance(before, after) > 0.000001f;
    if (moving)
    {
        visualYaw = std::atan2(static_cast<float>(after.x - before.x),
                               static_cast<float>(after.y - before.y));
    }
    const std::string next = moving ? (attacker ? "run" : "walk") : "idle";
    if (visualClip != next)
    {
        visualClip = next;
        animationTime = 0;
    }
    else
    {
        animationTime += dt;
    }
}

void WorldAnimalActor::Draw(const SceneView& view) const
{
    m_World.DrawAnimal(*this, view);
}

WorldLootActor::WorldLootActor(LivingWorld& world,
                               std::string ownerName,
                               ActorPosition position,
                               WorldInventory contents,
                               ActorId owner)
    : Actor(std::move(ownerName)),
      inventory(contents),
      ownerId(owner),
      m_World(world)
{
    SetLocalPosition(position);
    phase = ActorPhase::Pickup;
    layer = ActorLayer::GroundEffect;
}

void WorldLootActor::Update(float dt)
{
    remaining -= dt;
    if (remaining <= 0)
    {
        Destroy();
    }
}

void WorldLootActor::Draw(const SceneView& view) const
{
    const auto p = view.Project(WorldPosition(), m_World.Elevation(WorldPosition()) + 2);
    const float z = view.zoom;
    view.renderer.Ellipse(p.x, p.y, 8 * z, 4 * z, {0.1f, 0.08f, 0.05f, 0.8f});
    view.renderer.Rect(p.x - 5 * z, p.y - 9 * z, 10 * z, 8 * z, {0.78f, 0.53f, 0.23f, 1});
    view.renderer.Line(
        {p.x - 3 * z, p.y - 10 * z}, {p.x + 3 * z, p.y - 10 * z}, {1, 0.85f, 0.4f, 1, 2}, 2 * z);
}

LivingWorld::LivingWorld(SceneGraph& scene,
                         std::function<bool(double, double)> walkable,
                         std::function<float(double, double)> elevation)
    : m_Scene(scene),
      m_Walkable(std::move(walkable)),
      m_Elevation(std::move(elevation))
{
}

float LivingWorld::Random(float low, float high)
{
    return std::uniform_real_distribution<float>(low, high)(m_Random);
}

void LivingWorld::Initialize()
{
    if (m_Initialized)
    {
        return;
    }
    m_Initialized = true;
    InitializeHousing();
    m_NavWalkable.resize(Side * Side);
    for (int cell = 0; cell < Side * Side; ++cell)
    {
        const auto p = PointAt(cell);
        m_NavWalkable[cell] = m_Walkable(p.x, p.y) ? 1 : 0;
    }
    const char* surnames[] = {"김", "박", "최", "정", "강", "윤", "한"};
    const char* names[] = {"도윤", "세린", "무진", "백호", "연화", "하진", "법운", "도현",
                           "유신", "준서", "시우", "아라", "태겸", "보라", "하람", "지아",
                           "차돌", "미령", "은재", "수연", "혜원", "소명", "건우", "지훈",
                           "강진", "태오", "다솜", "나린", "봉수", "길찬"};
    const NpcJob jobs[] = {
        NpcJob::Hunter,   NpcJob::Hunter,  NpcJob::Raider,   NpcJob::Raider,   NpcJob::Merchant,
        NpcJob::Merchant, NpcJob::Monk,    NpcJob::Monk,     NpcJob::Guard,    NpcJob::Guard,
        NpcJob::Farmer,   NpcJob::Farmer,  NpcJob::Hunter,   NpcJob::Hunter,   NpcJob::Hunter,
        NpcJob::Hunter,   NpcJob::Raider,  NpcJob::Merchant, NpcJob::Merchant, NpcJob::Merchant,
        NpcJob::Monk,     NpcJob::Monk,    NpcJob::Guard,    NpcJob::Guard,    NpcJob::Guard,
        NpcJob::Guard,    NpcJob::Citizen, NpcJob::Citizen,  NpcJob::Courier,  NpcJob::Courier};
    const std::array<std::pair<const char*, const char*>, 7> species = {{{"boar", "멧돼지"},
                                                                         {"deer", "사슴"},
                                                                         {"goral", "산양"},
                                                                         {"hare", "토끼"},
                                                                         {"wolf", "늑대"},
                                                                         {"tiger", "호랑이"},
                                                                         {"bear", "곰"}}};
    for (std::size_t v = 0; v < Villages().size(); ++v)
    {
        const auto& village = Villages()[v];
        m_VillageEconomies.emplace(village.id, VillageEconomy{});
        for (int i = 0; i < InitialResidents; ++i)
        {
            NpcState state;
            state.job = jobs[i];
            state.villageId = village.id;
            state.appearanceKey =
                std::string(village.id) + ":" + (i < 10 ? "0" : "") + std::to_string(i);
            state.appearanceSourceName = std::string(surnames[v]) + names[i];
            state.animationTime = static_cast<float>(v * InitialResidents + i) * 0.173f;
            state.faction = jobs[i] == NpcJob::Raider ? 1 : 0;
            state.weights = Weights(jobs[i]);
            for (auto& weight : state.weights)
            {
                weight = std::clamp(weight + Random(-8, 8), 0.0f, 100.0f);
            }
            WorldHouse* house = VacantHouse(village.id);
            state.homeId = house->id;
            state.home = house->entrance;
            state.maxHp = state.hp = jobs[i] == NpcJob::Guard    ? 160.0f
                                     : jobs[i] == NpcJob::Raider ? 115.0f
                                                                 : 100.0f;
            state.inventory.money = jobs[i] == NpcJob::Merchant ? 420 : 70;
            if (jobs[i] == NpcJob::Merchant)
            {
                state.inventory.items = {20, 2, 12, 5};
            }
            state.decisionTimer = i * 0.12f;
            state.perceptionTimer = static_cast<float>(v * InitialResidents + i) * 0.003f;
            state.needTimer = i * 0.15f;
            state.migrationCooldown = Random(45, 100);
            const auto position = i == 4 ? MarketFor(village.id) : state.home;
            const auto id = m_Scene
                                .Spawn<WorldNpcActor>(
                                    0, *this, std::string(surnames[v]) + names[i], position, state)
                                .Id();
            house->resident = id;
            m_Npcs.push_back(id);
        }
        for (int i = 0; i < 8; ++i)
        {
            const auto offset = i < 3 ? Forest : i < 6 ? HuntingGround : Battlefield;
            ActorPosition position{village.center.x + offset.x + (i % 3) - 1,
                                   village.center.y + offset.y + (i % 2) * 2 - 1};
            // A procedural temple can share the edge of a hunting area. Spawn on open ground.
            bool found = m_Walkable(position.x, position.y);
            for (int radius = 1; !found && radius <= 4; ++radius)
            {
                for (int dy = -radius; !found && dy <= radius; ++dy)
                {
                    for (int dx = -radius; dx <= radius; ++dx)
                    {
                        const ActorPosition candidate{village.center.x + offset.x + dx,
                                                      village.center.y + offset.y + dy};
                        if (m_Walkable(candidate.x, candidate.y))
                        {
                            position = candidate;
                            found = true;
                            break;
                        }
                    }
                }
            }
            const auto& kind = species[(v + i) % species.size()];
            auto& animal = m_Scene.Spawn<WorldAnimalActor>(
                0, *this, position, i >= 6, kind.first, kind.second);
            animal.animationTime = static_cast<float>(v * 8 + i) * 0.173f;
            m_Animals.push_back(animal.Id());
        }
    }
    Log("settlement_layout villages=7 residents=210 houses=" + std::to_string(m_Houses.size()) +
            " village_side=41 nav_side=" + std::to_string(Side) +
            " neighbor_tiles=55.6..56 walk_speed=2.8 center_travel_s=19.8..20",
        false);
    RefreshLocalNews();
    Log("일곱 마을에 주민 210명과 개인 주택이 준비되었습니다. 전령이 편지를 배달합니다.");
    m_MonitorSession = std::to_string(GetCurrentProcessId()) + "-" +
                       std::to_string(std::chrono::system_clock::now().time_since_epoch().count());
    m_Monitor.Start(Renderer::ExecutableDirectory() + L"Monitoring");
    PublishMonitoring();
}

ActorId LivingWorld::AddHeir(
    std::uint64_t id, ActorPosition position, int tone, int shrines, int talks, bool runner)
{
    NpcState state;
    state.job = shrines ? NpcJob::Monk : runner ? NpcJob::Hunter : NpcJob::Citizen;
    state.weights = Weights(state.job);
    const int appearanceSlot = state.job == NpcJob::Monk ? 6 : state.job == NpcJob::Hunter ? 0 : 10;
    state.appearanceKey = "solnae:" + std::string(appearanceSlot < 10 ? "0" : "") +
                          std::to_string(appearanceSlot + id % 2);
    WorldHouse* house = nullptr;
    for (const auto& village : Villages())
    {
        house = VacantHouse(village.id);
        if (house)
        {
            break;
        }
    }
    if (!house)
    {
        house = House(CreateHouse(NearestVillage(position).id));
        for (const auto& village : Villages())
        {
            if (house)
            {
                break;
            }
            house = House(CreateHouse(village.id));
        }
    }
    if (!house)
    {
        Log("전승자 주택을 배정할 빈 땅이 부족합니다. 빈집이 생기면 다시 입주합니다.", false);
        return 0;
    }
    state.villageId = house->villageId;
    state.homeId = house->id;
    state.home = house->entrance;
    position = state.home;
    state.relationship = 25;
    state.ChangeWeight(W::Social, std::min(30, talks * 2));
    state.ChangeWeight(W::Enlightenment, std::min(50, shrines * 5));
    state.ChangeWeight(W::Aggression, tone == 2 ? 15.0f : -10.0f);
    state.ChangeWeight(W::Mercy, tone == 0 ? 15.0f : 0.0f);
    state.memory = tone == 1   ? "이유를 알 수 없는 슬픔을 안고 살아갑니다."
                   : tone == 2 ? "전생의 결의가 아직 제 발걸음을 움직입니다."
                               : "이전 삶에서 남긴 희망을 기억합니다.";
    if (Cell(position) < 0 || !m_Walkable(position.x, position.y))
    {
        position = {1, -1};
    }
    const auto actor =
        m_Scene
            .Spawn<WorldNpcActor>(
                0, *this, "나래 " + std::to_string(id) + "세 · 전승자", position, state)
            .Id();
    house->resident = actor;
    m_Npcs.push_back(actor);
    return actor;
}

WorldNpcActor* LivingWorld::Npc(ActorId id) const
{
    return dynamic_cast<WorldNpcActor*>(m_Scene.Find(id));
}

WorldAnimalActor* LivingWorld::Animal(ActorId id) const
{
    return dynamic_cast<WorldAnimalActor*>(m_Scene.Find(id));
}

ActorPosition LivingWorld::Position(ActorId id) const
{
    if (id == PlayerTarget)
    {
        return m_Player;
    }
    const auto* actor = m_Scene.Find(id);
    return actor ? actor->WorldPosition() : Village;
}

void LivingWorld::Log(const std::string& message, bool visible)
{
    RecordEvent(message, visible);
    if (visible)
    {
        // Keep the newest event between HUD refreshes. Monitoring records each event immediately.
        m_PendingHudEvent = message;
    }
}

void LivingWorld::LogPlayer(const std::string& message)
{
    RecordEvent(message, true);
    m_PlayerFeedback = message;
    m_PlayerFeedbackUntil = m_Time + 4.0f;
}

void LivingWorld::RecordEvent(const std::string& message, bool visible)
{
    FrameProfiler::Event("world_s=" + std::to_string(m_Time) + " | " + message);
    if (!visible)
    {
        return;
    }
    m_Events.push_front(message);
    while (m_Events.size() > 4)
    {
        m_Events.pop_back();
    }
}

bool LivingWorld::Sight(ActorPosition a, ActorPosition b) const
{
    const int steps = std::max(1, static_cast<int>(std::ceil(ActorDistance(a, b) / 0.15f)));
    for (int i = 1; i <= steps; ++i)
    {
        const double t = double(i) / steps;
        if (!m_Walkable(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t))
        {
            return false;
        }
    }
    return true;
}

std::vector<ActorPosition> LivingWorld::FindPath(ActorPosition start, ActorPosition goal) const
{
    const int source = Cell(start), destination = Cell(goal);
    if (source < 0 || destination < 0)
    {
        return {};
    }
    const auto began = std::chrono::steady_clock::now();
    ++m_PathQueries;
    // A* and heap-backed scratch keep inter-village routes out of the thread's stack.
    std::vector<int> parent(Side * Side, -1);
    std::vector<float> costs(Side * Side, std::numeric_limits<float>::max());
    using Entry = std::pair<float, int>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> queue;
    queue.push({ActorDistance(PointAt(source), goal), source});
    parent[source] = source;
    costs[source] = 0;
    int best = source;
    float bestDistance = ActorDistance(PointAt(source), goal);
    while (!queue.empty())
    {
        const auto entry = queue.top();
        queue.pop();
        const int current = entry.second;
        if (entry.first > costs[current] + ActorDistance(PointAt(current), goal) + 0.001f)
        {
            continue;
        }
        ++m_PathExpanded;
        const auto p = PointAt(current);
        const float distance = ActorDistance(p, goal);
        if (distance < bestDistance)
        {
            best = current;
            bestDistance = distance;
        }
        if (current == destination)
        {
            best = current;
            break;
        }
        for (int dy = -1; dy <= 1; ++dy)
        {
            for (int dx = -1; dx <= 1; ++dx)
            {
                if (!dx && !dy)
                {
                    continue;
                }
                const ActorPosition next{p.x + dx, p.y + dy};
                const int cell = Cell(next);
                if (cell < 0 || !m_NavWalkable[cell])
                {
                    continue;
                }
                if (dx && dy)
                {
                    const int acrossX = Cell({p.x + dx, p.y});
                    const int acrossY = Cell({p.x, p.y + dy});
                    if (acrossX < 0 || acrossY < 0 || !m_NavWalkable[acrossX] ||
                        !m_NavWalkable[acrossY])
                    {
                        continue;
                    }
                }
                const float cost = costs[current] + (dx && dy ? 1.41421356f : 1.0f);
                if (cost < costs[cell])
                {
                    costs[cell] = cost;
                    parent[cell] = current;
                    queue.push({cost + ActorDistance(next, goal), cell});
                }
            }
        }
    }
    std::vector<ActorPosition> path;
    for (int cell = best; cell != source; cell = parent[cell])
    {
        path.push_back(PointAt(cell));
    }
    path.push_back(PointAt(source));
    std::reverse(path.begin(), path.end());
    m_PathFallbacks += best != destination ? 1 : 0;
    m_PathMilliseconds +=
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count();
    return path;
}

void LivingWorld::Move(WorldNpcActor& npc, ActorPosition goal, float dt)
{
    auto& state = npc.state;
    auto position = npc.WorldPosition();
    if (ActorDistance(position, goal) < 0.3f)
    {
        return;
    }
    state.pathTimer -= dt;
    if ((state.pathTimer <= 0 && state.waypoint >= state.path.size()) ||
        ActorDistance(goal, state.pathGoal) > 1.5f)
    {
        state.path = FindPath(position, goal);
        state.pathGoal = goal;
        state.waypoint = 0;
        state.pathTimer = 2.0f;
    }
    while (state.waypoint < state.path.size() &&
           ActorDistance(position, state.path[state.waypoint]) < 0.07f)
    {
        ++state.waypoint;
    }
    if (state.waypoint >= state.path.size())
    {
        return;
    }
    const auto next = state.path[state.waypoint];
    const float distance = ActorDistance(position, next);
    const float speed = state.action == NpcAction::Escape    ? 3.4f
                        : state.action == NpcAction::Attack  ? 2.7f
                        : state.action == NpcAction::Deliver ? PlayerWalkSpeed
                                                             : 2.0f;
    const double amount = std::min(distance, speed * dt) / std::max(0.001f, distance);
    const ActorPosition moved{position.x + (next.x - position.x) * amount,
                              position.y + (next.y - position.y) * amount};
    if (m_Walkable(moved.x, moved.y))
    {
        state.moving = true;
        state.visualYaw = std::atan2(static_cast<float>(moved.x - position.x),
                                     static_cast<float>(moved.y - position.y));
        npc.SetWorldPosition(moved);
    }
    else
    {
        state.pathTimer = 0;
        state.path.clear();
    }
}

void LivingWorld::Update(
    float dt, ActorPosition player, bool playerPresent, bool playerCanAttack, ActorId playerActor)
{
    Initialize();
    m_Player = player;
    m_PlayerPresent = playerPresent;
    m_PlayerCanAttack = playerCanAttack;
    const auto* traveller = playerPresent ? m_Scene.Find(playerActor) : nullptr;
    // Fixed-size substeps keep combat and navigation stable while preserving ordinary elapsed time.
    float remaining = std::clamp(dt, 0.0f, 1.0f);
    while (remaining > 0)
    {
        const float step = std::min(0.05f, remaining);
        remaining -= step;
        if (traveller && !PlayerDead())
        {
            m_Scene.Update(ActorPhase::Player, step);
            m_Player = traveller->WorldPosition();
        }
        m_Time += step;
        m_Grace = std::max(0.0f, m_Grace - step);
        m_PlayerAssaultTimer = std::max(0.0f, m_PlayerAssaultTimer - step);
        if (m_PlayerAssaultTimer <= 0)
        {
            m_PlayerAssaultTarget = 0;
        }
        m_PlayerCombatTimer = std::max(0.0f, m_PlayerCombatTimer - step);
        m_PlayerCooldown = std::max(0.0f, m_PlayerCooldown - step);
        UpdateCommunications(step);
        m_Scene.Update(ActorPhase::Enemy, step);
        m_Scene.Update(ActorPhase::Hazard, step);
        UpdatePlayerBow(step);
        m_Scene.Update(ActorPhase::Projectile, step);
        m_Scene.Update(ActorPhase::Pickup, step);
        m_PlayerNeedTimer += step;
        if (m_PlayerNeedTimer >= 5)
        {
            m_PlayerNeedTimer -= 5;
            if (m_PlayerPresent && m_PlayerHp > 0 &&
                ActorDistance(m_Player, NearestVillage(m_Player).center) < 5 && m_PlayerWanted < 20)
            {
                m_PlayerHp = std::min(m_PlayerMaxHp, m_PlayerHp + 4);
            }
        }
        m_EconomyTimer += step;
        m_WorldTimer += step;
        if (m_EconomyTimer >= 15)
        {
            m_EconomyTimer -= 15;
            Economy();
        }
        if (m_WorldTimer >= 60)
        {
            m_WorldTimer -= 60;
            WorldPulse();
        }
    }
    if (!m_PendingHudEvent.empty() && m_Time >= m_NextHudEventTime)
    {
        m_HudEvents.emplace_front();
        m_HudEvents.front().swap(m_PendingHudEvent);
        if (m_HudEvents.size() > 3)
        {
            m_HudEvents.pop_back();
        }
        m_NextHudEventTime = m_Time + 2.5f;
    }
    m_Loot.erase(std::remove_if(m_Loot.begin(),
                                m_Loot.end(),
                                [this](ActorId id)
                                {
                                    return !m_Scene.Find(id);
                                }),
                 m_Loot.end());
    m_Scene.CollectGarbage();
    PublishMonitoring();
}

void LivingWorld::UpdateNpc(WorldNpcActor& npc, float dt)
{
    auto& s = npc.state;
    s.moving = false;
    const auto updateAnimation = [&]
    {
        const std::string next =
            s.moving
                ? (s.action == NpcAction::Escape ? "run" : "walk")
                : ((s.action == NpcAction::Attack || s.action == NpcAction::Hunt) && s.cooldown > 0
                       ? "attack"
                       : "idle");
        if (s.visualClip != next)
        {
            s.visualClip = next;
            s.animationTime = 0;
        }
        else
        {
            s.animationTime += dt;
        }
    };
    if (!s.alive)
    {
        return;
    }
    s.assaultTimer = std::max(0.0f, s.assaultTimer - dt);
    if (s.assaultTimer <= 0)
    {
        s.assaultTarget = 0;
    }
    s.respawnGrace = std::max(0.0f, s.respawnGrace - dt);
    s.cooldown = std::max(0.0f, s.cooldown - dt);
    s.theftCooldown = std::max(0.0f, s.theftCooldown - dt);
    s.flash = std::max(0.0f, s.flash - dt);
    if (IsBountyBandit(npc.Id()))
    {
        UpdateBandit(npc, dt);
        updateAnimation();
        return;
    }
    s.perceptionTimer -= dt;
    s.decisionTimer -= dt;
    s.needTimer -= dt;
    if (s.perceptionTimer <= 0)
    {
        s.perceptionTimer += 0.35f;
        Perceive(npc);
    }
    if (s.needTimer <= 0)
    {
        s.needTimer += 5;
        Need(npc);
    }
    s.migrationCooldown = std::max(0.0f, s.migrationCooldown - dt);
    if (UpdateJourney(npc, dt))
    {
        updateAnimation();
        return;
    }
    if (s.decisionTimer <= 0)
    {
        s.decisionTimer = 1.5f;
        Decide(npc);
    }
    Act(npc, dt);
    updateAnimation();
}

void LivingWorld::UpdateAnimal(WorldAnimalActor& animal, float dt)
{
    if (animal.hp <= 0)
    {
        animal.respawnTimer -= dt;
        if (animal.respawnTimer <= 0)
        {
            animal.hp = animal.spirit ? 75 : 45;
            animal.SetWorldPosition(animal.home);
            animal.attacker = 0;
            animal.cooldown = 1;
            Log("respawn animal=" + std::to_string(animal.Id()), false);
        }
        return;
    }
    animal.cooldown = std::max(0.0f, animal.cooldown - dt);
    animal.flash = std::max(0.0f, animal.flash - dt);
    ActorId target = animal.attacker;
    if (target == PlayerTarget && (!m_PlayerPresent || m_PlayerHp <= 0))
    {
        target = 0;
    }
    if (target != PlayerTarget && (!Npc(target) || !Npc(target)->state.alive))
    {
        target = 0;
    }
    if (!target && animal.spirit && ActorDistance(animal.WorldPosition(), animal.home) <= 5)
    {
        if (m_PlayerPresent && ActorDistance(animal.WorldPosition(), m_Player) < 4)
        {
            target = PlayerTarget;
        }
        for (const auto id : m_Npcs)
        {
            const auto* npc = Npc(id);
            if (npc && npc->state.alive &&
                ActorDistance(animal.WorldPosition(), npc->WorldPosition()) < 4)
            {
                target = id;
                break;
            }
        }
    }
    animal.attacker = target;
    if (animal.strike.target)
    {
        if (target != animal.strike.target)
        {
            animal.strike = {};
        }
        else
        {
            const auto position = animal.WorldPosition();
            const auto goal = Position(target);
            if (animal.strike.Advance(dt) && ActorDistance(position, goal) <= 1.1f &&
                Sight(position, goal))
            {
                if (target == PlayerTarget)
                {
                    HurtPlayer(animal.Id(), 7);
                }
                else if (auto* npc = Npc(target))
                {
                    HurtNpc(*npc, animal.Id(), 7);
                }
            }
            return;
        }
    }
    if (!target)
    {
        const auto position = animal.WorldPosition();
        const float distance = ActorDistance(position, animal.home);
        if (distance > 0.2f)
        {
            const double amount = std::min(distance, dt * 1.5f) / distance;
            const ActorPosition next{position.x + (animal.home.x - position.x) * amount,
                                     position.y + (animal.home.y - position.y) * amount};
            if (Sight(position, next))
            {
                animal.SetWorldPosition(next);
            }
        }
        return;
    }
    const auto position = animal.WorldPosition(), goal = Position(target);
    const float distance = ActorDistance(position, goal);
    if (distance > 6 || ActorDistance(position, animal.home) > 5)
    {
        animal.attacker = 0;
        if (ActorDistance(position, animal.home) > 5)
        {
            const float homeDistance = ActorDistance(position, animal.home);
            const double amount = std::min(homeDistance, dt * 1.8f) / homeDistance;
            const ActorPosition next{position.x + (animal.home.x - position.x) * amount,
                                     position.y + (animal.home.y - position.y) * amount};
            if (Sight(position, next))
            {
                animal.SetWorldPosition(next);
            }
        }
        return;
    }
    if (distance > 1.1f)
    {
        const double amount = std::min(distance, dt * 1.8f) / distance;
        const ActorPosition next{position.x + (goal.x - position.x) * amount,
                                 position.y + (goal.y - position.y) * amount};
        if (Sight(position, next))
        {
            animal.SetWorldPosition(next);
        }
    }
    else if (animal.cooldown <= 0 && Sight(position, goal))
    {
        animal.cooldown = 1.3f;
        if (!animal.spirit)
        {
            animal.strike = {0, target};
            if (distance > .0001f)
            {
                animal.visualYaw =
                    std::atan2(float(goal.x - position.x), float(goal.y - position.y));
            }
            return;
        }
        if (target == PlayerTarget)
        {
            HurtPlayer(animal.Id(), 13);
        }
        else if (auto* npc = Npc(target))
        {
            HurtNpc(*npc, animal.Id(), 13);
        }
    }
}

void LivingWorld::Need(WorldNpcActor& npc)
{
    auto& s = npc.state;
    s.stamina = std::max(0.0f, s.stamina - 6);
    if (s.stamina < 75 && s.inventory.Item(WorldItem::Meat) > 0)
    {
        --s.inventory.Item(WorldItem::Meat);
        s.stamina = std::min(100.0f, s.stamina + 25);
        s.hp = std::min(s.maxHp, s.hp + 5);
    }
    s.wanted = std::max(0.0f, s.wanted - 0.15f);
    if (s.stamina <= 0)
    {
        s.hp = std::max(1.0f, s.hp - 2);
    }
}

void LivingWorld::WorldPulse()
{
    Log("navigation queries=" + std::to_string(m_PathQueries) + " expanded=" +
            std::to_string(m_PathExpanded) + " fallback=" + std::to_string(m_PathFallbacks) +
            " total_ms=" + std::to_string(m_PathMilliseconds),
        false);
    for (const auto& village : Villages())
    {
        Log("settlement village=" + std::string(village.id) +
                " residents=" + std::to_string(Residents(village.id)) +
                " residents_with_incoming=" + std::to_string(Residents(village.id, true)) +
                " vacant_homes=" + std::to_string(Vacancies(village.id)) +
                " known_sources=" + std::to_string(m_VillageNews[village.id].size()),
            false);
    }
    int living = 0, crimes = 0;
    for (const auto id : m_Npcs)
    {
        const auto* npc = Npc(id);
        if (npc && npc->state.alive)
        {
            ++living;
            crimes += npc->state.wanted >= 20 ? 1 : 0;
        }
    }
    m_Stability = std::clamp(
        100.0f - crimes * 18.0f - (static_cast<int>(m_Npcs.size()) - living) * 4.0f, 0.0f, 100.0f);
    Log("월드 집계: 생존 " + std::to_string(living) + "명 / 치안 " +
            std::to_string(int(m_Stability)) + " / 거래 " + std::to_string(m_Trades) +
            "회 / 사망 " + std::to_string(m_Kills) + "명 / 편지 배달 " +
            std::to_string(m_DeliveredLetters) + " / 이주 " + std::to_string(m_Migrations),
        false);
    for (const auto id : m_Npcs)
    {
        const auto* npc = Npc(id);
        if (!npc)
        {
            continue;
        }
        const auto& s = npc->state;
        Log("snapshot name=" + npc->Name() + " alive=" + std::to_string(s.alive) +
                " village=" + s.villageId + " home=" + std::to_string(s.homeId) +
                " migrating_to=" + s.migrationTarget + " letter=" + std::to_string(s.letterId) +
                " known_news=" + std::to_string(s.knownNews.size()) +
                " hp=" + std::to_string(s.hp) + " money=" + std::to_string(s.inventory.money) +
                " assets=" + std::to_string(Assets(s.inventory, s.villageId)) + " enlightenment=" +
                std::to_string(s.enlightenment) + " wanted=" + std::to_string(s.wanted),
            false);
    }
}

bool LivingWorld::CanRecall() const
{
    return m_PlayerHp > 0 && m_PlayerWanted < 20 && m_PlayerCombatTimer <= 0;
}

void LivingWorld::RestorePlayerHealth(float amount)
{
    if (!PlayerDead() && amount > 0)
    {
        m_PlayerHp = std::min(m_PlayerMaxHp, m_PlayerHp + amount);
    }
}

void LivingWorld::RespawnPlayer()
{
    CloseVillageMenu();
    ClearPlayerArrows();
    m_PlayerHp = m_PlayerMaxHp;
    m_PlayerWanted = m_PlayerCrime = 0;
    m_Player = Village;
    m_Grace = 8;
    m_PlayerCooldown = m_PlayerCombatTimer = 0;
    m_Selected = 0;
    m_PlayerAssaultTarget = 0;
    m_PlayerAssaultTimer = 0;
    m_Pk = false;
}
