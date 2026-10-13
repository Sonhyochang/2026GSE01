#include "stdafx.h"
#include "LivingWorld.h"
#include "FrameProfiler.h"
#include <algorithm>
#include <cmath>
#include <queue>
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

WorldAnimalActor::WorldAnimalActor(LivingWorld& world, ActorPosition position, bool isSpirit)
    : Actor(isSpirit ? "전장 원혼" : "멧돼지"),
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
    m_World.UpdateAnimal(*this, dt);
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

const std::array<WorldVillage, 6>& LivingWorld::Villages()
{
    static const std::array<WorldVillage, 6> villages = {{{"solnae", "솔내마을", {0, 0}},
                                                          {"haedam", "해담마을", {-14, 10}},
                                                          {"cheongwol", "청월마을", {0, 14}},
                                                          {"baramjae", "바람재마을", {14, 14}},
                                                          {"sanmil", "산밀마을", {-14, -14}},
                                                          {"yeonha", "연하마을", {14, -4}}}};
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
    if ((std::abs(y) <= 1 && x >= -16 && x <= 16) || (std::abs(x) <= 1 && y >= -18 && y <= 18) ||
        (std::abs(x - 12) <= 1 && y >= -12 && y <= 3))
    {
        return true;
    }
    for (const auto& village : Villages())
    {
        if (std::abs(x - village.center.x) <= 1 && y >= std::min(0.0, village.center.y) - 1 &&
            y <= std::max(0.0, village.center.y) + 1)
        {
            return true;
        }
    }
    return false;
}

