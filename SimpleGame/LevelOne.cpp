#include "stdafx.h"
#include "LevelOne.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <queue>
#include <sstream>

namespace
{
    const Color Panel{0.045f, 0.067f, 0.078f, 0.96f};
    const Color Gold{0.95f, 0.73f, 0.39f, 1};
    const Color Pale{0.88f, 0.88f, 0.81f, 1};
    const Color Muted{0.57f, 0.66f, 0.63f, 1};
    const Color HealthColor{0.82f, 0.28f, 0.24f, 1};
    constexpr float Pi = 3.14159265f;
    constexpr int NeighborX[] = {1, -1, 0, 0};
    constexpr int NeighborY[] = {0, 0, 1, -1};
} // namespace

LevelOne::LevelOne(Renderer& renderer)
    : m_Renderer(renderer)
{
}

LevelOne::State LevelOne::GetState() const
{
    return m_State;
}

bool LevelOne::Active() const
{
    return m_State != State::Dormant;
}

double LevelOne::DistanceTravelled() const
{
    return m_Stats.distance;
}

double LevelOne::RunningDistance() const
{
    return m_Stats.running;
}

void LevelOne::Start()
{
    // Each expedition gets a fresh map; keep the seed visible for reporting a layout.
    m_Seed = static_cast<std::uint32_t>(
        std::chrono::high_resolution_clock::now().time_since_epoch().count());
    m_Random.seed(m_Seed);
    m_Player = {};
    m_Camera = {};
    m_Stats = {};
    m_Enemies.clear();
    m_Projectiles.clear();
    m_Drops.clear();
    m_Warnings.clear();
    m_Text.clear();
    m_NextEnemy = 1;
    m_Target = 0;
    m_Time = 0;
    m_SpawnTimer = 3;
    m_FlowTimer = 0;
    m_BossTimer = 2;
    m_PhaseTwo = false;
    m_State = State::Farming;
    m_Zoom = 1;
    GenerateMap();
    Message("첫 파밍: 적에게 다가가면 자동 발사합니다. 사거리 원을 유지하며 움직이세요.");
}

void LevelOne::Stop()
{
    m_State = State::Dormant;
}

int LevelOne::Index(int x, int y)
{
    return (y + Radius) * Side + x + Radius;
}

LevelOne::Position LevelOne::CellPosition(int index)
{
    return {static_cast<float>(index % Side - Radius), static_cast<float>(index / Side - Radius)};
}

float LevelOne::Distance(Position a, Position b)
{
    return std::hypot(a.x - b.x, a.y - b.y);
}

bool LevelOne::Floor(int x, int y) const
{
    if (std::abs(x) >= Radius || std::abs(y) >= Radius)
    {
        return false;
    }
    const auto kind = m_Map[Index(x, y)].terrain;
    return kind == Terrain::Grass || kind == Terrain::Path;
}

bool LevelOne::Walkable(Position position, float radius) const
{
    for (float x : {-radius, radius})
    {
        for (float y : {-radius, radius})
        {
            if (!Floor(static_cast<int>(std::floor(position.x + x + 0.5f)),
                       static_cast<int>(std::floor(position.y + y + 0.5f))))
            {
                return false;
            }
        }
    }
    return true;
}

bool LevelOne::LineOfSight(Position start, Position end, float radius) const
{
    const int steps = std::max(1, static_cast<int>(std::ceil(Distance(start, end) / 0.15f)));
    for (int i = 1; i <= steps; ++i)
    {
        const float t = static_cast<float>(i) / steps;
        if (!Walkable({start.x + (end.x - start.x) * t, start.y + (end.y - start.y) * t}, radius))
        {
            return false;
        }
    }
    return true;
}

void LevelOne::Move(Position& position, Position delta, float radius)
{
    const int steps =
        std::max(1, static_cast<int>(std::ceil(std::hypot(delta.x, delta.y) / 0.12f)));
    for (int i = 0; i < steps; ++i)
    {
        if (Walkable({position.x + delta.x / steps, position.y}, radius))
        {
            position.x += delta.x / steps;
        }
        if (Walkable({position.x, position.y + delta.y / steps}, radius))
        {
            position.y += delta.y / steps;
        }
    }
}

std::array<int, LevelOne::Side * LevelOne::Side> LevelOne::Flood(Position source) const
{
    std::array<int, Side * Side> distances;
    distances.fill(-1);
    const int x = static_cast<int>(std::floor(source.x + 0.5f));
    const int y = static_cast<int>(std::floor(source.y + 0.5f));
    if (!Floor(x, y))
    {
        return distances;
    }
    std::queue<int> pending;
    pending.push(Index(x, y));
    distances[Index(x, y)] = 0;
    while (!pending.empty())
    {
        const int current = pending.front();
        pending.pop();
        const Position cell = CellPosition(current);
        for (int n = 0; n < 4; ++n)
        {
            const int nx = static_cast<int>(cell.x) + NeighborX[n];
            const int ny = static_cast<int>(cell.y) + NeighborY[n];
            if (Floor(nx, ny) && distances[Index(nx, ny)] < 0)
            {
                distances[Index(nx, ny)] = distances[current] + 1;
                pending.push(Index(nx, ny));
            }
        }
    }
    return distances;
}

void LevelOne::Carve(int x, int y, int radius)
{
    for (int oy = -radius; oy <= radius; ++oy)
    {
        for (int ox = -radius; ox <= radius; ++ox)
        {
            if (std::abs(x + ox) < Radius && std::abs(y + oy) < Radius)
            {
                m_Map[Index(x + ox, y + oy)].terrain = Terrain::Path;
            }
        }
    }
}

