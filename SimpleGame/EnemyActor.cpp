#include "stdafx.h"
#include "GameplayActors.h"
#include "GameplayWorld.h"
#include "SceneView.h"
#include "GamePalette.h"
#include <algorithm>
#include <cmath>

using namespace GamePalette;

EnemyActor::EnemyActor(GameplayWorld& world, ActorPosition position, int enemyVariant, bool isBoss)
    : Actor(isBoss              ? "Gatekeeper"
            : enemyVariant == 1 ? "늑대"
            : enemyVariant == 2 ? "곰"
                                : "멧돼지"),
      m_World(world)
{
    SetLocalPosition(position);
    phase = ActorPhase::Enemy;
    sortOrder = 20;
    variant = enemyVariant;
    m_ModelRole = variant == 1 ? "wolf" : variant == 2 ? "bear" : "boar";
    boss = isBoss;
    maximumHealth = boss ? 560.0f : variant == 2 ? 54.0f : variant == 1 ? 23.0f : 32.0f;
    health = maximumHealth;
    speed = boss ? 0.0f : variant == 1 ? 1.65f : variant == 2 ? 0.85f : 1.15f;
    damage = boss ? 22.0f : variant == 2 ? 15.0f : 9.0f;
    radius = boss ? 0.8f : 0.32f;
}

void EnemyActor::Update(float dt)
{
    if (!m_World.CombatActive() || health <= 0)
    {
        return;
    }
    flash = std::max(0.0f, flash - dt);
    m_Time += dt;
    const ActorPosition player = m_World.Player().WorldPosition();
    ActorPosition position = WorldPosition();
    const auto before = position;
    auto& map = m_World.Navigation();
    if (!boss)
    {
        m_AttackCooldown = std::max(0.0f, m_AttackCooldown - dt);
        const float reach = radius + NavigationMap::PlayerRadius + .08f;
        const float distance = ActorDistance(position, player);
        if (!m_Strike.target && m_AttackCooldown <= 0 && distance <= reach &&
            map.LineOfSight(position, player))
        {
            m_Strike = {0, m_World.Player().Id()};
            m_AttackCooldown = .85f;
            if (distance > .0001f)
            {
                m_VisualYaw =
                    std::atan2(float(player.x - position.x), float(player.y - position.y));
            }
        }
        if (m_Strike.target)
        {
            m_VisualClip = "animal_strike";
            if (m_Strike.Advance(dt) && distance <= reach && map.LineOfSight(position, player))
            {
                m_World.Player().Damage(damage);
            }
            m_AnimationTime = m_Strike.time;
            return;
        }
        ActorPosition target = player;
        if (!map.LineOfSight(position, player, 0.24f))
        {
            if (!m_HasWaypoint || ActorDistance(position, m_Waypoint) < 0.04f)
            {
                m_Waypoint = map.NextWaypoint(position);
                m_HasWaypoint = true;
            }
            target = m_Waypoint;
        }
        else
        {
            m_HasWaypoint = false;
        }
        const float length = ActorDistance(position, target);
        if (length > 0.001f && (distance > reach || m_HasWaypoint))
        {
            const float step = std::min(speed * dt, length);
            map.Move(
                position,
                {(target.x - position.x) / length * step, (target.y - position.y) / length * step},
                0.22f);
            SetWorldPosition(position);
        }
    }
    if (!boss)
    {
        const bool moving = ActorDistance(before, position) > 0.000001f;
        if (moving)
        {
            m_VisualYaw = std::atan2(static_cast<float>(position.x - before.x),
                                     static_cast<float>(position.y - before.y));
        }
        const std::string next = moving ? (variant == 1 ? "run" : "walk") : "idle";
        if (m_VisualClip != next)
        {
            m_VisualClip = next;
            m_AnimationTime = 0;
        }
        else
        {
            m_AnimationTime += dt;
        }
    }
    if (boss && ActorDistance(position, player) < radius + NavigationMap::PlayerRadius + 0.08f)
    {
        m_World.Player().Damage(damage);
    }
    if (boss && m_World.CombatActive())
    {
        UpdateBoss(dt);
    }
}

