#include "stdafx.h"
#include "LivingWorld.h"
#include <algorithm>
#include <cmath>
#include <sstream>
#include <iterator>

namespace
{
    using W = NpcWeight;
    using A = NpcAction;
    using I = WorldItem;

    ActorPosition ActivitySpot(ActorPosition center, ActorId actor)
    {
        return {center.x + static_cast<int>(actor % 3) - 1, center.y + (actor % 2 ? 1 : -1)};
    }

    ActorPosition FarmRow(ActorPosition field, int row, int lane)
    {
        const double x = field.x + (row == 0 ? -5 : 5) * lane;
        const double y = std::floor(field.y / 2) * 2 + row * 6;
        for (const int offset : {0, 2, -2})
        {
            if (!LivingWorld::SettlementRoad(x, y + offset))
            {
                return {x, y + offset};
            }
        }
        return {x, y};
    }

    int Cargo(const WorldInventory& inventory)
    {
        return inventory.Item(I::Hide) + std::max(0, inventory.Item(I::Herb) - 1) +
               std::max(0, inventory.Item(I::Meat) - 3);
    }
} // namespace

void LivingWorld::Perceive(WorldNpcActor& npc)
{
    auto& s = npc.state;
    s.guardRisk = 0;
    s.opportunity = 0;
    const auto here = npc.WorldPosition();
    float opportunity = -10000;
    if (s.threat)
    {
        bool valid = s.threat == PlayerTarget ? m_PlayerPresent && m_PlayerHp > 0
                     : Npc(s.threat)
                         ? Npc(s.threat)->state.alive && Npc(s.threat)->state.respawnGrace <= 0
                         : Animal(s.threat) && Animal(s.threat)->hp > 0;
        if (!valid || ActorDistance(here, Position(s.threat)) > 10)
        {
            s.threat = 0;
        }
    }
    for (const auto id : m_Npcs)
    {
        auto* other = Npc(id);
        if (!other || id == npc.Id() || !other->state.alive || other->state.respawnGrace > 0)
        {
            continue;
        }
        const float distance = ActorDistance(here, other->WorldPosition());
        if (other->state.job == NpcJob::Guard && distance < 6)
        {
            s.guardRisk += 100;
            if (s.wanted >= 20 && distance < 7)
            {
                s.threat = id;
            }
        }
        if (distance > 10)
        {
            continue;
        }
        if (s.job == NpcJob::Guard && other->state.wanted >= 20)
        {
            const float score = other->state.wanted - distance * 2;
            if (score > opportunity)
            {
                s.opportunity = id;
                opportunity = score;
            }
        }
        else if (s.job != NpcJob::Guard && other->state.faction != s.faction)
        {
            const float score =
                (1 - other->state.hp / other->state.maxHp) * 50 +
                std::min(60.0f, Assets(other->state.inventory, other->state.villageId) * 0.1f) -
                distance * 3;
            if (score > opportunity)
            {
                s.opportunity = id;
                opportunity = score;
            }
        }
    }
    if (m_PlayerPresent && m_PlayerHp > 0 && m_Grace <= 0 && ActorDistance(here, m_Player) < 9)
    {
        const bool criminal = s.job == NpcJob::Guard && m_PlayerWanted >= 20;
        if (criminal || s.relationship <= -50 ||
            (s.Weight(W::Plunder) > 70 && Assets(m_PlayerInventory) * 0.1f > opportunity))
        {
            s.opportunity = PlayerTarget;
        }
    }
    if (s.opportunity && s.job != NpcJob::Guard)
    {
        float targetGuardRisk = 0;
        for (const auto id : m_Npcs)
        {
            const auto* guard = Npc(id);
            if (guard && guard->state.alive && guard->state.job == NpcJob::Guard &&
                ActorDistance(guard->WorldPosition(), Position(s.opportunity)) < 6)
            {
                targetGuardRisk += 100;
            }
        }
        s.guardRisk = std::max(s.guardRisk, targetGuardRisk);
    }
}