void LevelOne::GenerateMap()
{
    for (int y = -Radius; y <= Radius; ++y)
    {
        for (int x = -Radius; x <= Radius; ++x)
        {
            Tile& tile = m_Map[Index(x, y)];
            tile.variation = m_Random();
            const unsigned roll = m_Random() % 100;
            tile.terrain = roll < 9    ? Terrain::Water
                           : roll < 19 ? Terrain::Tree
                           : roll < 25 ? Terrain::Rock
                                       : Terrain::Grass;
            if (std::abs(x) == Radius || std::abs(y) == Radius)
            {
                tile.terrain = Terrain::Rock;
            }
        }
    }
    const int bx = m_Random() % 2 ? 14 : -14;
    const int by = m_Random() % 2 ? 14 : -14;
    m_BossPosition = {static_cast<float>(bx), static_cast<float>(by)};

    // Guaranteed three-tile-wide spine, open start, and roomy boss arena.
    for (int x = std::min(0, bx); x <= std::max(0, bx); ++x)
    {
        Carve(x, 0, 1);
    }
    for (int y = std::min(0, by); y <= std::max(0, by); ++y)
    {
        Carve(bx, y, 1);
    }
    Carve(0, 0, 3);
    Carve(bx, by, 4);

    // Runtime connectivity construction, not a test: discard isolated walkable pockets.
    m_Flow = Flood({0, 0});
    m_SpawnCells.clear();
    for (int i = 0; i < Side * Side; ++i)
    {
        if (m_Flow[i] >= 0)
        {
            m_SpawnCells.push_back(CellPosition(i));
        }
        else if (m_Map[i].terrain == Terrain::Grass || m_Map[i].terrain == Terrain::Path)
        {
            m_Map[i].terrain = Terrain::Rock;
        }
    }
}

float LevelOne::MaxHealth() const
{
    return 100.0f + (m_Stats.level - 1) * 15.0f;
}

float LevelOne::Damage() const
{
    return 12.0f + (m_Stats.level - 1) * 3.0f + m_Stats.weapon * 4.0f;
}

float LevelOne::Cooldown() const
{
    const float levelMultiplier = std::pow(0.91f, static_cast<float>(m_Stats.level - 1));
    const float weaponMultiplier = std::pow(0.96f, static_cast<float>(m_Stats.weapon));
    const float cooldown = 0.85f * levelMultiplier * weaponMultiplier;

    return std::max(0.22f, cooldown);
}

float LevelOne::AttackRange() const
{
    return std::min(9.0f, 6.0f + (m_Stats.level - 1) * 0.15f);
}

float LevelOne::MoveSpeed() const
{
    return 2.8f + std::min(0.5f, (m_Stats.level - 1) * 0.035f);
}

float LevelOne::PickupRange() const
{
    return m_Stats.magnetTimer > 0 ? 12.0f : 1.2f + std::min(0.8f, (m_Stats.level - 1) * 0.05f);
}

int LevelOne::NextLevelXp() const
{
    return 18 + (m_Stats.level - 1) * 12;
}

void LevelOne::Message(const std::string& text)
{
    m_Message = text;
    m_MessageTimer = 6;
}

void LevelOne::AddText(Position position, const std::string& text, Color color)
{
    if (m_Text.size() < 48)
    {
        m_Text.push_back({position, text, color, 1.1f});
    }
}

void LevelOne::GainXp(int amount)
{
    if (m_Stats.level >= MaxLevel)
    {
        return;
    }
    m_Stats.xp += amount;
    while (m_Stats.level < MaxLevel && m_Stats.xp >= NextLevelXp())
    {
        m_Stats.xp -= NextLevelXp();
        ++m_Stats.level;
        m_Stats.health = std::min(MaxHealth(), m_Stats.health + 25.0f);
        m_Stats.fireTimer = std::min(m_Stats.fireTimer, Cooldown());
        AddText(m_Player, "레벨 상승!", Gold);
        Message("레벨 상승: 공격력·최대 체력·사거리 증가 / 발사 대기시간 감소 / 체력 일부 회복");
    }
    if (m_Stats.level == MaxLevel)
    {
        m_Stats.xp = 0;
    }
}

void LevelOne::DamagePlayer(float damage)
{
    if (m_Stats.invulnerability > 0 || m_State == State::Cleared || m_State == State::Defeated)
    {
        return;
    }
    m_Stats.health = std::max(0.0f, m_Stats.health - damage);
    m_Stats.invulnerability = 0.85f;
    AddText(m_Player, "-" + std::to_string(static_cast<int>(damage)), HealthColor);
    if (m_Stats.health <= 0)
    {
        m_State = State::Defeated;
    }
}

void LevelOne::SpawnEnemy()
{
    if (m_Enemies.size() >= MaxEnemies || m_Drops.size() >= MaxDrops - 4 || m_SpawnCells.empty())
    {
        return;
    }
    std::vector<Position> candidates;
    for (Position cell : m_SpawnCells)
    {
        const float distance = Distance(cell, m_Player);
        if (distance >= 7 && distance <= 11 && Distance(cell, {0, 0}) > 4 &&
            Distance(cell, m_BossPosition) > 2 && Walkable(cell, 0.28f))
        {
            bool occupied = false;
            for (const auto& enemy : m_Enemies)
            {
                occupied = occupied || Distance(cell, enemy.position) < 1;
            }
            if (!occupied)
            {
                candidates.push_back(cell);
            }
        }
    }
    if (candidates.empty())
    {
        return;
    }
    Enemy enemy;
    enemy.id = m_NextEnemy++;
    enemy.position = candidates[m_Random() % candidates.size()];
    enemy.variant = static_cast<int>(m_Random() % 3);
    enemy.maximumHealth = enemy.variant == 2 ? 54.0f : enemy.variant == 1 ? 23.0f : 32.0f;
    enemy.health = enemy.maximumHealth;
    enemy.speed = enemy.variant == 1 ? 1.65f : enemy.variant == 2 ? 0.85f : 1.15f;
    enemy.damage = enemy.variant == 2 ? 15.0f : 9.0f;
    m_Enemies.push_back(enemy);
}

