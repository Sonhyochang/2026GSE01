#include "stdafx.h"
#include "LivingWorld.h"
#include <algorithm>
#include <cmath>

namespace
{
    constexpr float NewsLifetime = 180;

    bool Learn(std::map<std::string, VillageNews>& memory,
               const VillageNews& news,
               float now,
               const std::string& via)
    {
        if (now - news.createdAt > NewsLifetime)
        {
            return false;
        }
        const auto found = memory.find(news.villageId);
        if (found != memory.end() && found->second.id >= news.id)
        {
            return false;
        }
        auto copy = news;
        copy.receivedAt = now;
        copy.via = via;
        memory[news.villageId] = std::move(copy);
        return true;
    }
} // namespace

void LivingWorld::RefreshLocalNews()
{
    for (const auto& village : Villages())
    {
        int wanted = 0;
        int hungry = 0;
        int residents = 0;
        float enlightenment = 0;
        for (const auto id : m_Npcs)
        {
            const auto* npc = Npc(id);
            if (!npc || npc->state.villageId != village.id)
            {
                continue;
            }
            ++residents;
            wanted += npc->state.wanted >= 20 ? 1 : 0;
            hungry += npc->state.inventory.Item(WorldItem::Meat) == 0 ? 1 : 0;
            enlightenment += npc->state.enlightenment;
        }
        VillageNews news;
        news.id = m_NextNews++;
        news.villageId = village.id;
        news.createdAt = news.receivedAt = m_Time;
        news.residents = residents;
        news.vacantHomes = Vacancies(village.id);
        news.security = std::clamp(100.0f - wanted * 13.0f, 0.0f, 100.0f);
        news.commerce = std::clamp(village.commerce - hungry * 1.5f, 0.0f, 100.0f);
        news.hunting = village.hunting;
        news.spirituality = std::clamp(
            village.spirituality + enlightenment / std::max(1, residents) * 0.1f, 0.0f, 100.0f);
        news.via = "현지 주민 소식";
        m_VillageNews[village.id][village.id] = news;
        // At creation, residents know their own town only. Later reports need a visit or gossip.
        for (const auto id : m_Npcs)
        {
            auto* npc = Npc(id);
            if (npc && npc->state.villageId == village.id && npc->state.knownNews.empty())
            {
                Learn(npc->state.knownNews, news, m_Time, "입주 안내");
            }
        }
    }
}

void LivingWorld::QueueLetters()
{
    for (const auto& village : Villages())
    {
        std::vector<const WorldVillage*> neighbors;
        for (const auto& other : Villages())
        {
            if (std::string(other.id) != village.id &&
                ActorDistance(village.center, other.center) <= 57)
            {
                neighbors.push_back(&other);
            }
        }
        const auto& target = *neighbors[m_DispatchRound % neighbors.size()];
        const bool pending = std::any_of(m_Letters.begin(),
                                         m_Letters.end(),
                                         [&](const auto& letter)
                                         {
                                             return letter.from == village.id &&
                                                    letter.to == target.id &&
                                                    letter.state != LetterState::Delivered;
                                         });
        if (pending)
        {
            continue;
        }
        WorldLetter letter;
        letter.id = m_NextLetter++;
        letter.from = village.id;
        letter.to = target.id;
        letter.createdAt = m_Time;
        letter.news = m_VillageNews.at(village.id).at(village.id);
        m_Letters.push_back(letter);
        Log("letter_queued id=" + std::to_string(letter.id) + " from=" + letter.from +
                " to=" + letter.to,
            false);
    }
    ++m_DispatchRound;
    while (m_Letters.size() > 96)
    {
        const auto old = std::find_if(m_Letters.begin(),
                                      m_Letters.end(),
                                      [](const auto& letter)
                                      {
                                          return letter.state == LetterState::Delivered;
                                      });
        if (old == m_Letters.end())
        {
            break;
        }
        m_Letters.erase(old);
    }
}