void LivingWorld::Decide(WorldNpcActor& npc)
{
    auto& s = npc.state;
    const float injury = 1 - s.hp / s.maxHp;
    const bool danger = s.threat != 0;
    const int cargo = Cargo(s.inventory);
    s.scores.fill(-1000);
    std::array<ActorId, static_cast<int>(A::Count)> targets{};
    const auto score = [&](A action, float value, ActorId target = 0)
    {
        const int i = static_cast<int>(action);
        const float candidate = value + Random(-3, 3) + (s.action == action ? 6 : 0);
        if (candidate > s.scores[i])
        {
            s.scores[i] = candidate;
            targets[i] = target;
        }
    };
    score(A::Idle, 0);
    score(A::Rest, injury * 180 + (100 - s.stamina) * 0.8f + s.Weight(W::Survival) * 0.2f - 25);
    if (s.job != NpcJob::Farmer)
    {
        score(A::Trade,
              s.Weight(W::Trade) + cargo * 28 +
                  (s.inventory.Item(I::Meat) == 0 &&
                           s.inventory.money >= Price(I::Meat, true, s.villageId)
                       ? 90
                       : 0) +
                  (s.inventory.money > 160 && s.equipment < 5 ? 35 : 0) - injury * 60 -
                  (danger ? 100 : 0));
    }
    score(A::Meditate,
          s.Weight(W::Enlightenment) + s.Weight(W::Faith) * 0.25f - (danger ? 120 : 0) -
              (s.inventory.Item(I::Meat) == 0 ? 40 : 0));
    score(A::Explore,
          s.Weight(W::Exploration) * 0.8f + s.Weight(W::Wealth) * 0.2f +
              (s.inventory.money < Price(I::Meat, true, s.villageId) ? 25 : 0) - cargo * 15 -
              injury * 70 - (danger ? 100 : 0));
    if (s.job == NpcJob::Guard)
    {
        score(A::Patrol, 50 + s.Weight(W::Loyalty) * 0.4f);
    }
    if (s.job == NpcJob::Farmer && !danger)
    {
        const bool needsRest =
            s.stamina < 25 || s.hp < s.maxHp * 0.55f || (s.action == A::Rest && s.stamina < 70);
        const auto duty = needsRest || s.farmStop == FarmStop::Home ? A::Rest
                          : s.farmStop == FarmStop::Market          ? A::Trade
                                                                    : A::Farm;
        score(duty, 130);
    }
    ActorId prey = 0;
    float closest = 10000;
    for (const auto id : m_Animals)
    {
        const auto* animal = Animal(id);
        if (!animal || animal->hp <= 0)
        {
            continue;
        }
        const float d =
            ActorDistance(npc.WorldPosition(), animal->WorldPosition()) + (animal->spirit ? 5 : 0);
        if (d < closest && d <= 35)
        {
            closest = d;
            prey = id;
        }
    }
    if (prey || s.job == NpcJob::Hunter)
    {
        score(A::Hunt,
              s.Weight(W::Hunt) + (s.job == NpcJob::Hunter ? 20 : 0) +
                  (s.inventory.money < 100 ? 20 : 0) + (s.inventory.Item(I::Meat) == 0 ? 25 : 0) -
                  cargo * 12 - injury * 100 - (danger ? 80 : 0),
              prey);
    }
    if (s.opportunity)
    {
        const auto* victim = Npc(s.opportunity);
        const float hpRatio =
            victim ? victim->state.hp / victim->state.maxHp : m_PlayerHp / m_PlayerMaxHp;
        const int wealth = victim ? Assets(victim->state.inventory, victim->state.villageId)
                                  : Assets(m_PlayerInventory);
        const float plunder = s.Weight(W::Plunder) + s.Weight(W::Greed) * 0.5f +
                              std::min(40.0f, wealth * 0.1f) + (1 - hpRatio) * 40 - s.guardRisk -
                              s.Weight(W::Fear) * 0.5f - s.Weight(W::Mercy) * 0.5f - injury * 100;
        if (s.job == NpcJob::Guard)
        {
            score(A::Attack, 145 + s.Weight(W::Loyalty) * 0.3f - injury * 30, s.opportunity);
        }
        else if (plunder >= 80 && s.Weight(W::Crime) >= 30)
        {
            score(A::Attack, plunder + s.Weight(W::Aggression) * 0.2f, s.opportunity);
        }
        else if (s.opportunity == PlayerTarget && s.relationship <= -50 &&
                 s.Weight(W::Aggression) > 35)
        {
            score(A::Attack, 110 - injury * 80 - s.guardRisk, PlayerTarget);
        }
    }
    if (danger)
    {
        score(A::Escape,
              40 + s.Weight(W::Fear) * 0.6f + injury * 220 + (s.wanted >= 20 ? s.guardRisk : 0),
              s.threat);
        score(A::Attack, s.Weight(W::Aggression) + 70 - injury * 100, s.threat);
    }
    for (const auto id : m_Npcs)
    {
        auto* other = Npc(id);
        if (!other || id == npc.Id())
        {
            continue;
        }
        const float d = ActorDistance(npc.WorldPosition(), other->WorldPosition());
        if (s.job == NpcJob::Raider && !danger && s.respawnGrace <= 0 && s.theftCooldown <= 0 &&
            other->state.alive && other->state.respawnGrace <= 0 &&
            other->state.faction != s.faction && other->state.job != NpcJob::Guard &&
            other->state.inventory.money > 0 && d < 10)
        {
            const float opportunity = std::min(30.0f, other->state.inventory.money * 0.1f);
            score(A::Steal,
                  s.Weight(W::Plunder) + opportunity - d * 2 - injury * 100 -
                      std::min(40.0f, s.guardRisk * 0.12f) + (id == s.target ? 8 : 0),
                  id);
        }
        if (other->state.alive && other->state.hp < other->state.maxHp * 0.65f && d < 5 &&
            s.inventory.Item(I::Herb) > 0 && s.Weight(W::Mercy) >= 60)
        {
            score(A::Heal, s.Weight(W::Mercy) + s.Weight(W::Social) * 0.5f, id);
        }
    }
    for (const auto id : m_Loot)
    {
        const auto* loot = dynamic_cast<WorldLootActor*>(m_Scene.Find(id));
        if (loot && ActorDistance(npc.WorldPosition(), loot->WorldPosition()) < 6)
        {
            score(A::Plunder,
                  s.Weight(W::Plunder) + s.Weight(W::Wealth) * 0.5f + 60 - (danger ? 100 : 0),
                  id);
        }
    }
    const auto best = std::max_element(s.scores.begin(), s.scores.end());
    const auto action = static_cast<A>(std::distance(s.scores.begin(), best));
    const auto target = targets[static_cast<int>(action)];
    if (action != s.action || target != s.target)
    {
        s.action = action;
        s.target = target;
        s.actionTimer = 0;
        s.pathTimer = 0;
        std::ostringstream details;
        details << "decision name=" << npc.Name() << " action=" << ActionName(action)
                << " target=" << target << " score=" << *best << " hp=" << s.hp
                << " money=" << s.inventory.money << " guard_risk=" << s.guardRisk;
        for (int i = 0; i < static_cast<int>(A::Count); ++i)
        {
            details << " s" << i << '=' << s.scores[i];
        }
        Log(details.str(), false);
    }
}