void LevelOne::WakeBoss()
{
    Enemy boss;
    boss.id = m_NextEnemy++;
    boss.position = m_BossPosition;
    boss.maximumHealth = 560;
    boss.health = boss.maximumHealth;
    boss.damage = 22;
    boss.radius = 0.8f;
    boss.boss = true;
    m_Enemies.push_back(boss);
    m_State = State::Boss;
    m_BossTimer = 2.0f;
    Message("폐허의 수문장이 깨어났습니다. 지도에 표시된 붉은 제단으로 향하세요.");
}

void LevelOne::UpdateEnemies(float dt)
{
    m_FlowTimer -= dt;
    if (m_FlowTimer <= 0)
    {
        m_Flow = Flood(m_Player);
        m_FlowTimer = 0.20f;
    }
    for (auto& enemy : m_Enemies)
    {
        enemy.flash = std::max(0.0f, enemy.flash - dt);
        if (enemy.health <= 0)
        {
            continue;
        }
        if (!enemy.boss)
        {
            Position target = m_Player;
            if (!LineOfSight(enemy.position, m_Player, 0.24f))
            {
                if (!enemy.hasWaypoint || Distance(enemy.position, enemy.waypoint) < 0.04f)
                {
                    const int x = static_cast<int>(std::floor(enemy.position.x + 0.5f));
                    const int y = static_cast<int>(std::floor(enemy.position.y + 0.5f));
                    int best = m_Flow[Index(x, y)];
                    enemy.waypoint = {static_cast<float>(x), static_cast<float>(y)};
                    // Retain the waypoint across frames; otherwise the actor would oscillate at corners.
                    if (Distance(enemy.position, enemy.waypoint) < 0.08f)
                    {
                        for (int n = 0; n < 4; ++n)
                        {
                            const int nx = x + NeighborX[n];
                            const int ny = y + NeighborY[n];
                            if (Floor(nx, ny))
                            {
                                const int distance = m_Flow[Index(nx, ny)];
                                if (distance >= 0 && (best < 0 || distance < best))
                                {
                                    best = distance;
                                    enemy.waypoint = {static_cast<float>(nx),
                                                      static_cast<float>(ny)};
                                }
                            }
                        }
                    }
                    enemy.hasWaypoint = true;
                }
                target = enemy.waypoint;
            }
            else
            {
                enemy.hasWaypoint = false;
            }
            const float length = Distance(enemy.position, target);
            if (length > 0.001f)
            {
                const float step = std::min(enemy.speed * dt, length);
                Move(enemy.position,
                     {(target.x - enemy.position.x) / length * step,
                      (target.y - enemy.position.y) / length * step},
                     0.22f);
            }
        }
        if (Distance(enemy.position, m_Player) < enemy.radius + PlayerRadius + 0.08f)
        {
            DamagePlayer(enemy.damage);
        }
    }
}

void LevelOne::UpdateBoss(float dt)
{
    if (m_State != State::Boss)
    {
        return;
    }
    auto boss = std::find_if(m_Enemies.begin(),
                             m_Enemies.end(),
                             [](const Enemy& enemy)
                             {
                                 return enemy.boss && enemy.health > 0;
                             });
    if (boss == m_Enemies.end() || Distance(m_Player, boss->position) > 11)
    {
        return;
    }
    const bool enraged = boss->health < boss->maximumHealth * 0.5f;
    if (enraged && !m_PhaseTwo)
    {
        m_PhaseTwo = true;
        Message("수문장이 격노합니다! 붉은 예고 원과 퍼지는 영혼탄을 피하세요.");
    }
    m_BossTimer -= dt;
    if (m_BossTimer <= 0)
    {
        m_Warnings.push_back({m_Player, 1.25f, enraged ? 2.0f : 1.7f, enraged ? 27.0f : 21.0f});
        if (enraged)
        {
            for (int i = 0; i < 8; ++i)
            {
                const float angle = i * Pi / 4 + m_Time * 0.13f;
                m_Projectiles.push_back({boss->position,
                                         {std::cos(angle) * 3.0f, std::sin(angle) * 3.0f},
                                         10,
                                         13,
                                         true});
            }
        }
        m_BossTimer = enraged ? 2.7f : 3.6f;
    }
}

void LevelOne::Fire()
{
    m_Target = 0;
    if (m_State == State::Cleared)
    {
        return;
    }
    const Enemy* target = nullptr;
    float best = AttackRange();
    for (const auto& enemy : m_Enemies)
    {
        const float distance = Distance(m_Player, enemy.position);
        if (enemy.health > 0 && distance <= best && LineOfSight(m_Player, enemy.position))
        {
            best = distance;
            target = &enemy;
        }
    }
    if (!target)
    {
        return;
    }
    m_Target = target->id;
    if (m_Stats.fireTimer > 0)
    {
        return;
    }
    const float length = std::max(0.01f, best);
    const Position direction = best < 0.01f ? Position{1, 0}
                                            : Position{(target->position.x - m_Player.x) / length,
                                                       (target->position.y - m_Player.y) / length};
    m_Projectiles.push_back(
        {m_Player, {direction.x * 14, direction.y * 14}, AttackRange(), Damage(), false});
    m_Stats.fireTimer = Cooldown();
}