void LivingWorld::ShareNews(WorldNpcActor& npc, const std::string& villageId)
{
    auto& board = m_VillageNews[villageId];
    for (const auto& entry : npc.state.knownNews)
    {
        if (entry.first != villageId && Learn(board, entry.second, m_Time, "구전: " + npc.Name()))
        {
            Log("rumor_arrived village=" + villageId + " source=" + entry.first +
                    " carrier=" + npc.Name(),
                false);
        }
    }
    for (const auto& entry : board)
    {
        Learn(npc.state.knownNews, entry.second, m_Time, entry.second.via);
    }
}

float LivingWorld::NewsPreference(const NpcState& state, const VillageNews& news) const
{
    using W = NpcWeight;
    return (state.Weight(W::Trade) + state.Weight(W::Wealth)) / 200 * news.commerce * 0.45f +
           state.Weight(W::Hunt) / 100 * news.hunting * 0.35f +
           (state.Weight(W::Enlightenment) + state.Weight(W::Faith)) / 200 * news.spirituality *
               0.45f +
           state.Weight(W::Survival) / 100 * news.security * 0.25f +
           state.Weight(W::Plunder) / 100 * (100 - news.security) * 0.25f;
}

void LivingWorld::ConsiderMigration(WorldNpcActor& npc)
{
    auto& s = npc.state;
    if (s.job == NpcJob::Courier || s.migrationCooldown > 0 || !s.migrationTarget.empty() ||
        s.threat || s.hp < s.maxHp * 0.65f || s.respawnGrace > 0)
    {
        return;
    }
    s.migrationCooldown = Random(20, 40);
    int leaving = 0;
    for (const auto id : m_Npcs)
    {
        const auto* other = Npc(id);
        if (other && other->state.villageId == s.villageId && !other->state.migrationTarget.empty())
        {
            ++leaving;
        }
    }
    if (Residents(s.villageId) - leaving <= 26)
    {
        return;
    }
    const auto homeNews = s.knownNews.find(s.villageId);
    if (homeNews == s.knownNews.end() || m_Time - homeNews->second.createdAt > NewsLifetime)
    {
        return;
    }
    const VillageNews* best = nullptr;
    float benefit =
        6 + s.Weight(NpcWeight::Loyalty) * 0.05f - s.Weight(NpcWeight::Exploration) * 0.03f;
    const float localValue = NewsPreference(s, homeNews->second);
    for (const auto& entry : s.knownNews)
    {
        const auto& news = entry.second;
        if (entry.first == s.villageId || m_Time - news.createdAt > NewsLifetime ||
            news.vacantHomes <= 0)
        {
            continue;
        }
        const float gain = NewsPreference(s, news) - localValue;
        if (gain > benefit)
        {
            benefit = gain;
            best = &news;
        }
    }
    if (!best)
    {
        return;
    }
    // Preferences read heard reports. Actual availability is checked only when reserving a home.
    if (Residents(best->villageId, true) >= 34)
    {
        return;
    }
    auto* house = VacantHouse(best->villageId);
    if (!house)
    {
        return;
    }
    house->reservedBy = npc.Id();
    s.reservedHome = house->id;
    s.migrationTarget = best->villageId;
    s.migrationReason = std::string(VillageById(best->villageId).name) + " 소식(" + best->via +
                        "): 장사 " + std::to_string(int(best->commerce)) + ", 사냥 " +
                        std::to_string(int(best->hunting)) + ", 수행 " +
                        std::to_string(int(best->spirituality));
    s.memory = s.migrationReason + "이 제 성향에 맞아 이사하기로 했습니다.";
    s.path.clear();
    s.pathTimer = 0;
    s.journeyTime = 0;
    s.migrationCooldown = 180;
    Log(npc.Name() + "이(가) " + VillageById(s.migrationTarget).name + "로 이사를 떠납니다.");
    Log("migration_depart npc=" + std::to_string(npc.Id()) + " news=" + std::to_string(best->id) +
            " from=" + s.villageId + " to=" + s.migrationTarget +
            " home=" + std::to_string(house->id) + " benefit=" + std::to_string(benefit),
        false);
}