void LivingWorld::Act(WorldNpcActor& npc, float dt)
{
    auto& s = npc.state;
    s.actionTimer += dt;
    switch (s.action)
    {
        case A::Hunt:
            if (!s.target)
            {
                const auto center = VillageById(s.villageId).center;
                Move(npc, {center.x + HuntingGround.x, center.y + HuntingGround.y}, dt);
                break;
            }
            [[fallthrough]];
        case A::Attack:
        {
            if (s.respawnGrace > 0)
            {
                break;
            }
            const bool valid = s.target == PlayerTarget ? m_PlayerPresent && m_PlayerHp > 0
                               : Npc(s.target)          ? Npc(s.target)->state.alive &&
                                                     Npc(s.target)->state.respawnGrace <= 0
                                               : Animal(s.target) && Animal(s.target)->hp > 0;
            if (!valid)
            {
                s.decisionTimer = 0;
                break;
            }
            const auto target = Position(s.target);
            if (ActorDistance(npc.WorldPosition(), target) > 1.35f ||
                !Sight(npc.WorldPosition(), target))
            {
                Move(npc, target, dt);
            }
            else if (s.cooldown <= 0)
            {
                Attack(npc, s.target);
            }
            break;
        }
        case A::Farm:
        {
            const auto field = FarmFor(s.villageId);
            const int row = s.farmRow - 1;
            const int lane = npc.Id() % 2 ? 1 : -1;
            const auto plot = FarmRow(field, row, lane);
            if (ActorDistance(npc.WorldPosition(), plot) > 0.55f)
            {
                Move(npc, plot, dt);
                s.actionTimer = 0;
            }
            else if (s.actionTimer >= 5)
            {
                s.actionTimer = 0;
                s.inventory.Item(I::Herb) += 2;
                if (++s.farmRow == 3)
                {
                    s.farmRow = 0;
                    s.farmStop = FarmStop::Market;
                    s.decisionTimer = 0;
                }
                s.stamina = std::max(0.0f, s.stamina - 5);
                Grow(npc);
                Log(npc.Name() + "이(가) 밭에서 약초 두 포기를 수확했습니다.", false);
            }
            break;
        }
        case A::Steal:
        {
            auto* victim = Npc(s.target);
            if (!victim || !victim->state.alive || victim->state.respawnGrace > 0 ||
                victim->state.inventory.money <= 0 || s.respawnGrace > 0 || s.theftCooldown > 0 ||
                s.threat)
            {
                s.decisionTimer = 0;
                break;
            }
            const auto where = victim->WorldPosition();
            if (ActorDistance(npc.WorldPosition(), where) > 1.25f ||
                !Sight(npc.WorldPosition(), where))
            {
                Move(npc, where, dt);
                break;
            }
            const int amount = std::min(12, victim->state.inventory.money);
            victim->state.inventory.money -= amount;
            s.inventory.money += amount;
            s.theftCooldown = 20;
            s.decisionTimer = 0;
            RecordPropertyCrime(npc.Id(), victim->Id(), where);
            Log(npc.Name() + "이(가) " + victim->Name() + "의 주머니에서 " +
                std::to_string(amount) + "전을 훔쳤습니다.");
            break;
        }
        case A::Trade:
            Move(npc, ActivitySpot(MarketFor(s.villageId), npc.Id()), dt);
            if (ActorDistance(npc.WorldPosition(), MarketFor(s.villageId)) >= 3)
            {
                s.actionTimer = 0;
            }
            else if (s.actionTimer >= 3)
            {
                s.actionTimer = 0;
                Trade(npc);
                if (s.job == NpcJob::Farmer && s.farmStop == FarmStop::Market)
                {
                    s.farmStop = FarmStop::Home;
                    s.decisionTimer = 0;
                }
            }
            break;
        case A::Rest:
            Move(npc, s.home, dt);
            if (ActorDistance(npc.WorldPosition(), s.home) < 2)
            {
                s.hp = std::min(s.maxHp, s.hp + dt * 5);
                s.stamina = std::min(100.0f, s.stamina + dt * 12);
                if (s.job == NpcJob::Farmer && s.farmStop == FarmStop::Home && s.actionTimer >= 4 &&
                    s.stamina >= 70)
                {
                    s.farmStop = FarmStop::Field;
                    s.decisionTimer = 0;
                }
            }
            else
            {
                s.actionTimer = 0;
            }
            break;
        case A::Meditate:
            Move(npc, ActivitySpot(MeditationFor(s.villageId), npc.Id()), dt);
            if (ActorDistance(npc.WorldPosition(), MeditationFor(s.villageId)) < 2 &&
                s.actionTimer >= 4)
            {
                s.actionTimer = 0;
                Meditate(npc, 1);
                s.hp = std::min(s.maxHp, s.hp + 8);
                s.stamina = std::min(100.0f, s.stamina + 14);
            }
            break;
        case A::Escape:
        {
            ActorPosition safe = s.faction == 1 ? s.home : VillageById(s.villageId).center;
            if (ActorDistance(npc.WorldPosition(), safe) < 2 && s.threat)
            {
                const auto threat = Position(s.threat), p = npc.WorldPosition();
                safe = {
                    std::clamp(
                        p.x + (p.x - threat.x) * 2, -double(NavRadius - 2), double(NavRadius - 2)),
                    std::clamp(
                        p.y + (p.y - threat.y) * 2, -double(NavRadius - 2), double(NavRadius - 2))};
            }
            Move(npc, safe, dt);
            break;
        }
        case A::Patrol:
            Move(npc,
                 (static_cast<int>(m_Time / 12 + npc.Id()) % 2)
                     ? ActorPosition{VillageById(s.villageId).center.x - 14,
                                     VillageById(s.villageId).center.y + 1}
                     : ActorPosition{VillageById(s.villageId).center.x + 14,
                                     VillageById(s.villageId).center.y - 1},
                 dt);
            break;
        case A::Explore:
            Move(npc, ForageFor(s.villageId), dt);
            if (ActorDistance(npc.WorldPosition(), ForageFor(s.villageId)) < 3 &&
                s.actionTimer >= 6)
            {
                ++s.inventory.Item(I::Herb);
                s.actionTimer = 0;
                s.stamina = std::max(0.0f, s.stamina - 4);
                Grow(npc);
            }
            break;
        case A::Plunder:
            if (auto* corpse = dynamic_cast<WorldLootActor*>(m_Scene.Find(s.target)))
            {
                Move(npc, corpse->WorldPosition(), dt);
                if (ActorDistance(npc.WorldPosition(), corpse->WorldPosition()) < 1.5f)
                {
                    Loot(s.inventory, *corpse, npc.Id());
                    s.decisionTimer = 0;
                }
            }
            else
            {
                s.decisionTimer = 0;
            }
            break;
        case A::Heal:
            if (auto* other = Npc(s.target))
            {
                Move(npc, other->WorldPosition(), dt);
                if (other->state.alive &&
                    ActorDistance(npc.WorldPosition(), other->WorldPosition()) < 1.5f &&
                    s.cooldown <= 0 && s.inventory.Item(I::Herb) > 0)
                {
                    --s.inventory.Item(I::Herb);
                    s.cooldown = 3;
                    other->state.hp = std::min(other->state.maxHp, other->state.hp + 30);
                    Meditate(npc, 0.7f);
                    Log(npc.Name() + "이(가) " + other->Name() + "을(를) 치료했습니다.");
                }
            }
            break;
        default:
            break;
    }
}

