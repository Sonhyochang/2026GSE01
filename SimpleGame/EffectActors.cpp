#include "stdafx.h"
#include "GameplayActors.h"
#include "GameplayWorld.h"
#include "SceneView.h"
#include <algorithm>
#include <cmath>
#include <utility>

ProjectileActor::ProjectileActor(GameplayWorld& world,
                                 ActorPosition position,
                                 ActorPosition velocity,
                                 float range,
                                 float damage,
                                 ProjectileKind kind)
    : Actor("Projectile"),
      m_World(world),
      m_Velocity(velocity),
      m_RemainingRange(range),
      m_Damage(damage),
      m_Kind(kind)
{
    SetLocalPosition(position);
    layer = ActorLayer::Projectile;
    phase = ActorPhase::Projectile;
}

void ProjectileActor::Update(float dt)
{
    if (!m_World.CombatActive())
    {
        return;
    }
    const float speed = static_cast<float>(std::hypot(m_Velocity.x, m_Velocity.y));
    if (speed <= 0.001f || m_RemainingRange <= 0.001f)
    {
        Destroy();
        return;
    }
    const float travel = std::min(m_RemainingRange, speed * dt);
    const int steps = std::max(1, static_cast<int>(std::ceil(travel / 0.10f)));
    const auto enemies = m_World.Scene().Actors<EnemyActor>();
    ActorPosition position = WorldPosition();
    for (int step = 0; step < steps && m_RemainingRange > 0; ++step)
    {
        const float length = travel / steps;
        position.x += m_Velocity.x / speed * length;
        position.y += m_Velocity.y / speed * length;
        m_RemainingRange -= length;
        m_Travelled += length;
        if (!m_World.Navigation().Walkable(position, 0.04f))
        {
            m_RemainingRange = 0;
            break;
        }
        if (m_Kind == ProjectileKind::Hostile)
        {
            if (ActorDistance(position, m_World.Player().WorldPosition()) <
                NavigationMap::PlayerRadius + 0.16f)
            {
                m_World.Player().Damage(m_Damage);
                m_RemainingRange = 0;
            }
        }
        else
        {
            for (auto* enemy : enemies)
            {
                if (enemy->IsActive() && enemy->health > 0 &&
                    ActorDistance(position, enemy->WorldPosition()) < enemy->radius + 0.12f)
                {
                    if (m_Kind == ProjectileKind::FireArrow)
                    {
                        if (std::find(m_HitTargets.begin(), m_HitTargets.end(), enemy->Id()) ==
                            m_HitTargets.end())
                        {
                            m_HitTargets.push_back(enemy->Id());
                            enemy->TakeDamage(m_Damage);
                        }
                        continue;
                    }
                    enemy->TakeDamage(m_Damage);
                    m_RemainingRange = 0;
                    break;
                }
            }
        }
    }
    SetWorldPosition(position);
    if (m_RemainingRange <= 0.001f)
    {
        Destroy();
    }
}

void ProjectileActor::Draw(const SceneView& view) const
{
    const ActorPosition position = WorldPosition();
    const bool hostile = m_Kind == ProjectileKind::Hostile;
    const float height = hostile ? 18.0f : BowMotion::HandHeight;
    const Point p = view.Project(position, height);
    if (m_Kind == ProjectileKind::FireArrow)
    {
        const auto speed = static_cast<float>(std::hypot(m_Velocity.x, m_Velocity.y));
        const float trailTime = std::min(0.065f, m_Travelled / std::max(0.001f, speed));
        const auto tail = view.Project(
            {position.x - m_Velocity.x * trailTime, position.y - m_Velocity.y * trailTime}, height);
        FireArrow::Draw(view, tail, p, m_Travelled);
        return;
    }
    const Point trail = view.Project(
        {position.x - m_Velocity.x * 0.022f, position.y - m_Velocity.y * 0.022f}, height);
    const Color color = hostile ? Color{1, 0.22f, 0.14f, 1, 2.8f} : Color{0.54f, 0.85f, 1, 1, 2.6f};
    view.renderer.Line(trail, p, color, 3 * view.zoom * WorldScale());
}