void LivingWorld::CancelJourney(WorldNpcActor& npc, const char* reason)
{
    auto& s = npc.state;
    if (!s.migrationTarget.empty())
    {
        if (auto* house = House(s.reservedHome))
        {
            if (house->reservedBy == npc.Id())
            {
                house->reservedBy = 0;
            }
        }
        Log("migration_cancel npc=" + std::to_string(npc.Id()) + " reason=" + reason, false);
        s.memory = "길이 여의치 않아 이사를 미루고 원래 집으로 돌아갑니다.";
        s.migrationTarget.clear();
        s.reservedHome = 0;
        s.migrationCooldown = 120;
    }
    if (s.letterId)
    {
        for (auto& letter : m_Letters)
        {
            if (letter.id == s.letterId && letter.carrier == npc.Id() &&
                letter.state == LetterState::Carried)
            {
                letter.state = LetterState::Queued;
                letter.carrier = 0;
                Log("letter_requeued id=" + std::to_string(letter.id) + " reason=" + reason, false);
                break;
            }
        }
        s.letterId = 0;
    }
    s.journeyTime = 0;
    s.path.clear();
    s.pathTimer = 0;
    s.decisionTimer = 0;
}

bool LivingWorld::UpdateJourney(WorldNpcActor& npc, float dt)
{
    auto& s = npc.state;
    if (s.letterId || !s.migrationTarget.empty())
    {
        s.journeyTime += dt;
        if (s.journeyTime > 240)
        {
            CancelJourney(npc, "travel_timeout");
            return false;
        }
    }
    // Survival and combat can interrupt a journey without losing its reservation or letter.
    if (s.threat || s.hp < s.maxHp * 0.5f || s.stamina < 20 || s.respawnGrace > 0 ||
        (s.action == NpcAction::Rest && (s.stamina < 65 || s.hp < s.maxHp * 0.8f)))
    {
        if (s.action == NpcAction::Deliver || s.action == NpcAction::Migrate)
        {
            s.decisionTimer = 0;
        }
        return false;
    }
    const auto setAction = [&](NpcAction action)
    {
        if (s.action != action)
        {
            s.path.clear();
            s.pathTimer = 0;
        }
        s.action = action;
        s.target = 0;
        s.scores.fill(-1000);
        s.scores[static_cast<int>(action)] = 250;
    };
    if (!s.migrationTarget.empty())
    {
        auto* destination = House(s.reservedHome);
        if (!destination || destination->reservedBy != npc.Id() || destination->resident)
        {
            CancelJourney(npc, "reservation_lost");
            return false;
        }
        setAction(NpcAction::Migrate);
        Move(npc, destination->entrance, dt);
        if (ActorDistance(npc.WorldPosition(), destination->entrance) < 0.8f)
        {
            const std::string previous = s.villageId;
            if (auto* old = House(s.homeId))
            {
                if (old->resident == npc.Id())
                {
                    old->resident = 0;
                }
            }
            destination->resident = npc.Id();
            destination->reservedBy = 0;
            s.homeId = destination->id;
            s.home = destination->entrance;
            s.villageId = s.migrationTarget;
            s.farmStop = FarmStop::Field;
            s.farmRow = 0;
            s.memory = std::string(VillageById(s.villageId).name) +
                       " 소식을 듣고 이곳으로 이사했어요. 새집에서 다시 시작합니다.";
            s.migrationTarget.clear();
            s.reservedHome = 0;
            s.journeyTime = 0;
            s.migrationCooldown = Random(180, 260);
            s.path.clear();
            s.decisionTimer = 0;
            ++m_Migrations;
            Log(npc.Name() + "이(가) " + VillageById(s.villageId).name + "의 새집에 입주했습니다.");
            Log("migration_arrive npc=" + std::to_string(npc.Id()) + " from=" + previous +
                    " to=" + s.villageId + " home=" + std::to_string(s.homeId),
                false);
        }
        return true;
    }
    if (s.job != NpcJob::Courier)
    {
        return false;
    }
    if (!s.letterId)
    {
        if (s.inventory.Item(WorldItem::Meat) == 0)
        {
            return false;
        }
        const auto post = MarketFor(s.villageId);
        if (ActorDistance(npc.WorldPosition(), post) > 3)
        {
            setAction(NpcAction::Deliver);
            Move(npc, post, dt);
            return true;
        }
        for (auto& letter : m_Letters)
        {
            if (letter.from != s.villageId || letter.state != LetterState::Queued)
            {
                continue;
            }
            letter.carrier = npc.Id();
            letter.state = LetterState::Carried;
            s.letterId = letter.id;
            s.journeyTime = 0;
            s.path.clear();
            s.pathTimer = 0;
            Learn(s.knownNews, letter.news, m_Time, "수령한 편지");
            Log("letter_pickup id=" + std::to_string(letter.id) + " carrier=" + npc.Name(), false);
            break;
        }
        if (!s.letterId)
        {
            setAction(NpcAction::Idle);
            s.stamina = std::min(100.0f, s.stamina + dt * 4);
            return true;
        }
    }
    for (auto& letter : m_Letters)
    {
        if (letter.id != s.letterId)
        {
            continue;
        }
        const auto destination = MarketFor(letter.to);
        setAction(NpcAction::Deliver);
        Move(npc, destination, dt);
        if (ActorDistance(npc.WorldPosition(), destination) < 2)
        {
            Learn(m_VillageNews[letter.to], letter.news, m_Time, "편지: " + npc.Name());
            letter.state = LetterState::Delivered;
            letter.deliveredAt = m_Time;
            s.letterId = 0;
            s.journeyTime = 0;
            s.inventory.money += 8; // Explicit village postal-service wage, not a trade transfer.
            ++m_DeliveredLetters;
            ShareNews(npc, letter.to);
            Log(npc.Name() + "이(가) " + VillageById(letter.to).name + "에 편지를 전했습니다.");
            Log("letter_delivered id=" + std::to_string(letter.id) +
                    " duration_s=" + std::to_string(m_Time - letter.createdAt) + " wage=8",
                false);
        }
        return true;
    }
    s.letterId = 0;
    return false;
}