void LivingWorld::Grow(WorldNpcActor& npc)
{
    auto& s = npc.state;
    s.skill = std::min(100.0f, s.skill + 1);
    s.maxHp = std::min(220.0f, s.maxHp + 0.7f);
    s.hp = std::min(s.maxHp, s.hp + 1);
}

void LivingWorld::Meditate(WorldNpcActor& npc, float amount)
{
    auto& s = npc.state;
    const float gained = std::min(amount, 100 - s.enlightenment);
    s.enlightenment += gained;
    s.faith = std::min(100.0f, s.faith + amount * 0.5f);
    // Apply the delta, not the total enlightenment every tick.
    s.ChangeWeight(W::Greed, -gained * 0.2f);
    s.ChangeWeight(W::Aggression, -gained * 0.15f);
    s.ChangeWeight(W::Mercy, gained * 0.3f);
    s.ChangeWeight(W::Plunder, -gained * 0.4f);
    s.ChangeWeight(W::Enlightenment, gained * 0.2f);
}

void LivingWorld::Attack(WorldNpcActor& npc, ActorId target)
{
    auto& s = npc.state;
    s.cooldown = 1.0f;
    s.stamina = std::max(0.0f, s.stamina - 2);
    const float damage = 9 + s.Weight(W::Aggression) * 0.07f + s.equipment * 4 + s.skill * 0.12f;
    const float wanted = target == PlayerTarget ? m_PlayerWanted
                         : Npc(target)          ? Npc(target)->state.wanted
                                                : 0;
    if (s.job == NpcJob::Guard && wanted >= 20 && wanted <= 50)
    {
        if (target == PlayerTarget)
        {
            m_PlayerInventory.money -= std::min(40, m_PlayerInventory.money);
            m_PlayerWanted = 0;
            m_Grace = 3;
        }
        else if (auto* other = Npc(target))
        {
            other->state.inventory.money -= std::min(40, other->state.inventory.money);
            other->state.wanted = 0;
            other->state.threat = 0;
            CancelJourney(*other, "guard_detention");
            other->SetWorldPosition(other->state.home);
        }
        Log(npc.Name() + "이(가) 용의자를 제지하고 벌금을 징수했습니다.");
        s.target = 0;
        s.decisionTimer = 0;
        return;
    }
    if (target == PlayerTarget)
    {
        HurtPlayer(npc.Id(), damage);
    }
    else if (auto* other = Npc(target))
    {
        HurtNpc(*other, npc.Id(), damage);
    }
    else if (auto* animal = Animal(target))
    {
        HurtAnimal(*animal, npc.Id(), damage);
    }
}