DropActor::DropActor(GameplayWorld& world, ActorPosition position, DropKind kind)
    : Actor("Drop"),
      m_World(world),
      m_Kind(kind)
{
    SetLocalPosition(position);
    phase = ActorPhase::Pickup;
    sortOrder = 10;
}

void DropActor::Update(float dt)
{
    if (m_World.HasFailed())
    {
        return;
    }
    auto& player = m_World.Player();
    if (m_Kind == DropKind::Heal && player.stats.health >= player.stats.MaxHealth())
    {
        return;
    }
    ActorPosition position = WorldPosition();
    const ActorPosition target = player.WorldPosition();
    const float distance = ActorDistance(position, target);
    if (distance <= player.stats.PickupRange())
    {
        const float step = std::min(distance, dt * (player.stats.magnetTimer > 0 ? 14.0f : 6.0f));
        if (distance > 0.001f)
        {
            position.x += (target.x - position.x) / distance * step;
            position.y += (target.y - position.y) / distance * step;
            SetWorldPosition(position);
        }
        if (ActorDistance(position, target) <= 0.30f)
        {
            Destroy();
            player.Collect(m_Kind);
        }
    }
}

void DropActor::Draw(const SceneView& view) const
{
    if (!view.Visible(WorldPosition()))
    {
        return;
    }
    const Point p = view.Project(WorldPosition());
    const float z = view.zoom * WorldScale();
    const float y = p.y - 8 * z + std::sin(view.time * 3 + static_cast<float>(Id() % 1000)) * 2 * z;
    view.renderer.Quad(
        {p.x, y - 6 * z}, {p.x + 5 * z, y}, {p.x, y + 6 * z}, {p.x - 5 * z, y}, DropColor(m_Kind));
}

WarningActor::WarningActor(GameplayWorld& world, ActorPosition position, float radius, float damage)
    : Actor("Boss warning"),
      m_World(world),
      m_Radius(radius),
      m_Damage(damage)
{
    SetLocalPosition(position);
    phase = ActorPhase::Hazard;
    layer = ActorLayer::GroundEffect;
}

void WarningActor::Update(float dt)
{
    if (!m_World.CombatActive())
    {
        return;
    }
    m_Timer -= dt;
    if (m_Timer <= 0)
    {
        if (ActorDistance(WorldPosition(), m_World.Player().WorldPosition()) <
            m_Radius + NavigationMap::PlayerRadius)
        {
            m_World.Player().Damage(m_Damage);
        }
        Destroy();
    }
}

void WarningActor::Draw(const SceneView& view) const
{
    const float progress = std::clamp(1 - m_Timer / 1.25f, 0.0f, 1.0f);
    view.Ring(WorldPosition(), m_Radius * WorldScale(), {1, 0.22f, 0.10f, 0.95f}, 3);
    view.Ring(WorldPosition(), m_Radius * progress * WorldScale(), {1, 0.46f, 0.16f, 0.85f}, 3);
}

FloatingTextActor::FloatingTextActor(ActorPosition position, std::string text, Color color)
    : Actor("Floating text"),
      m_Text(std::move(text)),
      m_Color(color)
{
    SetLocalPosition(position);
    phase = ActorPhase::Effect;
    layer = ActorLayer::Overlay;
}

void FloatingTextActor::Update(float dt)
{
    m_Remaining -= dt;
    if (m_Remaining <= 0)
    {
        Destroy();
    }
}

void FloatingTextActor::Draw(const SceneView& view) const
{
    const Point p = view.Project(WorldPosition(), 50 + (1.1f - m_Remaining) * 22);
    if (p.x > 0 && p.x < view.renderer.Width() && p.y > 75 && p.y < view.renderer.Height() - 96)
    {
        Color color = m_Color;
        color.a = std::min(1.0f, m_Remaining * 2);
        view.renderer.Text(p.x - 12, p.y, m_Text, color);
    }
}