void LevelOne::UpdateProjectiles(float dt)
{
    for (auto& shot : m_Projectiles)
    {
        const float speed = std::hypot(shot.velocity.x, shot.velocity.y);
        const float travel = std::min(shot.remainingRange, speed * dt);
        const int steps = std::max(1, static_cast<int>(std::ceil(travel / 0.10f)));
        for (int step = 0; step < steps && shot.remainingRange > 0; ++step)
        {
            const float length = travel / steps;
            shot.position.x += shot.velocity.x / speed * length;
            shot.position.y += shot.velocity.y / speed * length;
            shot.remainingRange -= length;
            if (!Walkable(shot.position, 0.04f))
            {
                shot.remainingRange = 0;
                break;
            }
            if (shot.hostile)
            {
                if (Distance(shot.position, m_Player) < PlayerRadius + 0.16f)
                {
                    DamagePlayer(shot.damage);
                    shot.remainingRange = 0;
                }
            }
            else
            {
                for (auto& enemy : m_Enemies)
                {
                    if (enemy.health > 0 &&
                        Distance(shot.position, enemy.position) < enemy.radius + 0.12f)
                    {
                        enemy.health -= shot.damage;
                        enemy.flash = 0.12f;
                        shot.remainingRange = 0;
                        AddText(
                            enemy.position, std::to_string(static_cast<int>(shot.damage)), Gold);
                        break;
                    }
                }
            }
        }
    }
    m_Projectiles.erase(std::remove_if(m_Projectiles.begin(),
                                       m_Projectiles.end(),
                                       [](const Projectile& shot)
                                       {
                                           return shot.remainingRange <= 0.001f;
                                       }),
                        m_Projectiles.end());

    bool bossKilled = false;
    for (const auto& enemy : m_Enemies)
    {
        if (enemy.health > 0)
        {
            continue;
        }
        if (enemy.boss)
        {
            bossKilled = true;
            GainXp(100);
            Collect(DropKind::Upgrade);
        }
        else
        {
            ++m_Stats.kills;
            GainXp(8);
            // First four drops teach every item; later drops use a weighted table.
            const unsigned roll = m_Random() % 100;
            DropKind kind = roll < 22   ? DropKind::Upgrade
                            : roll < 45 ? DropKind::Heal
                            : roll < 85 ? DropKind::Soul
                                        : DropKind::Magnet;
            if (m_Stats.kills <= 4)
            {
                kind = static_cast<DropKind>(m_Stats.kills - 1);
            }
            m_Drops.push_back({enemy.position, kind});
        }
    }
    m_Enemies.erase(std::remove_if(m_Enemies.begin(),
                                   m_Enemies.end(),
                                   [](const Enemy& enemy)
                                   {
                                       return enemy.health <= 0;
                                   }),
                    m_Enemies.end());

    // A simultaneous lethal hit is a defeat, not a resurrecting victory.
    if (bossKilled && m_State != State::Defeated)
    {
        m_State = State::Cleared;
        m_Enemies.clear();
        m_Projectiles.clear();
        m_Warnings.clear();
        m_Stats.health = MaxHealth();
        m_Stats.magnetTimer = 20;
        Message("레벨 1 클리어! 수문장을 쓰러뜨렸습니다. 남은 보상을 줍고 T로 마을에 돌아가세요.");
    }
    else if (m_State == State::Farming && m_Stats.kills >= BossRequirement)
    {
        WakeBoss();
    }
}

const char* LevelOne::DropName(DropKind kind)
{
    switch (kind)
    {
        case DropKind::Upgrade:
            return "무기 강화석";
        case DropKind::Heal:
            return "회복 약초";
        case DropKind::Soul:
            return "영혼석";
        default:
            return "인력 부적";
    }
}

Color LevelOne::DropColor(DropKind kind)
{
    switch (kind)
    {
        case DropKind::Upgrade:
            return {1.0f, 0.66f, 0.23f, 1, 1.4f};
        case DropKind::Heal:
            return {0.46f, 0.92f, 0.49f, 1, 1.4f};
        case DropKind::Soul:
            return {0.35f, 0.78f, 1.0f, 1, 1.8f};
        default:
            return {0.80f, 0.47f, 1.0f, 1, 1.6f};
    }
}

void LevelOne::Collect(DropKind kind)
{
    ++m_Stats.collected[static_cast<int>(kind)];
    switch (kind)
    {
        case DropKind::Upgrade:
            if (m_Stats.weapon < MaxWeapon)
            {
                ++m_Stats.weapon;
                m_Stats.fireTimer = std::min(m_Stats.fireTimer, Cooldown());
            }
            else
            {
                GainXp(16);
            }
            break;
        case DropKind::Heal:
            m_Stats.health = std::min(MaxHealth(), m_Stats.health + 30 + m_Stats.level * 3.0f);
            break;
        case DropKind::Soul:
            GainXp(18);
            break;
        case DropKind::Magnet:
            m_Stats.magnetTimer = 10;
            break;
    }
    AddText(m_Player, DropName(kind), DropColor(kind));
    if (m_Stats.collected[static_cast<int>(kind)] == 1)
    {
        const char* lessons[] = {
            "무기 강화석: 공격력 +4, 발사 대기시간 감소. 가까이 가면 자동으로 얻습니다.",
            "회복 약초: 체력을 회복합니다. 체력이 가득 차면 바닥에 남아 기다립니다.",
            "영혼석: 경험치 +18. 레벨이 오르면 더 빠르고 강하게 발사합니다.",
            "인력 부적: 10초 동안 12타일 안의 아이템을 끌어당깁니다."};
        Message(lessons[static_cast<int>(kind)]);
    }
}

void LevelOne::UpdateDrops(float dt)
{
    for (auto it = m_Drops.begin(); it != m_Drops.end();)
    {
        const float distance = Distance(it->position, m_Player);
        if (it->kind == DropKind::Heal && m_Stats.health >= MaxHealth())
        {
            ++it;
            continue;
        }
        if (distance <= PickupRange())
        {
            const float step = std::min(distance, dt * (m_Stats.magnetTimer > 0 ? 14.0f : 6.0f));
            if (distance > 0.001f)
            {
                // Magnet attraction intentionally passes obstacles; drops originate on reachable floor.
                it->position.x += (m_Player.x - it->position.x) / distance * step;
                it->position.y += (m_Player.y - it->position.y) / distance * step;
            }
            if (Distance(it->position, m_Player) <= 0.30f)
            {
                const DropKind kind = it->kind;
                it = m_Drops.erase(it);
                Collect(kind);
                continue;
            }
        }
        ++it;
    }
}