void LivingWorld::Crime(ActorId offender, ActorId victim, bool kill)
{
    const auto* attacker = Npc(offender);
    if (offender != PlayerTarget && !attacker)
    {
        return;
    }
    const auto* target = Npc(victim);
    // Wanted criminals and an active aggressor may be fought in self-defence.
    const bool legal =
        target
            ? target->state.wanted > 50 || target->state.assaultTarget == offender ||
                  (offender == PlayerTarget && target->state.crime > HighCrimeThreshold)
            : victim == PlayerTarget && (m_PlayerWanted > 50 || m_PlayerAssaultTarget == offender);
    if (legal || (attacker && attacker->state.job == NpcJob::Guard))
    {
        return;
    }
    if (offender == PlayerTarget)
    {
        m_PlayerAssaultTarget = victim;
        m_PlayerAssaultTimer = 20;
    }
    else if (auto* criminal = Npc(offender))
    {
        criminal->state.assaultTarget = victim;
        criminal->state.assaultTimer = 20;
    }
    const auto where = Position(victim);
    bool witness = false;
    for (const auto id : m_Npcs)
    {
        auto* observer = Npc(id);
        if (!observer || id == offender || id == victim || !observer->state.alive ||
            observer->state.faction == 1)
        {
            continue;
        }
        if (ActorDistance(observer->WorldPosition(), where) < 8 &&
            Sight(observer->WorldPosition(), where))
        {
            witness = true;
            if (offender == PlayerTarget)
            {
                observer->state.relationship =
                    std::max(-100, observer->state.relationship - (kill ? 30 : 5));
            }
            if (kill)
            {
                observer->state.ChangeWeight(W::Fear, 10);
                observer->state.ChangeWeight(W::Aggression, 15);
            }
        }
    }
    if (offender == PlayerTarget)
    {
        m_PlayerCrime = std::min(100.0f, m_PlayerCrime + (kill ? 20 : 5));
        if (witness)
        {
            m_PlayerWanted = std::min(100.0f, m_PlayerWanted + (kill ? 40 : 20));
        }
    }
    else if (auto* criminal = Npc(offender))
    {
        criminal->state.crime = std::min(100.0f, criminal->state.crime + (kill ? 20 : 5));
        if (witness)
        {
            criminal->state.wanted = std::min(100.0f, criminal->state.wanted + (kill ? 40 : 20));
        }
    }
    if (witness && kill)
    {
        Log("살해 사건이 신고되었습니다. 경비가 범인을 추적합니다.");
    }
}

