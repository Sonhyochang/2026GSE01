#include "stdafx.h"
#include "LivingWorld.h"
#include <algorithm>
#include <cmath>

WorldArrowActor::WorldArrowActor(LivingWorld& world,
                                 ActorPosition origin,
                                 ActorPosition velocity,
                                 ActorId target,
                                 float range,
                                 float damage)
    : Actor("Player arrow"),
      m_World(world),
      m_Velocity(velocity),
      m_Target(target),
      m_RemainingRange(range),
      m_Damage(damage),
      m_LaunchHeight(world.Elevation(origin) + 20),
      m_AimHeight(world.Elevation(world.Position(target)) + 20),
      m_AimDistance(std::max(0.01f, ActorDistance(origin, world.Position(target))))
{
    SetLocalPosition(origin);
    phase = ActorPhase::Projectile;
    layer = ActorLayer::Projectile;
}

void WorldArrowActor::Update(float dt)
{
    if (!m_World.m_PlayerPresent || m_World.PlayerDead() || !m_World.BowTargetAllowed(m_Target))
    {
        Destroy();
        return;
    }
    const float speed = static_cast<float>(std::hypot(m_Velocity.x, m_Velocity.y));
    if (speed < 0.001f || m_RemainingRange <= 0)
    {
        Destroy();
        return;
    }
    const float travel = std::min(m_RemainingRange, speed * dt);
    const int steps = std::max(1, static_cast<int>(std::ceil(travel / 0.1f)));
    auto position = WorldPosition();
    for (int step = 0; step < steps; ++step)
    {
        const float length = travel / steps;
        const ActorPosition next{position.x + m_Velocity.x / speed * length,
                                 position.y + m_Velocity.y / speed * length};
        if (!m_World.Sight(position, next))
        {
            Destroy();
            break;
        }
        position = next;
        m_RemainingRange -= length;
        m_Travelled += length;
        const float hitRadius = m_World.Animal(m_Target) ? 0.55f : 0.35f;
        // Only the aimed entity is hit; nearby neutral villagers cannot become collateral targets.
        if (ActorDistance(position, m_World.Position(m_Target)) <= hitRadius)
        {
            if (auto* npc = m_World.Npc(m_Target))
            {
                m_World.HurtNpc(*npc, LivingWorld::PlayerTarget, m_Damage);
            }
            else if (auto* mob = m_World.Animal(m_Target))
            {
                m_World.HurtAnimal(*mob, LivingWorld::PlayerTarget, m_Damage);
            }
            Destroy();
            break;
        }
    }
    SetWorldPosition(position);
    if (m_RemainingRange <= 0)
    {
        Destroy();
    }
}

void WorldArrowActor::Draw(const SceneView& view) const
{
    const auto position = WorldPosition();
    const auto flightHeight = [this](float distance)
    {
        return m_LaunchHeight +
               (m_AimHeight - m_LaunchHeight) * std::clamp(distance / m_AimDistance, 0.0f, 1.0f);
    };
    const auto tip = view.Project(position, flightHeight(m_Travelled));
    const float speed = static_cast<float>(std::hypot(m_Velocity.x, m_Velocity.y));
    const float trailTime = std::min(0.028f, m_Travelled / std::max(speed, 0.001f));
    const auto tail =
        view.Project({position.x - m_Velocity.x * trailTime, position.y - m_Velocity.y * trailTime},
                     flightHeight(m_Travelled - trailTime * speed));
    const float dx = tip.x - tail.x, dy = tip.y - tail.y;
    const float length = std::max(0.001f, std::hypot(dx, dy));
    const float ux = dx / length, uy = dy / length, z = view.zoom;
    const Color wood{0.83f, 0.65f, 0.34f, 1, 1.4f};
    view.renderer.Line(tail, tip, wood, 2 * z);
    view.renderer.Triangle(tip,
                           {tip.x - ux * 7 * z - uy * 3 * z, tip.y - uy * 7 * z + ux * 3 * z},
                           {tip.x - ux * 7 * z + uy * 3 * z, tip.y - uy * 7 * z - ux * 3 * z},
                           {0.91f, 0.93f, 0.87f, 1});
}

float LivingWorld::BowRange() const
{
    return 6.0f + m_PlayerEquipment * 0.15f;
}

float LivingWorld::BowCooldown() const
{
    return std::max(0.25f, 0.85f - m_PlayerEquipment * 0.08f);
}