bool LivingWorld::SettlementFloor(double x, double y)
{
    if (VillageFloor(x, y) || SettlementRoad(x, y) || (std::abs(x + 12) <= 4 && std::abs(y) <= 4) ||
        (std::abs(x) <= 4 && std::abs(y + 14) <= 4) ||
        (std::abs(x - 14) <= 4 && std::abs(y - 3) <= 4) ||
        (std::abs(x - 12) <= 3 && std::abs(y + 11) <= 3))
    {
        return true;
    }
    for (const auto& village : Villages())
    {
        for (const double offset : {-6.0, 6.0})
        {
            if (std::abs(x - village.center.x - offset) <= 1 &&
                std::abs(y - village.center.y - 2) <= 1)
            {
                return true;
            }
        }
    }
    return false;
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
    for (int cell = 0; cell < Side * Side; ++cell)
    {
        const auto p = PointAt(cell);
        m_NavWalkable[cell] = m_Walkable(p.x, p.y);
    }
    const char* names[6][12] = {{"도윤",
                                 "세린",
                                 "무진",
                                 "백호",
                                 "연화",
                                 "하진",
                                 "법운",
                                 "도현",
                                 "유신",
                                 "준서",
                                 "시우",
                                 "아라"},
                                {"태겸",
                                 "보라",
                                 "흑산",
                                 "차돌",
                                 "미령",
                                 "은재",
                                 "혜원",
                                 "소명",
                                 "지훈",
                                 "건우",
                                 "다솜",
                                 "나린"},
                                {"하람",
                                 "지아",
                                 "독영",
                                 "막수",
                                 "수연",
                                 "도하",
                                 "지담",
                                 "청운",
                                 "승현",
                                 "태준",
                                 "가온",
                                 "유라"},
                                {"해준",
                                 "윤슬",
                                 "적호",
                                 "철웅",
                                 "소연",
                                 "지율",
                                 "명진",
                                 "선우",
                                 "강진",
                                 "윤호",
                                 "여울",
                                 "채린"},
                                {"서준",
                                 "서아",
                                 "무영",
                                 "강쇠",
                                 "은서",
                                 "주원",
                                 "정혜",
                                 "해인",
                                 "민규",
                                 "도진",
                                 "온유",
                                 "별하"},
                                {"민재",
                                 "수아",
                                 "암룡",
                                 "산호",
                                 "예림",
                                 "재하",
                                 "원묵",
                                 "담원",
                                 "태오",
                                 "현우",
                                 "이든",
                                 "라온"}};
    const NpcJob jobs[] = {NpcJob::Hunter,
                           NpcJob::Hunter,
                           NpcJob::Raider,
                           NpcJob::Raider,
                           NpcJob::Merchant,
                           NpcJob::Merchant,
                           NpcJob::Monk,
                           NpcJob::Monk,
                           NpcJob::Guard,
                           NpcJob::Guard,
                           NpcJob::Citizen,
                           NpcJob::Citizen};
    const ActorPosition positions[] = {{-2, -1},
                                       {0, -3},
                                       {-6, 2},
                                       {6, 2},
                                       {2, 1},
                                       {3, 2},
                                       {1, -2},
                                       {2, -2},
                                       {-4, 1},
                                       {4, -1},
                                       {-1, 2},
                                       {1, 2}};
    const float overrides[12][9] = {{85, 55, 45, 10, 40, 95, 15, 35, 45},
                                    {75, 65, 55, 20, 45, 90, 10, 50, 35},
                                    {65, 95, 90, 100, 15, 25, 0, 100, 0},
                                    {80, 80, 75, 90, 20, 40, 5, 80, 10},
                                    {85, 100, 10, 5, 100, 5, 15, 85, 40},
                                    {90, 85, 5, 0, 95, 0, 25, 60, 60},
                                    {60, 5, 5, 0, 10, 5, 100, 0, 100},
                                    {65, 15, 15, 0, 20, 10, 90, 5, 90},
                                    {70, 20, 80, 0, 10, 10, 15, 10, 30},
                                    {80, 25, 65, 0, 10, 10, 20, 10, 50},
                                    {75, 60, 30, 15, 50, 35, 35, 55, 45},
                                    {65, 40, 20, 5, 55, 20, 70, 25, 75}};
    const W fields[] = {W::Survival,
                        W::Wealth,
                        W::Aggression,
                        W::Plunder,
                        W::Trade,
                        W::Hunt,
                        W::Enlightenment,
                        W::Greed,
                        W::Mercy};
    for (std::size_t v = 0; v < Villages().size(); ++v)
    {
        const auto& village = Villages()[v];
        m_VillageEconomies.emplace(village.id, VillageEconomy{});
        for (int i = 0; i < 12; ++i)
        {
            NpcState state;
            state.job = jobs[i];
            state.villageId = village.id;
            const ActorPosition position{village.center.x + positions[i].x,
                                         village.center.y + positions[i].y};
            state.faction = jobs[i] == NpcJob::Raider ? 1 : 0;
            state.weights = Weights(jobs[i]);
            for (int j = 0; j < 9; ++j)
            {
                state.weights[static_cast<int>(fields[j])] = overrides[i][j];
            }
            state.home = jobs[i] == NpcJob::Raider ? position : village.center;
            state.maxHp = state.hp = jobs[i] == NpcJob::Guard    ? 160.0f
                                     : jobs[i] == NpcJob::Raider ? 115.0f
                                                                 : 100.0f;
            state.inventory.money = jobs[i] == NpcJob::Merchant ? 420 : 70;
            if (jobs[i] == NpcJob::Merchant)
            {
                state.inventory.items = {14, 2, 8, 4};
            }
            state.decisionTimer = i * 0.12f;
            state.perceptionTimer = (v * 12 + i) * 0.004f;
            state.needTimer = i * 0.15f;
            m_Npcs.push_back(
                m_Scene.Spawn<WorldNpcActor>(0, *this, names[v][i], position, state).Id());
        }
    }
    for (int i = 0; i < 8; ++i)
    {
        const auto center = i < 3 ? Forest : i < 6 ? HuntingGround : Battlefield;
        const ActorPosition p{center.x + (i % 3) - 1, center.y + (i % 2) * 2 - 1};
        m_Animals.push_back(m_Scene.Spawn<WorldAnimalActor>(0, *this, p, i >= 6).Id());
    }
    for (const auto& village : Villages())
    {
        for (const double offset : {-6.0, 6.0})
        {
            const ActorPosition p{village.center.x + offset, village.center.y + 2};
            m_Animals.push_back(m_Scene.Spawn<WorldAnimalActor>(0, *this, p, false).Id());
        }
    }
    Log("여섯 마을의 하루가 시작되었습니다. 이름을 가진 주민 72명이 살아갑니다.");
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
    state.home = Village;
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
    std::array<int, Side * Side> parent;
    parent.fill(-1);
    std::queue<int> queue;
    queue.push(source);
    parent[source] = source;
    int best = source;
    float bestDistance = ActorDistance(start, goal);
    while (!queue.empty())
    {
        const int current = queue.front();
        queue.pop();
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
        const ActorPosition neighbors[] = {
            {p.x + 1, p.y}, {p.x - 1, p.y}, {p.x, p.y + 1}, {p.x, p.y - 1}};
        for (const auto next : neighbors)
        {
            const int cell = Cell(next);
            if (cell >= 0 && parent[cell] < 0 && m_NavWalkable[cell])
            {
                parent[cell] = current;
                queue.push(cell);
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
    if (state.pathTimer <= 0 || ActorDistance(goal, state.pathGoal) > 1.5f)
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
    const float speed = state.action == NpcAction::Escape   ? 3.4f
                        : state.action == NpcAction::Attack ? 2.7f
                                                            : 2.0f;
    const double amount = std::min(distance, speed * dt) / std::max(0.001f, distance);
    const ActorPosition moved{position.x + (next.x - position.x) * amount,
                              position.y + (next.y - position.y) * amount};
    if (m_Walkable(moved.x, moved.y))
    {
        npc.SetWorldPosition(moved);
    }
    else
    {
        state.pathTimer = 0;
    }
}

void LivingWorld::Update(float dt, ActorPosition player, bool playerPresent, bool playerCanAttack)
{
    Initialize();
    m_Player = player;
    m_PlayerPresent = playerPresent;
    m_PlayerCanAttack = playerCanAttack;
    // Fixed-size substeps keep combat and navigation stable while preserving ordinary elapsed time.
    float remaining = std::clamp(dt, 0.0f, 1.0f);
    while (remaining > 0)
    {
        const float step = std::min(0.05f, remaining);
        remaining -= step;
        m_Time += step;
        m_Grace = std::max(0.0f, m_Grace - step);
        m_PlayerAssaultTimer = std::max(0.0f, m_PlayerAssaultTimer - step);
        if (m_PlayerAssaultTimer <= 0)
        {
            m_PlayerAssaultTarget = 0;
        }
        m_PlayerCombatTimer = std::max(0.0f, m_PlayerCombatTimer - step);
        m_PlayerCooldown = std::max(0.0f, m_PlayerCooldown - step);
        m_Scene.Update(ActorPhase::Enemy, step);
        m_Scene.Update(ActorPhase::Hazard, step);
        UpdatePlayerBow(step);
        m_Scene.Update(ActorPhase::Projectile, step);
        m_Scene.Update(ActorPhase::Pickup, step);
        m_PlayerNeedTimer += step;
        if (m_PlayerNeedTimer >= 5)
        {
            m_PlayerNeedTimer -= 5;
            if (m_PlayerPresent && m_PlayerHp > 0 && ActorDistance(m_Player, Village) < 5 &&
                m_PlayerWanted < 20)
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
    s.flash = std::max(0.0f, s.flash - dt);
    s.perceptionTimer -= dt;
    s.decisionTimer -= dt;
    s.needTimer -= dt;
    if (s.perceptionTimer <= 0)
    {
        s.perceptionTimer += 0.35f;
        Perceive(npc);
    }
    if (s.decisionTimer <= 0)
    {
        s.decisionTimer += 1.5f;
        Decide(npc);
    }
    if (s.needTimer <= 0)
    {
        s.needTimer += 5;
        Need(npc);
    }
    Act(npc, dt);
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
        if (target == PlayerTarget)
        {
            HurtPlayer(animal.Id(), animal.spirit ? 13 : 7);
        }
        else if (auto* npc = Npc(target))
        {
            HurtNpc(*npc, animal.Id(), animal.spirit ? 13 : 7);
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
            "회 / 사망 " + std::to_string(m_Kills) + "명",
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

void LivingWorld::RespawnPlayer()
{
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