void LivingWorld::HurtNpc(WorldNpcActor& victim, ActorId attacker, float damage)
{
    auto& s = victim.state;
    if (!s.alive || s.respawnGrace > 0)
    {
        return;
    }
    Crime(attacker, victim.Id(), false);
    s.hp = std::max(0.0f, s.hp - std::max(2.0f, damage - s.equipment * 1.5f));
    s.flash = 0.25f;
    s.threat = attacker;
    s.decisionTimer = 0;
    if (attacker == PlayerTarget)
    {
        s.relationship = std::max(-100, s.relationship - 40);
    }
    if (s.hp > 0)
    {
        return;
    }
    if (IsBountyBandit(victim.Id()))
    {
        DefeatBandit(victim);
        return;
    }
    Crime(attacker, victim.Id(), true);
    CancelJourney(victim, "death");
    WorldInventory dropped;
    dropped.money = s.inventory.money / 2;
    s.inventory.money -= dropped.money;
    for (int i = 0; i < 4; ++i)
    {
        dropped.items[i] = s.inventory.items[i] / 2;
        s.inventory.items[i] -= dropped.items[i];
    }
    if (s.equipment > 0)
    {
        --s.equipment;
        ++dropped.Item(I::Weapon);
    }
    const ActorId loot =
        m_Scene
            .Spawn<WorldLootActor>(
                0, *this, victim.Name() + "의 유품", victim.WorldPosition(), dropped, victim.Id())
            .Id();
    m_Loot.push_back(loot);
    ++m_Kills;
    if (auto* killer = Npc(attacker))
    {
        Grow(*killer);
        if (killer->state.job != NpcJob::Guard)
        {
            killer->state.ChangeWeight(W::Aggression, 5);
            killer->state.ChangeWeight(W::Plunder, 5);
            killer->state.ChangeWeight(W::Crime, 10);
            killer->state.action = A::Plunder;
            killer->state.target = loot;
            killer->state.decisionTimer = 1.5f;
        }
    }
    s.ChangeWeight(W::Fear, 10);
    s.ChangeWeight(W::Aggression, 10);
    s.ChangeWeight(W::Mercy, -5);
    s.hp = s.maxHp;
    s.stamina = 100;
    s.alive = true;
    s.threat = s.target = s.assaultTarget = 0;
    s.assaultTimer = 0;
    s.action = A::Rest;
    s.farmStop = FarmStop::Home;
    s.farmRow = 0;
    s.actionTimer = 0;
    s.path.clear();
    s.waypoint = 0;
    s.pathTimer = 0;
    s.respawnGrace = 5;
    s.decisionTimer = 1.5f;
    s.wanted = 0;
    victim.SetWorldPosition(s.home);
    Log(victim.Name() + " 사망 → 자기 집에서 즉시 부활. 유품은 사망 지점에 남습니다.");
}

void LivingWorld::HurtPlayer(ActorId attacker, float damage)
{
    if (!m_PlayerPresent || m_PlayerHp <= 0 || m_Grace > 0)
    {
        return;
    }
    Crime(attacker, PlayerTarget, false);
    m_PlayerHp = std::max(0.0f, m_PlayerHp - std::max(2.0f, damage - m_PlayerEquipment * 2));
    m_PlayerCombatTimer = 5;
    if (m_PlayerHp > 0)
    {
        return;
    }
    Crime(attacker, PlayerTarget, true);
    if (auto* killer = Npc(attacker))
    {
        killer->state.inventory.money += m_PlayerInventory.money / 2;
        killer->state.inventory.Item(I::Meat) += m_PlayerInventory.Item(I::Meat) / 2;
        Grow(*killer);
        Log(killer->Name() + "이(가) 당신의 재산 일부를 빼앗았습니다.");
    }
    m_PlayerInventory.money -= m_PlayerInventory.money / 2;
    m_PlayerInventory.Item(I::Meat) -= m_PlayerInventory.Item(I::Meat) / 2;
}