void EnemyActor::UpdateBoss(float dt)
{
    const ActorPosition player = m_World.Player().WorldPosition();
    if (ActorDistance(player, WorldPosition()) > 11)
    {
        return;
    }
    if (health < maximumHealth * 0.5f && !enraged)
    {
        enraged = true;
        m_World.Message("수문장이 격노합니다! 붉은 예고 원과 퍼지는 영혼탄을 피하세요.");
    }
    m_BossTimer -= dt;
    if (m_BossTimer <= 0)
    {
        m_World.Scene().Spawn<WarningActor>(
            m_World.DynamicRoot(), m_World, player, enraged ? 2.0f : 1.7f, enraged ? 27.0f : 21.0f);
        if (enraged)
        {
            constexpr float pi = 3.14159265f;
            for (int i = 0; i < 8; ++i)
            {
                const float angle = i * pi / 4 + m_Time * 0.13f;
                m_World.Scene().Spawn<ProjectileActor>(
                    m_World.DynamicRoot(),
                    m_World,
                    WorldPosition(),
                    ActorPosition{std::cos(angle) * 3, std::sin(angle) * 3},
                    10.0f,
                    13.0f,
                    ProjectileKind::Hostile);
            }
        }
        m_BossTimer = enraged ? 2.7f : 3.6f;
    }
}

void EnemyActor::TakeDamage(float amount)
{
    if (!IsAlive() || health <= 0)
    {
        return;
    }
    health -= amount;
    flash = 0.12f;
    m_World.AddText(WorldPosition(), std::to_string(static_cast<int>(amount)), Gold);
    // Level rules consume dead enemies after the projectile phase, preserving simultaneous defeat.
}

void EnemyActor::Draw(const SceneView& view) const
{
    if (!view.Visible(WorldPosition()))
    {
        return;
    }
    const auto& enemy = *this;

    auto& r = view.renderer;
    const float z = (view.zoom * WorldScale());
    const Point p = view.Project(WorldPosition());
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
        const auto binding = r.Assets().Binding(m_ModelRole);
        ModelStyle style;
        if (flash > 0)
        {
            style.tint = {1.6f, 1.3f, 1.2f, 1};
        }
        const bool modeled = !binding.empty() && view.Model(binding,
                                                            WorldPosition(),
                                                            0,
                                                            0.5f * WorldScale(),
                                                            m_VisualYaw,
                                                            style,
                                                            m_VisualClip,
                                                            m_AnimationTime);
        if (!modeled)
        {
            const auto bodyPoint =
                view.Project(m_Strike.FallbackPosition(WorldPosition(), m_VisualYaw));
            const Color body = enemy.variant == 2   ? Color{0.39f, 0.37f, 0.36f, 1}
                               : enemy.variant == 1 ? Color{0.53f, 0.27f, 0.25f, 1}
                                                    : Color{0.37f, 0.38f, 0.48f, 1};
            r.Ellipse(
                bodyPoint.x, bodyPoint.y + 3 * z, 12 * z, 5 * z, {0.02f, 0.03f, 0.04f, 0.45f});
            r.Quad({bodyPoint.x - 7 * z, bodyPoint.y - 29 * z},
                   {bodyPoint.x + 7 * z, bodyPoint.y - 29 * z},
                   {bodyPoint.x + 12 * z, bodyPoint.y},
                   {bodyPoint.x - 12 * z, bodyPoint.y},
                   enemy.flash > 0 ? Pale : body);
            r.Ellipse(bodyPoint.x, bodyPoint.y - 32 * z, 7 * z, 7 * z, {0.56f, 0.52f, 0.44f, 1});
            r.Line({bodyPoint.x - 9 * z, bodyPoint.y - 18 * z},
                   {bodyPoint.x - 16 * z, bodyPoint.y + 2 * z},
                   {0.60f, 0.51f, 0.40f, 1},
                   2 * z);
        }
    }
    if (enemy.health < enemy.maximumHealth && !enemy.boss)
    {
        view.Bar(
            p.x - 16 * z, p.y - 49 * z, 32 * z, enemy.health / enemy.maximumHealth, HealthColor);
    }
    if (Id() == m_World.Player().target)
    {
        const float y = p.y - (enemy.boss ? 94 : 58) * z;
        r.Triangle({p.x - 5 * z, y - 5 * z}, {p.x + 5 * z, y - 5 * z}, {p.x, y + 2 * z}, Gold);
    }
}
