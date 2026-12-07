#include "stdafx.h"
#include "GameplayActors.h"
#include "GameplayWorld.h"
#include "SceneView.h"
#include "GamePalette.h"
#include <algorithm>
#include <cmath>

using namespace GamePalette;

PlayerActor::PlayerActor(GameplayWorld& world)
    : Actor("Player"),
      m_World(world)
{
    phase = ActorPhase::Player;
    sortOrder = 30;
}

void PlayerActor::SetInput(const std::array<bool, 256>& keys)
{
    m_Keys = keys;
}

void PlayerActor::Update(float dt)
{
    stats.invulnerability = std::max(0.0f, stats.invulnerability - dt);
    stats.magnetTimer = std::max(0.0f, stats.magnetTimer - dt);
    stats.fireTimer = std::max(0.0f, stats.fireTimer - dt);
    const float sx = (m_Keys['d'] ? 1.0f : 0) - (m_Keys['a'] ? 1.0f : 0);
    const float sy = (m_Keys['s'] ? 1.0f : 0) - (m_Keys['w'] ? 1.0f : 0);
    const auto startPosition = WorldPosition();
    const float length = std::hypot(sx + sy, sy - sx);
    if (length > 0)
    {
        const float speed = stats.MoveSpeed() * (m_Keys[' '] ? 1.5f : 1.0f);
        const ActorPosition before = WorldPosition();
        ActorPosition position = before;
        m_World.Navigation().Move(
            position,
            {(sx + sy) / length * speed * dt, (sy - sx) / length * speed * dt},
            NavigationMap::PlayerRadius);
        SetWorldPosition(position);
        const float travelled = ActorDistance(before, position);
        stats.distance += travelled;
        if (m_Keys[' '])
        {
            stats.running += travelled;
        }
    }
    const auto endPosition = WorldPosition();
    const bool moving = ActorDistance(startPosition, endPosition) > 0.000001f;
    const std::string clip = moving ? (m_Keys[' '] ? "run" : "walk") : "idle";
    if (moving)
    {
        m_VisualYaw = std::atan2(static_cast<float>(endPosition.x - startPosition.x),
                                 static_cast<float>(endPosition.y - startPosition.y));
    }
    if (clip != m_VisualClip)
    {
        m_VisualClip = clip;
        m_AnimationTime = 0;
    }
    else
    {
        m_AnimationTime += dt;
    }
    if (!moving && bow.Active())
    {
        m_VisualYaw = bow.yaw;
    }
}

void PlayerActor::Damage(float damage)
{
    if (stats.invulnerability > 0 || !m_World.CombatActive())
    {
        return;
    }
    stats.health = std::max(0.0f, stats.health - damage);
    stats.invulnerability = 0.85f;
    m_World.AddText(WorldPosition(), "-" + std::to_string(static_cast<int>(damage)), HealthColor);
    if (stats.health <= 0)
    {
        m_World.Fail();
    }
}

WeaponActor::WeaponActor(GameplayWorld& world)
    : Actor("Auto ranged weapon"),
      m_World(world)
{
    phase = ActorPhase::Weapon;
}

void WeaponActor::Update(float dt)
{
    auto& player = m_World.Player();
    player.target = 0;
    if (!m_World.CombatActive())
    {
        return;
    }
    const ActorPosition origin = WorldPosition();
    const auto* target = player.FindBowTarget(player.stats.AttackRange());
    player.target = target ? target->Id() : 0;
    const auto aim = target ? target->WorldPosition() : origin;
    if (!player.bow.Update(dt,
                           player.target,
                           origin,
                           aim,
                           player.Facing(),
                           player.stats.Cooldown(),
                           player.stats.fireTimer))
    {
        return;
    }
    const auto direction = player.bow.Direction();
    // Fired projectiles belong to the world, so subsequent player movement cannot drag them.
    m_World.Scene().Spawn<ProjectileActor>(m_World.DynamicRoot(),
                                           m_World,
                                           player.bow.Muzzle(origin),
                                           ActorPosition{direction.x * 14, direction.y * 14},
                                           player.stats.AttackRange() - player.bow.reach,
                                           player.stats.Damage(),
                                           ProjectileKind::Arrow);
    player.stats.fireTimer = player.stats.Cooldown();
}

EnemyActor* PlayerActor::FindBowTarget(float range) const
{
    const ActorPosition origin = WorldPosition();
    EnemyActor* target = nullptr;
    float best = range;
    for (auto* enemy : m_World.Scene().Actors<EnemyActor>())
    {
        const float distance = ActorDistance(origin, enemy->WorldPosition());
        const bool locked = bow.target == enemy->Id() && !bow.released;
        if (enemy->health > 0 && distance <= range && (locked || distance <= best) &&
            m_World.Navigation().LineOfSight(origin, enemy->WorldPosition()))
        {
            best = distance;
            target = enemy;
            if (locked)
            {
                break;
            }
        }
    }
    return target;
}