void LivingWorld::HurtAnimal(WorldAnimalActor& animal, ActorId attacker, float damage)
{
    if (animal.hp <= 0)
    {
        return;
    }
    animal.hp = std::max(0.0f, animal.hp - damage);
    animal.attacker = attacker;
    animal.flash = 0.25f;
    if (animal.hp > 0)
    {
        return;
    }
    animal.respawnTimer = animal.spirit ? 7.0f : 5.0f;
    WorldInventory* inventory = attacker == PlayerTarget ? &m_PlayerInventory
                                : Npc(attacker)          ? &Npc(attacker)->state.inventory
                                                         : nullptr;
    if (inventory)
    {
        if (animal.spirit)
        {
            inventory->Item(I::Herb) += 2;
            inventory->Item(I::Weapon) += 1;
        }
        else
        {
            inventory->Item(I::Meat) += 3;
            inventory->Item(I::Hide) += 2;
        }
    }
    if (auto* hunter = Npc(attacker))
    {
        Grow(*hunter);
    }
    const std::string reward = animal.spirit ? "약초와 낡은 무기 획득" : "고기와 가죽 획득";
    if (attacker == PlayerTarget)
    {
        LogPlayer("사냥 성공 · " + reward);
    }
    else
    {
        const auto* hunter = Npc(attacker);
        Log((hunter ? hunter->Name() : "누군가") + "의 사냥 성공 · " + reward);
    }
}

void LivingWorld::Loot(WorldInventory& recipient, WorldLootActor& corpse, ActorId taker)
{
    auto& source = corpse.inventory;
    int amount = source.money;
    for (int value : source.items)
    {
        amount += value;
    }
    if (!amount)
    {
        corpse.Destroy();
        return;
    }
    recipient.money += source.money;
    source.money = 0;
    for (int i = 0; i < 4; ++i)
    {
        recipient.items[i] += source.items[i];
        source.items[i] = 0;
    }
    if (taker != corpse.ownerId)
    {
        RecordPropertyCrime(taker, corpse.ownerId, corpse.WorldPosition());
    }
    if (taker == PlayerTarget)
    {
        LogPlayer(corpse.Name() + "을(를) 회수했습니다.");
    }
    else if (const auto* npc = Npc(taker))
    {
        Log(npc->Name() + "이(가) " + corpse.Name() + "을(를) 회수했습니다.");
    }
    corpse.Destroy();
}

void LivingWorld::RecordPropertyCrime(ActorId taker, ActorId ownerId, ActorPosition where)
{
    if (taker == PlayerTarget)
    {
        m_PlayerCrime = std::min(100.0f, m_PlayerCrime + 10);
        if (auto* owner = Npc(ownerId))
        {
            owner->state.relationship = std::max(-100, owner->state.relationship - 50);
        }
    }
    else if (auto* looter = Npc(taker))
    {
        looter->state.crime = std::min(100.0f, looter->state.crime + 20);
    }
    for (const auto id : m_Npcs)
    {
        const auto* witness = Npc(id);
        if (witness && witness->state.faction == 0 && id != taker &&
            ActorDistance(witness->WorldPosition(), where) < 7 &&
            Sight(witness->WorldPosition(), where))
        {
            if (taker == PlayerTarget)
            {
                m_PlayerWanted = std::min(100.0f, m_PlayerWanted + 10);
            }
            else if (auto* looter = Npc(taker))
            {
                looter->state.wanted = std::min(100.0f, looter->state.wanted + 10);
            }
            break;
        }
    }
}

int LivingWorld::Assets(const WorldInventory& inventory, const std::string& villageId) const
{
    const auto id = villageId.empty() ? NearestVillage(m_Player).id : villageId;
    const auto found = m_VillageEconomies.find(id);
    const std::array<int, 4> base{10, 20, 15, 100};
    const auto& prices = found == m_VillageEconomies.end() ? base : found->second.prices;
    int value = inventory.money;
    for (int i = 0; i < 4; ++i)
    {
        value += inventory.items[i] * prices[i];
    }
    return value;
}

int LivingWorld::Price(WorldItem item, bool retail, const std::string& villageId) const
{
    const auto id = villageId.empty() ? NearestVillage(m_Player).id : villageId;
    const auto found = m_VillageEconomies.find(id);
    const std::array<int, 4> base{10, 20, 15, 100};
    const auto& prices = found == m_VillageEconomies.end() ? base : found->second.prices;
    return std::max(1, int(prices[static_cast<int>(item)] * (retail ? 1.15f : 0.8f)));
}

bool LivingWorld::Transfer(WorldInventory& seller, WorldInventory& buyer, WorldItem item, int price)
{
    if (&seller == &buyer || seller.Item(item) <= 0 || buyer.money < price || price <= 0)
    {
        return false;
    }
    --seller.Item(item);
    ++buyer.Item(item);
    buyer.money -= price;
    seller.money += price;
    ++m_Trades;
    return true;
}