void LivingWorld::UpdateCommunications(float dt)
{
    m_NewsTimer += dt;
    m_SocialTimer += dt;
    if (m_NewsTimer >= 30)
    {
        m_NewsTimer -= 30;
        RefreshLocalNews();
        QueueLetters();
    }
    if (m_SocialTimer < 4)
    {
        return;
    }
    m_SocialTimer -= 4;
    for (const auto id : m_Npcs)
    {
        auto* npc = Npc(id);
        if (!npc || !npc->state.alive)
        {
            continue;
        }
        const auto& local = NearestVillage(npc->WorldPosition());
        if (ActorDistance(npc->WorldPosition(), MarketFor(local.id)) < 4)
        {
            ShareNews(*npc, local.id);
        }
    }
    // Gossip is local and needs line of sight; there is no global broadcast to residents.
    for (std::size_t i = 0; i < m_Npcs.size(); ++i)
    {
        auto* a = Npc(m_Npcs[i]);
        if (!a || !a->state.alive)
        {
            continue;
        }
        for (std::size_t k = i + 1; k < m_Npcs.size(); ++k)
        {
            auto* b = Npc(m_Npcs[k]);
            if (!b || !b->state.alive ||
                ActorDistance(a->WorldPosition(), b->WorldPosition()) > 3 ||
                !Sight(a->WorldPosition(), b->WorldPosition()))
            {
                continue;
            }
            for (const auto& entry : a->state.knownNews)
            {
                Learn(b->state.knownNews, entry.second, m_Time, "구전: " + a->Name());
            }
            for (const auto& entry : b->state.knownNews)
            {
                Learn(a->state.knownNews, entry.second, m_Time, "구전: " + b->Name());
            }
        }
        ConsiderMigration(*a);
    }
}