bool LivingWorld::BowTargetAllowed(ActorId target) const
{
    if (const auto* mob = Animal(target))
    {
        return mob->IsActive() && mob->hp > 0;
    }
    const auto* npc = Npc(target);
    if (!npc || !npc->IsActive() || !npc->state.alive || npc->state.respawnGrace > 0)
    {
        return false;
    }
    if (npc->state.crime > HighCrimeThreshold)
    {
        return true;
    }
    const auto position = npc->WorldPosition();
    if (VillageFloor(m_Player.x, m_Player.y) || VillageFloor(position.x, position.y))
    {
        return false;
    }
    return m_Pk || npc->state.wanted > 50 ||
           (npc->state.action == NpcAction::Attack && npc->state.target == PlayerTarget);
}

ActorId LivingWorld::FindBowTarget() const
{
    const auto visible = [this](ActorId id)
    {
        return BowTargetAllowed(id) && ActorDistance(m_Player, Position(id)) <= BowRange() &&
               Sight(m_Player, Position(id));
    };
    // Selection only sets priority among eligible targets.
    if (m_Selected && visible(m_Selected))
    {
        return m_Selected;
    }
    ActorId target = 0;
    float nearest = BowRange();
    const auto consider = [&](ActorId id)
    {
        const float distance = ActorDistance(m_Player, Position(id));
        if (distance <= nearest && visible(id))
        {
            nearest = distance;
            target = id;
        }
    };
    for (const auto id : m_Animals)
    {
        consider(id);
    }
    for (const auto id : m_Npcs)
    {
        consider(id);
    }
    return target;
}

void LivingWorld::UpdatePlayerBow(float dt)
{
    m_BowTimer = std::max(0.0f, m_BowTimer - dt);
    if (!m_AutoAttack || !m_PlayerPresent || !m_PlayerCanAttack || PlayerDead())
    {
        m_BowTarget = 0;
        return;
    }
    if (m_BowTimer > 0)
    {
        if (m_BowTarget && !BowTargetAllowed(m_BowTarget))
        {
            m_BowTarget = 0;
        }
        return;
    }
    m_BowTarget = FindBowTarget();
    if (!m_BowTarget)
    {
        return;
    }
    const auto aim = Position(m_BowTarget);
    const float distance = ActorDistance(m_Player, aim);
    m_BowDirection = distance < 0.001f ? ActorPosition{1, 0}
                                       : ActorPosition{(aim.x - m_Player.x) / distance,
                                                       (aim.y - m_Player.y) / distance};
    m_Scene.Spawn<WorldArrowActor>(0,
                                   *this,
                                   m_Player,
                                   ActorPosition{m_BowDirection.x * 14, m_BowDirection.y * 14},
                                   m_BowTarget,
                                   BowRange(),
                                   24.0f + m_PlayerEquipment * 6);
    m_BowTimer = BowCooldown();
    m_PlayerCombatTimer = 5;
}

void LivingWorld::ClearPlayerArrows()
{
    for (auto* arrow : m_Scene.Actors<WorldArrowActor>())
    {
        arrow->Destroy();
    }
    m_BowTarget = 0;
    m_BowTimer = 0;
}

void LivingWorld::DrawPlayerBow(const SceneView& view, ActorPosition position) const
{
    const float height = Elevation(position) + 22, z = view.zoom;
    const auto p = view.Project(position, height);
    const auto aim =
        view.Project({position.x + m_BowDirection.x, position.y + m_BowDirection.y}, height);
    const float dx = aim.x - p.x, dy = aim.y - p.y, length = std::max(0.001f, std::hypot(dx, dy));
    const float ux = dx / length, uy = dy / length;
    const Point grip{p.x + ux * 10 * z, p.y + uy * 10 * z};
    const Point top{grip.x - uy * 10 * z - ux * 4 * z, grip.y + ux * 10 * z - uy * 4 * z};
    const Point bottom{grip.x + uy * 10 * z - ux * 4 * z, grip.y - ux * 10 * z - uy * 4 * z};
    view.renderer.Line(top, grip, {0.68f, 0.41f, 0.19f, 1}, 2 * z);
    view.renderer.Line(grip, bottom, {0.68f, 0.41f, 0.19f, 1}, 2 * z);
    view.renderer.Line(top, bottom, {0.81f, 0.79f, 0.7f, 1}, z);
}
