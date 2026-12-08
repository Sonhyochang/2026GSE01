#include "stdafx.h"
#include "LivingWorld.h"
#include <algorithm>
#include <cmath>

WorldArrowActor::WorldArrowActor(LivingWorld& world,
                                 ActorPosition origin,
                                 ActorPosition velocity,
                                 ActorId target,
                                 float range,
                                 float damage,
                                 float launchHeight,
                                 bool fireArrow)
    : Actor("Player arrow"),
      m_World(world),
      m_Velocity(velocity),
      m_Target(target),
      m_RemainingRange(range),
      m_Damage(damage),
      m_LaunchHeight(launchHeight),
      m_AimHeight(target ? world.Elevation(world.Position(target)) + 20 : launchHeight),
      m_AimDistance(target ? std::max(0.01f, ActorDistance(origin, world.Position(target)))
                           : range),
      m_FireArrow(fireArrow)
{
    SetLocalPosition(origin);
    phase = ActorPhase::Projectile;
    layer = ActorLayer::Projectile;
}

void WorldArrowActor::Update(float dt)
{
    if (!m_World.m_PlayerPresent || m_World.PlayerDead() ||
        (!m_FireArrow && !m_World.BowTargetAllowed(m_Target)))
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
        if (m_FireArrow)
        {
            const auto hit = [&](ActorId id, float radius)
            {
                if (ActorDistance(position, m_World.Position(id)) > radius ||
                    std::find(m_HitTargets.begin(), m_HitTargets.end(), id) != m_HitTargets.end() ||
                    !m_World.BowTargetAllowed(id))
                {
                    return;
                }
                m_HitTargets.push_back(id);
                if (auto* npc = m_World.Npc(id))
                {
                    m_World.HurtNpc(*npc, LivingWorld::PlayerTarget, m_Damage);
                }
                else if (auto* mob = m_World.Animal(id))
                {
                    m_World.HurtAnimal(*mob, LivingWorld::PlayerTarget, m_Damage);
                }
            };
            for (const auto id : m_World.m_Animals)
            {
                hit(id, 0.55f);
            }
            for (const auto id : m_World.m_Npcs)
            {
                hit(id, 0.35f);
            }
            for (const auto id : m_World.m_BountyTargets)
            {
                if (id)
                {
                    hit(id, 0.35f);
                }
            }
            continue;
        }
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
    const float trailTime =
        std::min(m_FireArrow ? 0.065f : 0.028f, m_Travelled / std::max(speed, 0.001f));
    const auto tail =
        view.Project({position.x - m_Velocity.x * trailTime, position.y - m_Velocity.y * trailTime},
                     flightHeight(m_Travelled - trailTime * speed));
    if (m_FireArrow)
    {
        FireArrow::Draw(view, tail, tip, m_Travelled);
        return;
    }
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

float LivingWorld::BowDamage() const
{
    return 24.0f + m_PlayerEquipment * 6;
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

ActorId LivingWorld::FindBowTarget(float range) const
{
    const auto visible = [this, range](ActorId id)
    {
        return BowTargetAllowed(id) && ActorDistance(m_Player, Position(id)) <= range &&
               Sight(m_Player, Position(id));
    };
    if (m_Bow.target && !m_Bow.released && visible(m_Bow.target))
    {
        return m_Bow.target;
    }
    // Selection only sets priority among eligible targets.
    if (m_Selected && visible(m_Selected))
    {
        return m_Selected;
    }
    ActorId target = 0;
    float nearest = range;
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
    for (const auto id : m_BountyTargets)
    {
        if (id)
        {
            consider(id);
        }
    }
    return target;
}

void LivingWorld::UpdatePlayerBow(float dt)
{
    m_BowTimer = std::max(0.0f, m_BowTimer - dt);
    if ((!m_AutoAttack && !m_Bow.released) || !m_PlayerPresent || !m_PlayerCanAttack ||
        PlayerDead())
    {
        m_BowTarget = 0;
        m_Bow = {};
        return;
    }
    if (!m_Bow.Active() && m_BowTimer > BowMotion::DrawTime(BowCooldown()))
    {
        if (m_BowTarget && !BowTargetAllowed(m_BowTarget))
        {
            m_BowTarget = 0;
        }
        return;
    }
    m_BowTarget = m_Bow.released ? 0 : FindBowTarget(BowRange());
    const auto aim = m_BowTarget ? Position(m_BowTarget) : m_Player;
    if (!m_Bow.Update(dt, m_BowTarget, m_Player, aim, m_TravelYaw, BowCooldown(), m_BowTimer))
    {
        return;
    }
    const auto direction = m_Bow.Direction();
    m_Scene.Spawn<WorldArrowActor>(0,
                                   *this,
                                   m_Bow.Muzzle(m_Player),
                                   ActorPosition{direction.x * 14, direction.y * 14},
                                   m_BowTarget,
                                   BowRange() - m_Bow.reach,
                                   BowDamage(),
                                   Elevation(m_Player) + BowMotion::HandHeight);
    m_BowTimer = BowCooldown();
    m_PlayerCombatTimer = 5;
}

bool LivingWorld::CastFireArrow(float facing)
{
    if (!m_PlayerPresent || PlayerDead())
    {
        return false;
    }
    const float range = BowRange() + FireArrow::ExtraRange;
    const auto target = FindBowTarget(range);
    const auto aim =
        target ? Position(target)
               : ActorPosition{m_Player.x + std::sin(facing), m_Player.y + std::cos(facing)};
    m_Bow.Release(m_Player, aim, facing);
    const auto muzzle = m_Bow.Muzzle(m_Player);
    const bool clear = Sight(m_Player, muzzle);
    const auto direction = m_Bow.Direction();
    m_Scene.Spawn<WorldArrowActor>(0,
                                   *this,
                                   clear ? muzzle : m_Player,
                                   ActorPosition{direction.x * 14, direction.y * 14},
                                   target,
                                   range - (clear ? m_Bow.reach : 0),
                                   BowDamage() * FireArrow::DamageMultiplier,
                                   Elevation(m_Player) + BowMotion::HandHeight,
                                   true);
    m_PlayerCombatTimer = 5;
    return true;
}

void LivingWorld::ClearPlayerArrows()
{
    for (auto* arrow : m_Scene.Actors<WorldArrowActor>())
    {
        arrow->Destroy();
    }
    m_BowTarget = 0;
    m_BowTimer = 0;
    m_Bow = {};
}