bool PlayerActor::CastFireArrow()
{
    if (!m_World.CombatActive())
    {
        return false;
    }
    const auto origin = WorldPosition();
    const float range = stats.AttackRange() + FireArrow::ExtraRange;
    const auto* target = FindBowTarget(range);
    const auto aim =
        target ? target->WorldPosition()
               : ActorPosition{origin.x + std::sin(m_VisualYaw), origin.y + std::cos(m_VisualYaw)};
    bow.Release(origin, aim, m_VisualYaw);
    const auto muzzle = bow.Muzzle(origin);
    const bool clear = m_World.Navigation().LineOfSight(origin, muzzle);
    const auto direction = bow.Direction();
    m_World.Scene().Spawn<ProjectileActor>(m_World.DynamicRoot(),
                                           m_World,
                                           clear ? muzzle : origin,
                                           ActorPosition{direction.x * 14, direction.y * 14},
                                           range - (clear ? bow.reach : 0),
                                           stats.Damage() * FireArrow::DamageMultiplier,
                                           ProjectileKind::FireArrow);
    return true;
}

void PlayerActor::GainXp(int amount)
{
    if (stats.level >= PlayerProgression::MaxLevel)
    {
        return;
    }
    stats.xp += amount;
    while (stats.level < PlayerProgression::MaxLevel && stats.xp >= stats.NextLevelXp())
    {
        stats.xp -= stats.NextLevelXp();
        ++stats.level;
        stats.health = std::min(stats.MaxHealth(), stats.health + 25.0f);
        stats.fireTimer = std::min(stats.fireTimer, stats.Cooldown());
        m_World.AddText(WorldPosition(), "레벨 상승!", Gold);
        m_World.Message(
            "레벨 상승: 공격력·최대 체력·사거리 증가 / 발사 대기시간 감소 / 체력 일부 회복");
    }
    if (stats.level == PlayerProgression::MaxLevel)
    {
        stats.xp = 0;
    }
}

void PlayerActor::Collect(DropKind kind)
{
    ++stats.collected[static_cast<int>(kind)];
    switch (kind)
    {
        case DropKind::Upgrade:
            if (stats.weapon < PlayerProgression::MaxWeapon)
            {
                ++stats.weapon;
                stats.fireTimer = std::min(stats.fireTimer, stats.Cooldown());
            }
            else
            {
                GainXp(16);
            }
            break;
        case DropKind::Heal:
            stats.health = std::min(stats.MaxHealth(), stats.health + 30 + stats.level * 3.0f);
            break;
        case DropKind::Soul:
            GainXp(18);
            break;
        case DropKind::Magnet:
            stats.magnetTimer = 10;
            break;
    }
    m_World.AddText(WorldPosition(), DropName(kind), DropColor(kind));
    if (stats.collected[static_cast<int>(kind)] == 1)
    {
        const char* lessons[] = {
            "무기 강화석: 공격력 +4, 발사 대기시간 감소. 가까이 가면 자동으로 얻습니다.",
            "회복 약초: 체력을 회복합니다. 체력이 가득 차면 바닥에 남아 기다립니다.",
            "영혼석: 경험치 +18. 레벨이 오르면 더 빠르고 강하게 발사합니다.",
            "인력 부적: 10초 동안 12타일 안의 아이템을 끌어당깁니다."};
        m_World.Message(lessons[static_cast<int>(kind)]);
    }
}

void PlayerActor::Draw(const SceneView& view) const
{

    auto& r = view.renderer;
    const Point p = view.Project(WorldPosition());
    const float z = (view.zoom * WorldScale());
    const ModelMath::Vec4 tint = stats.invulnerability > 0 && std::sin(view.time * 35) > 0
                                     ? ModelMath::Vec4{1.5f, 1.5f, 1.5f, 1}
                                     : ModelMath::Vec4{1, 1, 1, 1};
    const float yaw = bow.Active() ? bow.yaw : m_VisualYaw;
    const float scale = BowMotion::ModelScale * WorldScale();
    BowHands hands;
    if (r.Appearance("__player__",
                     "",
                     view.ModelAt(WorldPosition(), 0, scale, yaw),
                     m_VisualClip,
                     m_AnimationTime,
                     tint,
                     &bow,
                     &hands))
    {
        DrawHeldBow(view, WorldPosition(), 0, scale, yaw, bow, hands);
        return;
    }
    r.Ellipse(p.x, p.y + 3 * z, 13 * z, 6 * z, {0.02f, 0.03f, 0.04f, 0.5f});
    const Color cloak = stats.invulnerability > 0 && std::sin(view.time * 35) > 0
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
    DrawHeldBow(view, WorldPosition(), 0, scale, yaw, bow, hands);
}