void LevelOne::Update(float dt, const std::array<bool, 256>& keys)
{
    if (m_State == State::Dormant || m_State == State::Leaving || m_State == State::Defeated)
    {
        return;
    }
    dt = std::clamp(dt, 0.0f, 0.05f);
    m_Time += dt;
    m_MessageTimer = std::max(0.0f, m_MessageTimer - dt);
    m_Stats.invulnerability = std::max(0.0f, m_Stats.invulnerability - dt);
    m_Stats.magnetTimer = std::max(0.0f, m_Stats.magnetTimer - dt);
    m_Stats.fireTimer = std::max(0.0f, m_Stats.fireTimer - dt);
    for (auto& text : m_Text)
    {
        text.remaining -= dt;
    }
    m_Text.erase(std::remove_if(m_Text.begin(),
                                m_Text.end(),
                                [](const FloatingText& text)
                                {
                                    return text.remaining <= 0;
                                }),
                 m_Text.end());

    const float sx = (keys['d'] ? 1.0f : 0) - (keys['a'] ? 1.0f : 0);
    const float sy = (keys['s'] ? 1.0f : 0) - (keys['w'] ? 1.0f : 0);
    const float length = std::hypot(sx + sy, sy - sx);
    if (length > 0)
    {
        const float speed = MoveSpeed() * (keys[' '] ? 1.5f : 1.0f);
        const Position before = m_Player;
        Move(m_Player,
             {(sx + sy) / length * speed * dt, (sy - sx) / length * speed * dt},
             PlayerRadius);
        const float travelled = Distance(before, m_Player);
        m_Stats.distance += travelled;
        if (keys[' '])
        {
            m_Stats.running += travelled;
        }
    }
    const float blend = 1 - std::exp(-8 * dt);
    m_Camera.x += (m_Player.x - m_Camera.x) * blend;
    m_Camera.y += (m_Player.y - m_Camera.y) * blend;

    if (m_State != State::Cleared)
    {
        m_SpawnTimer -= dt;
        if (m_SpawnTimer <= 0)
        {
            SpawnEnemy();
            m_SpawnTimer =
                m_State == State::Boss ? 3.6f : std::max(1.3f, 2.8f - m_Stats.kills * 0.07f);
        }
        UpdateEnemies(dt);
        if (m_State == State::Defeated)
        {
            return;
        }
        UpdateBoss(dt);
        for (auto& warning : m_Warnings)
        {
            warning.timer -= dt;
            if (warning.timer <= 0 &&
                Distance(warning.position, m_Player) < warning.radius + PlayerRadius)
            {
                DamagePlayer(warning.damage);
            }
        }
        m_Warnings.erase(std::remove_if(m_Warnings.begin(),
                                        m_Warnings.end(),
                                        [](const Warning& warning)
                                        {
                                            return warning.timer <= 0;
                                        }),
                         m_Warnings.end());
        if (m_State == State::Defeated)
        {
            return;
        }
        Fire();
        UpdateProjectiles(dt);
    }
    if (m_State != State::Defeated)
    {
        UpdateDrops(dt);
    }
}