void LivingWorld::Trade(WorldNpcActor& npc)
{
    auto& s = npc.state;
    if (s.wanted > 50)
    {
        return;
    }
    if (s.job == NpcJob::Merchant)
    {
        for (const auto id : m_Npcs)
        {
            auto* customer = Npc(id);
            if (customer && customer->state.alive && customer->state.job != NpcJob::Merchant &&
                customer->state.action == A::Trade &&
                ActorDistance(npc.WorldPosition(), customer->WorldPosition()) < 3)
            {
                Trade(*customer);
            }
        }
        return;
    }
    for (const auto id : m_Npcs)
    {
        auto* merchant = Npc(id);
        if (!merchant || !merchant->state.alive || merchant->state.job != NpcJob::Merchant ||
            merchant->state.villageId != s.villageId ||
            ActorDistance(npc.WorldPosition(), merchant->WorldPosition()) > 3 ||
            ActorDistance(merchant->WorldPosition(), MarketFor(s.villageId)) > 4)
        {
            continue;
        }
        auto& stock = merchant->state.inventory;
        const auto before = m_Trades;
        for (auto item : {I::Hide, I::Meat, I::Herb})
        {
            const int reserve = item == I::Meat ? 3 : item == I::Herb ? 1 : 0;
            for (int n = 0; n < 8 && s.inventory.Item(item) > reserve; ++n)
            {
                if (!Transfer(s.inventory, stock, item, Price(item, false, s.villageId)))
                {
                    break;
                }
            }
        }
        if (s.inventory.Item(I::Meat) < 3)
        {
            Transfer(stock, s.inventory, I::Meat, Price(I::Meat, true, s.villageId));
        }
        if (s.inventory.Item(I::Herb) < 1)
        {
            Transfer(stock, s.inventory, I::Herb, Price(I::Herb, true, s.villageId));
        }
        if (s.equipment < 5 && s.inventory.money > Price(I::Weapon, true, s.villageId) + 30 &&
            Transfer(stock, s.inventory, I::Weapon, Price(I::Weapon, true, s.villageId)))
        {
            --s.inventory.Item(I::Weapon);
            ++s.equipment;
            Grow(npc);
        }
        if (m_Trades != before)
        {
            m_VillageEconomies[s.villageId].trades += m_Trades - before;
            Log(npc.Name() + " ↔ " + merchant->Name() + " 거래 / 소지금 " +
                std::to_string(s.inventory.money) + "전");
        }
        return;
    }
}

void LivingWorld::Economy()
{
    for (const auto& village : Villages())
    {
        auto& prices = m_VillageEconomies[village.id].prices;
        std::array<int, 4> supply{};
        int hungry = 0;
        for (const auto id : m_Npcs)
        {
            const auto* npc = Npc(id);
            if (!npc || !npc->state.alive || npc->state.villageId != village.id)
            {
                continue;
            }
            hungry += npc->state.inventory.Item(I::Meat) < 2 ? 1 : 0;
            if (npc->state.job == NpcJob::Merchant)
            {
                for (int i = 0; i < 4; ++i)
                {
                    supply[i] += npc->state.inventory.items[i];
                }
            }
        }
        const int base[] = {10, 20, 15, 100};
        for (int i = 0; i < 4; ++i)
        {
            const float demand = i == 0 ? 1.0f + hungry * 0.05f : 1.0f;
            prices[i] = std::max(
                1, int(base[i] * std::clamp(1.35f - supply[i] * 0.025f, 0.6f, 1.6f) * demand));
        }
        if (static_cast<int>(m_Time / 15) % 4 == 0)
        {
            for (const auto id : m_Npcs)
            {
                auto* merchant = Npc(id);
                if (!merchant || !merchant->state.alive ||
                    merchant->state.job != NpcJob::Merchant ||
                    merchant->state.villageId != village.id ||
                    ActorDistance(merchant->WorldPosition(), MarketFor(village.id)) > 4)
                {
                    continue;
                }
                auto& stock = merchant->state.inventory;
                const int hides = std::min(5, stock.Item(I::Hide));
                stock.Item(I::Hide) -= hides;
                stock.money += hides * prices[1];
                if (stock.money >= 60 && stock.Item(I::Meat) < 8)
                {
                    stock.money -= 60;
                    stock.Item(I::Meat) += 8;
                }
                if (stock.money >= 65 && stock.Item(I::Weapon) < 2)
                {
                    stock.money -= 65;
                    ++stock.Item(I::Weapon);
                }
                if (stock.money >= 30 && stock.Item(I::Herb) < 4)
                {
                    stock.money -= 30;
                    stock.Item(I::Herb) += 3;
                }
                Log("외부 행상 ↔ " + merchant->Name() + " / 마을 " + village.name +
                        " / 가죽 수출 " + std::to_string(hides),
                    false);
            }
        }
        Log(std::string("market village=") + village.id + " meat=" + std::to_string(prices[0]) +
                " hide=" + std::to_string(prices[1]) + " herb=" + std::to_string(prices[2]) +
                " weapon=" + std::to_string(prices[3]),
            false);
    }
}