void LevelOne::Key(unsigned char key)
{
    if (key == 'c')
    {
        m_MapVisible = !m_MapVisible;
    }
    if (key == 'g')
    {
        m_RangeVisible = !m_RangeVisible;
    }
    if (key == 't')
    {
        if (m_State == State::Cleared || Distance(m_Player, {0, 0}) <= 2)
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

Point LevelOne::Project(Position position, float height) const
{
    const float x = position.x - m_Camera.x;
    const float y = position.y - m_Camera.y;
    return {m_Renderer.Width() * 0.5f + (x - y) * 32 * m_Zoom,
            m_Renderer.Height() * 0.49f + ((x + y) * 16 - height) * m_Zoom};
}

void LevelOne::Ring(Position position, float radius, Color color, float thickness)
{
    for (int i = 0; i < 64; ++i)
    {
        const float a = i * Pi / 32;
        const float b = (i + 1) * Pi / 32;
        const Point p =
            Project({position.x + std::cos(a) * radius, position.y + std::sin(a) * radius}, 1);
        const Point q =
            Project({position.x + std::cos(b) * radius, position.y + std::sin(b) * radius}, 1);
        m_Renderer.Line(p, q, color, thickness);
    }
}

void LevelOne::DrawTile(int x, int y)
{
    const Tile& tile = m_Map[Index(x, y)];
    const Point p = Project({static_cast<float>(x), static_cast<float>(y)});
    if (p.x < -100 || p.x > m_Renderer.Width() + 100 || p.y < -40 ||
        p.y > m_Renderer.Height() + 100)
    {
        return;
    }
    auto& r = m_Renderer;
    const float w = 32 * m_Zoom;
    const float h = 16 * m_Zoom;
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
        const float wave = std::sin(m_Time + tile.variation % 17) * 3 * m_Zoom;
        r.Line({p.x - 9 * m_Zoom, p.y + wave},
               {p.x + 10 * m_Zoom, p.y + wave},
               {0.34f, 0.51f, 0.55f, 0.6f});
    }
    if (m_MapVisible && (x % 8 == 0 || y % 8 == 0))
    {
        r.Line({p.x - w, p.y}, {p.x, p.y + h}, {0.40f, 0.62f, 0.57f, 0.23f});
    }
}

void LevelOne::DrawActor(const Enemy& enemy)
{
    auto& r = m_Renderer;
    const float z = m_Zoom;
    const Point p = Project(enemy.position);
    if (enemy.boss)
    {
        r.Ellipse(p.x, p.y + 5 * z, 29 * z, 12 * z, {0.015f, 0.02f, 0.03f, 0.55f});
        r.Quad({p.x - 18 * z, p.y - 66 * z},
               {p.x + 18 * z, p.y - 66 * z},
               {p.x + 27 * z, p.y},
               {p.x - 27 * z, p.y},
               enemy.flash > 0 ? Pale : Color{0.29f, 0.25f, 0.29f, 1});
        r.Rect(p.x - 17 * z, p.y - 50 * z, 34 * z, 8 * z, {0.62f, 0.26f, 0.20f, 1});
        r.Rect(p.x - 12 * z, p.y - 81 * z, 24 * z, 19 * z, {0.44f, 0.43f, 0.37f, 1});
        r.Rect(p.x - 7 * z, p.y - 73 * z, 14 * z, 4 * z, {1.0f, 0.26f, 0.12f, 1, 4});
        r.Line({p.x + 31 * z, p.y - 72 * z},
               {p.x + 26 * z, p.y + 7 * z},
               {0.55f, 0.52f, 0.42f, 1},
               5 * z);
    }
    else
    {
        const Color body = enemy.variant == 2   ? Color{0.39f, 0.37f, 0.36f, 1}
                           : enemy.variant == 1 ? Color{0.53f, 0.27f, 0.25f, 1}
                                                : Color{0.37f, 0.38f, 0.48f, 1};
        r.Ellipse(p.x, p.y + 3 * z, 12 * z, 5 * z, {0.02f, 0.03f, 0.04f, 0.45f});
        r.Quad({p.x - 7 * z, p.y - 29 * z},
               {p.x + 7 * z, p.y - 29 * z},
               {p.x + 12 * z, p.y},
               {p.x - 12 * z, p.y},
               enemy.flash > 0 ? Pale : body);
        r.Ellipse(p.x, p.y - 32 * z, 7 * z, 7 * z, {0.56f, 0.52f, 0.44f, 1});
        r.Line({p.x - 9 * z, p.y - 18 * z},
               {p.x - 16 * z, p.y + 2 * z},
               {0.60f, 0.51f, 0.40f, 1},
               2 * z);
    }
    if (enemy.health < enemy.maximumHealth && !enemy.boss)
    {
        Bar(p.x - 16 * z, p.y - 49 * z, 32 * z, enemy.health / enemy.maximumHealth, HealthColor);
    }
    if (enemy.id == m_Target)
    {
        const float y = p.y - (enemy.boss ? 94 : 58) * z;
        r.Triangle({p.x - 5 * z, y - 5 * z}, {p.x + 5 * z, y - 5 * z}, {p.x, y + 2 * z}, Gold);
    }
}

void LevelOne::DrawPlayer()
{
    auto& r = m_Renderer;
    const Point p = Project(m_Player);
    const float z = m_Zoom;
    r.Ellipse(p.x, p.y + 3 * z, 13 * z, 6 * z, {0.02f, 0.03f, 0.04f, 0.5f});
    const Color cloak = m_Stats.invulnerability > 0 && std::sin(m_Time * 35) > 0
                            ? Pale
                            : Color{0.77f, 0.65f, 0.42f, 1};
    r.Rect(p.x - 5 * z, p.y - 7 * z, 4 * z, 8 * z, {0.10f, 0.11f, 0.12f, 1});
    r.Rect(p.x + 2 * z, p.y - 7 * z, 4 * z, 8 * z, {0.10f, 0.11f, 0.12f, 1});
    r.Quad({p.x - 6 * z, p.y - 29 * z},
           {p.x + 6 * z, p.y - 29 * z},
           {p.x + 10 * z, p.y - 6 * z},
           {p.x - 10 * z, p.y - 6 * z},
           cloak);
    r.Rect(p.x - 8 * z, p.y - 15 * z, 16 * z, 3 * z, {0.27f, 0.23f, 0.16f, 1});
    r.Ellipse(p.x, p.y - 34 * z, 6 * z, 7 * z, {0.81f, 0.66f, 0.47f, 1});
    r.Rect(p.x - 6 * z, p.y - 41 * z, 12 * z, 5 * z, {0.07f, 0.10f, 0.10f, 1});
    r.Rect(p.x - 2 * z, p.y - 46 * z, 4 * z, 6 * z, {0.07f, 0.10f, 0.10f, 1});
    r.Line({p.x + 10 * z, p.y - 32 * z}, {p.x + 17 * z, p.y - 18 * z}, Gold, 2 * z);
    r.Line({p.x + 17 * z, p.y - 18 * z}, {p.x + 10 * z, p.y - 5 * z}, Gold, 2 * z);
    r.Line({p.x + 10 * z, p.y - 32 * z}, {p.x + 10 * z, p.y - 5 * z}, Pale);
}

void LevelOne::Bar(float x, float y, float width, float ratio, Color color)
{
    m_Renderer.Rect(x, y, width, 6, {0.055f, 0.065f, 0.07f, 0.95f});
    m_Renderer.Rect(x, y, width * std::clamp(ratio, 0.0f, 1.0f), 6, color);
}

void LevelOne::Draw()
{
    auto& r = m_Renderer;
    r.Begin();
    for (int sum = -Radius * 2; sum <= Radius * 2; ++sum)
    {
        for (int x = -Radius; x <= Radius; ++x)
        {
            const int y = sum - x;
            if (y >= -Radius && y <= Radius)
            {
                DrawTile(x, y);
            }
        }
    }
    if (m_RangeVisible && m_State != State::Cleared)
    {
        Ring(m_Player, AttackRange(), {0.84f, 0.74f, 0.46f, 0.34f});
    }
    if (m_Stats.magnetTimer > 0)
    {
        Ring(m_Player, PickupRange(), {0.68f, 0.38f, 0.92f, 0.45f});
    }
    Ring({0, 0}, 2, {0.48f, 0.79f, 0.63f, 0.6f}, 2);
    Ring(m_BossPosition, 3.5f, m_State == State::Farming ? Muted : HealthColor, 2);
    for (const auto& warning : m_Warnings)
    {
        const float progress = 1 - warning.timer / 1.25f;
        Ring(warning.position, warning.radius, {1.0f, 0.22f, 0.10f, 0.95f}, 3);
        Ring(warning.position, warning.radius * progress, {1.0f, 0.46f, 0.16f, 0.85f}, 3);
    }

    struct Object
    {
        Position position;
        int kind;
        std::size_t index;
    };

    std::vector<Object> objects;
    for (int i = 0; i < Side * Side; ++i)
    {
        const Terrain terrain = m_Map[i].terrain;
        if (terrain == Terrain::Tree || terrain == Terrain::Rock)
        {
            objects.push_back(
                {CellPosition(i), terrain == Terrain::Tree ? 0 : 1, static_cast<std::size_t>(i)});
        }
    }
    for (std::size_t i = 0; i < m_Drops.size(); ++i)
    {
        objects.push_back({m_Drops[i].position, 2, i});
    }
    for (std::size_t i = 0; i < m_Enemies.size(); ++i)
    {
        objects.push_back({m_Enemies[i].position, 3, i});
    }
    objects.push_back({m_Player, 4, 0});
    objects.push_back({{-2, 2}, 5, 0});
    if (m_State == State::Farming)
    {
        objects.push_back({m_BossPosition, 6, 0});
    }
    std::stable_sort(objects.begin(),
                     objects.end(),
                     [](const Object& a, const Object& b)
                     {
                         return a.position.x + a.position.y < b.position.x + b.position.y;
                     });
    for (const auto& object : objects)
    {
        const Point p = Project(object.position);
        if (p.x < -100 || p.x > r.Width() + 100 || p.y < -50 || p.y > r.Height() + 150)
        {
            continue;
        }
        const float z = m_Zoom;
        switch (object.kind)
        {
            case 0:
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
            case 1:
                r.Quad({p.x - 18 * z, p.y},
                       {p.x - 7 * z, p.y - 19 * z},
                       {p.x + 13 * z, p.y - 16 * z},
                       {p.x + 20 * z, p.y + 3 * z},
                       {0.32f, 0.37f, 0.35f, 1});
                break;
            case 2:
            {
                const Color color = DropColor(m_Drops[object.index].kind);
                const float y = p.y - 8 * z + std::sin(m_Time * 3 + object.index) * 2 * z;
                r.Quad(
                    {p.x, y - 6 * z}, {p.x + 5 * z, y}, {p.x, y + 6 * z}, {p.x - 5 * z, y}, color);
                break;
            }
            case 3:
                DrawActor(m_Enemies[object.index]);
                break;
            case 4:
                DrawPlayer();
                break;
            case 5:
                r.Line({p.x - 12 * z, p.y},
                       {p.x + 12 * z, p.y + 6 * z},
                       {0.36f, 0.25f, 0.16f, 1},
                       5 * z);
                r.Line({p.x + 12 * z, p.y},
                       {p.x - 12 * z, p.y + 6 * z},
                       {0.28f, 0.20f, 0.14f, 1},
                       5 * z);
                r.Triangle({p.x - 8 * z, p.y},
                           {p.x + std::sin(m_Time * 4) * 3 * z, p.y - 24 * z},
                           {p.x + 8 * z, p.y},
                           {1.0f, 0.54f, 0.17f, 1, 4.5f});
                break;
            default:
                r.Rect(p.x - 18 * z, p.y - 48 * z, 36 * z, 48 * z, {0.34f, 0.35f, 0.32f, 1});
                r.Rect(p.x - 11 * z, p.y - 67 * z, 22 * z, 20 * z, {0.42f, 0.43f, 0.38f, 1});
                break;
        }
    }
    for (const auto& shot : m_Projectiles)
    {
        const Point p = Project(shot.position, 18);
        const Point trail = Project({shot.position.x - shot.velocity.x * 0.022f,
                                     shot.position.y - shot.velocity.y * 0.022f},
                                    18);
        const Color color =
            shot.hostile ? Color{1, 0.22f, 0.14f, 1, 2.8f} : Color{0.54f, 0.85f, 1, 1, 2.6f};
        r.Line(trail, p, color, 3 * m_Zoom);
    }
    r.FinishWorld();
    for (const auto& text : m_Text)
    {
        const Point p = Project(text.position, 50 + (1.1f - text.remaining) * 22);
        if (p.x > 0 && p.x < r.Width() && p.y > 75 && p.y < r.Height() - 96)
        {
            Color color = text.color;
            color.a = std::min(1.0f, text.remaining * 2);
            r.Text(p.x - 12, p.y, text.text, color);
        }
    }
    DrawHud();
    r.Flush();
}

void LevelOne::DrawHud()
{
    auto& r = m_Renderer;
    const float width = static_cast<float>(r.Width());
    const float height = static_cast<float>(r.Height());
    r.Rect(0, 0, width, 78, Panel);
    r.Text(24, 29, "레벨 1 · 잿빛 숲의 첫 수확", Gold, true);
    r.Text(24, 54, "자동 조준 → 처치 → 드랍 수집 → 성장 → 수문장", Muted);
    r.Text(width - 283, 28, "무작위 지형 / 연결된 이동 경로", Pale);
    r.Text(width - 283, 52, "시드 " + std::to_string(m_Seed), Muted);

    r.Rect(20, 94, 248, 212, Panel);
    r.Text(34,
           119,
           "성장 레벨 " + std::to_string(m_Stats.level) + "   무기 +" +
               std::to_string(m_Stats.weapon),
           Gold,
           true);
    r.Text(34,
           144,
           "체력 " + std::to_string(static_cast<int>(m_Stats.health)) + " / " +
               std::to_string(static_cast<int>(MaxHealth())),
           Pale);
    Bar(34, 154, 219, m_Stats.health / MaxHealth(), HealthColor);
    r.Text(34,
           181,
           m_Stats.level == MaxLevel
               ? "최대 레벨"
               : "경험치 " + std::to_string(m_Stats.xp) + " / " + std::to_string(NextLevelXp()),
           Pale);
    Bar(34,
        191,
        219,
        m_Stats.level == MaxLevel ? 1 : static_cast<float>(m_Stats.xp) / NextLevelXp(),
        {0.29f, 0.66f, 0.92f, 1});
    std::ostringstream combat;
    combat << "피해 " << static_cast<int>(Damage()) << " / 발사 " << std::fixed
           << std::setprecision(2) << Cooldown() << "초";
    r.Text(34, 218, combat.str(), Pale);
    std::ostringstream range;
    range << "사거리 " << std::fixed << std::setprecision(1) << AttackRange() << " / 적 "
          << m_Enemies.size();
    r.Text(34, 242, range.str(), Muted);
    r.Text(34,
           270,
           m_Stats.magnetTimer > 0
               ? "자석 효과 " + std::to_string(static_cast<int>(std::ceil(m_Stats.magnetTimer))) +
                     "초"
               : "아이템 가까이에서 자동 습득",
           Pale);
    Bar(34, 286, 219, 1 - m_Stats.fireTimer / Cooldown(), Gold);

    r.Rect(20, 320, 248, 152, Panel);
    r.Text(34, 345, "파밍 도감 · 네 가지 드랍", Gold);
    for (int i = 0; i < 4; ++i)
    {
        const DropKind kind = static_cast<DropKind>(i);
        r.Text(34,
               370 + i * 24.0f,
               std::string(m_Stats.collected[i] ? "[획득] " : "[미획득] ") + DropName(kind),
               m_Stats.collected[i] ? DropColor(kind) : Muted);
    }
    r.Rect(width - 242, 94, 222, 102, Panel);
    r.Text(width - 226,
           120,
           m_State == State::Cleared ? "레벨 1 클리어"
           : m_State == State::Boss  ? "수문장 토벌"
                                     : "파밍 목표",
           Gold,
           true);
    r.Text(width - 226,
           145,
           "일반 적 처치 " + std::to_string(m_Stats.kills) + " / " +
               std::to_string(BossRequirement),
           Pale);
    r.Text(width - 226,
           171,
           m_State == State::Farming ? "15마리 처치 시 보스 각성"
           : m_State == State::Cleared
               ? "T : 마을로 귀환"
               : "붉은 제단까지 " +
                     std::to_string(static_cast<int>(Distance(m_Player, m_BossPosition))) + "타일",
           Muted);

    if (m_MapVisible)
    {
        const float left = width - 226;
        const float top = 216;
        const float scale = 4;
        r.Rect(left - 8, top - 8, Side * scale + 16, Side * scale + 44, Panel);
        for (int i = 0; i < Side * Side; ++i)
        {
            const Position cell = CellPosition(i);
            const Color color = Floor(static_cast<int>(cell.x), static_cast<int>(cell.y))
                                    ? Color{0.24f, 0.39f, 0.32f, 1}
                                    : Color{0.075f, 0.14f, 0.17f, 1};
            r.Rect(left + (cell.x + Radius) * scale,
                   top + (cell.y + Radius) * scale,
                   scale - 0.5f,
                   scale - 0.5f,
                   color);
        }
        r.Rect(left + Radius * scale - 2, top + Radius * scale - 2, 6, 6, {0.40f, 0.89f, 0.64f, 1});
        r.Rect(left + (m_BossPosition.x + Radius) * scale - 2,
               top + (m_BossPosition.y + Radius) * scale - 2,
               7,
               7,
               HealthColor);
        r.Rect(left + (m_Player.x + Radius) * scale - 2,
               top + (m_Player.y + Radius) * scale - 2,
               5,
               5,
               Gold);
        r.Text(left, top + Side * scale + 22, "초록: 야영지 / 빨강: 수문장", Muted);
    }
    for (const auto& enemy : m_Enemies)
    {
        if (enemy.boss)
        {
            const float barWidth = std::max(120.0f, std::min(500.0f, width - 580));
            r.Rect((width - barWidth) * 0.5f - 12, 93, barWidth + 24, 58, Panel);
            r.Text((width - barWidth) * 0.5f,
                   116,
                   m_PhaseTwo ? "폐허의 수문장 · 격노" : "폐허의 수문장",
                   HealthColor,
                   true);
            Bar((width - barWidth) * 0.5f,
                134,
                barWidth,
                enemy.health / enemy.maximumHealth,
                HealthColor);
        }
    }
    r.Rect(0, height - 93, width, 93, Panel);
    r.Text(
        24,
        height - 66,
        "WASD 이동   SPACE 달리기   자동 조준·발사   G 사거리   C 지도   +/- 확대   T 야영지 귀환",
        Pale);
    r.Text(24,
           height - 43,
           "O 후처리   B 블룸   V 비넷   F 가장자리 흐림   [ / ] 노출   0 효과 초기화   ESC 종료",
           Muted);
    r.Text(24,
           height - 20,
           "입장마다 새 파밍 원정 · 원정 성장은 이번 입장에만 유지 · 사망하면 마을에 전승자 생성",
           Muted);
    if (m_MessageTimer > 0 || m_State == State::Cleared)
    {
        const float panelWidth = std::min(width - 40, 950.0f);
        const float left = (width - panelWidth) * 0.5f;
        r.Rect(left, height - 158, panelWidth, 54, Panel);
        r.TextWrapped(left + 14, height - 135, panelWidth - 28, 20, m_Message, Gold);
    }
}
