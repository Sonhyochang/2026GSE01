#include "stdafx.h"
#include "LivingWorld.h"
#include <algorithm>
#include <cmath>

namespace
{
    constexpr Color Panel{0.05f, 0.075f, 0.08f, 0.98f};
    constexpr Color Gold{0.95f, 0.77f, 0.45f, 1};
    constexpr Color Text{0.89f, 0.89f, 0.81f, 1};
    constexpr Color Muted{0.67f, 0.73f, 0.68f, 1};
    constexpr Color Red{0.94f, 0.48f, 0.37f, 1};
    constexpr float MerchantRange = 2.8f;
} // namespace

const WorldVillage* LivingWorld::NearbyBoard() const
{
    const auto& village = NearestVillage(m_Player);
    const auto board = BoardFor(village);
    return ActorDistance(m_Player, board) <= 1.6f && Sight(m_Player, board) ? &village : nullptr;
}

WorldNpcActor* LivingWorld::NearbyMerchant() const
{
    const auto& village = NearestVillage(m_Player);
    const auto market = MarketFor(village.id);
    if (ActorDistance(m_Player, market) > 5)
    {
        return nullptr;
    }
    WorldNpcActor* merchant = nullptr;
    float closest = MerchantRange;
    for (const auto id : m_Npcs)
    {
        auto* npc = Npc(id);
        if (!npc || !npc->state.alive || npc->state.job != NpcJob::Merchant ||
            npc->state.villageId != village.id || ActorDistance(npc->WorldPosition(), market) > 4)
        {
            continue;
        }
        const auto distance = ActorDistance(m_Player, npc->WorldPosition());
        if (distance < closest && Sight(m_Player, npc->WorldPosition()))
        {
            closest = distance;
            merchant = npc;
        }
    }
    return merchant;
}

bool LivingWorld::OpenVillageMenu()
{
    if (PlayerDead())
    {
        return false;
    }
    if (const auto* board = NearbyBoard())
    {
        m_OpenBoard = board;
        m_PlayerFeedbackUntil = m_Time;
        return true;
    }
    if (const auto* merchant = NearbyMerchant())
    {
        m_MarketMerchant = merchant->Id();
        m_PlayerFeedbackUntil = m_Time;
        return true;
    }
    return false;
}

void LivingWorld::CloseVillageMenu()
{
    m_OpenBoard = nullptr;
    m_MarketMerchant = 0;
}

bool LivingWorld::VillageMenuKey(unsigned char key)
{
    if (!VillageMenuOpen())
    {
        return false;
    }
    if (key == 'e' || PlayerDead())
    {
        CloseVillageMenu();
        return true;
    }
    if (m_OpenBoard && key == '1')
    {
        if (m_BountyVillage == m_OpenBoard && BanditsRemaining() == 0)
        {
            m_CompletedBounties.insert(m_OpenBoard->id);
            m_PlayerInventory.money += BountyReward;
            m_BountyVillage = nullptr;
            LogPlayer("도적 소탕 의뢰 완료 · " + std::to_string(BountyReward) + "전 획득");
            CloseVillageMenu();
        }
        else if (!m_BountyVillage && !m_CompletedBounties.count(m_OpenBoard->id))
        {
            AcceptBounty(*m_OpenBoard);
            CloseVillageMenu();
        }
    }
    if (m_MarketMerchant && (key == 'r' || key == 'y' || key == 'u' || key == '1' || key == '2'))
    {
        auto* merchant = Npc(m_MarketMerchant);
        if (merchant && merchant->state.alive &&
            ActorDistance(m_Player, merchant->WorldPosition()) < MerchantRange &&
            Sight(m_Player, merchant->WorldPosition()))
        {
            TradeWithPlayer(*merchant, key);
        }
        else
        {
            CloseVillageMenu();
            LogPlayer("상인이 자리를 비웠습니다. 가까운 상인에게 다시 말을 걸어 주세요.");
        }
    }
    return true;
}

void LivingWorld::DrawVillageMenu(Renderer& r) const
{
    if (!VillageMenuOpen())
    {
        return;
    }
    const float width = std::min(590.0f, static_cast<float>(r.Width()) - 48);
    const float left = (r.Width() - width) * 0.5f;
    const float top = (r.Height() - 336) * 0.5f;
    const float x = left + 22;
    r.Rect(left, top, width, 336, Panel);
    r.Rect(left, top, width, 3, Gold);
    r.Text(x,
           top + 32,
           m_OpenBoard ? std::string(m_OpenBoard->name) + " · 의뢰 게시판"
                       : "장터 · 거래와 무기 강화",
           Gold,
           true);
    r.Text(left + width - 88, top + 32, "E 닫기", Muted);
    r.Text(x, top + 62, "소지금 " + std::to_string(m_PlayerInventory.money) + "전", Text);
    if (m_OpenBoard)
    {
        r.Text(x, top + 105, "도적 소탕 · 보상 " + std::to_string(BountyReward) + "전", Gold);
        r.TextWrapped(x,
                      top + 138,
                      width - 44,
                      22,
                      "마을 길목을 점거한 도적 세 명을 물리치고 이 게시판에 돌아오세요. 수락하면 "
                      "야영지가 지도에 표시됩니다.",
                      Text);
        std::string status = "1 의뢰 수락";
        if (m_CompletedBounties.count(m_OpenBoard->id))
        {
            status = "이 마을의 의뢰 보상을 받았습니다.";
        }
        else if (m_BountyVillage == m_OpenBoard)
        {
            const int remaining = BanditsRemaining();
            status = remaining ? "진행 중 · 남은 도적 " + std::to_string(remaining) + "명"
                               : "1 보상 받기";
        }
        else if (m_BountyVillage)
        {
            status = std::string(m_BountyVillage->name) + "의 의뢰를 진행 중입니다.";
        }
        r.Text(x, top + 229, status, Gold);
        return;
    }
    const auto* merchant = Npc(m_MarketMerchant);
    if (!merchant)
    {
        return;
    }
    const auto& stock = merchant->state.inventory;
    const auto& village = merchant->state.villageId;
    r.Text(x,
           top + 88,
           merchant->Name() + " · 무기 +" + std::to_string(m_PlayerEquipment) + " / +5",
           Muted);
    const auto quote = [&](WorldItem item)
    {
        return std::to_string(Price(item, true, village)) + "전 · 재고 " +
               std::to_string(stock.Item(item)) + "개";
    };
    r.Text(x, top + 120, "Y  고기 1개 구매 · " + quote(WorldItem::Meat), Text);
    r.Text(x, top + 149, "1  약초 1개 구매 · " + quote(WorldItem::Herb), Text);
    r.Text(x,
           top + 178,
           "2  장터에서 휴식 · " + std::to_string(RestPrice) + "전 · 체력 최대 +" +
               std::to_string(int(RestHealing)),
           Text);
    const std::string upgrade = m_PlayerEquipment >= 5 ? "최대 강화 단계"
                                : m_PlayerInventory.Item(WorldItem::Weapon) > 0
                                    ? "보유 무기 1개 사용"
                                    : quote(WorldItem::Weapon);
    r.Text(x, top + 207, "U  무기 한 단계 강화 · " + upgrade, Gold);
    r.Text(x,
           top + 236,
           "R  전리품 일괄 판매 · 가죽 1개 " +
               std::to_string(Price(WorldItem::Hide, false, village)) + "전",
           Text);
    if (!CanTradeWith(*merchant))
    {
        r.Text(x, top + 277, "수배 또는 관계 때문에 거래할 수 없습니다.", Red);
    }
    else if (m_Time < m_PlayerFeedbackUntil)
    {
        r.TextWrapped(x, top + 270, width - 44, 20, m_PlayerFeedback, Gold);
    }
}

bool LivingWorld::IsBountyBandit(ActorId id) const
{
    return id && m_BountyVillage &&
           std::find(m_BountyTargets.begin(), m_BountyTargets.end(), id) != m_BountyTargets.end();
}

int LivingWorld::BanditsRemaining() const
{
    return static_cast<int>(std::count_if(m_BountyTargets.begin(),
                                          m_BountyTargets.end(),
                                          [](ActorId id)
                                          {
                                              return id != 0;
                                          }));
}

void LivingWorld::AcceptBounty(const WorldVillage& village)
{
    m_BountyVillage = &village;
    const char* names[] = {"길목 도적", "칼잡이 도적", "도적 우두머리"};
    const char* costumes[] = {":02", ":03", ":16"};
    const ActorPosition offsets[] = {{-2, 1}, {1, 2}, {1, -2}};
    for (std::size_t i = 0; i < m_BountyTargets.size(); ++i)
    {
        NpcState state;
        state.job = NpcJob::Raider;
        state.faction = 1;
        state.crime = 100;
        state.villageId = village.id;
        state.appearanceKey = std::string(village.id) + costumes[i];
        state.hp = state.maxHp = i == 2 ? 145.0f : 88.0f;
        const ActorPosition camp = village.banditCamp;
        state.home = {camp.x + offsets[i].x, camp.y + offsets[i].y};
        m_BountyTargets[i] =
            m_Scene.Spawn<WorldNpcActor>(0, *this, names[i], state.home, state).Id();
    }
    LogPlayer(std::string(village.name) + " 도적 소탕 의뢰 수락 · 지도에서 야영지를 찾으세요.");
}

void LivingWorld::UpdateBandit(WorldNpcActor& bandit, float dt)
{
    auto& s = bandit.state;
    const auto position = bandit.WorldPosition();
    const float distance = ActorDistance(m_Player, position);
    const bool chase = m_PlayerPresent && !PlayerDead() && !VillageFloor(m_Player.x, m_Player.y) &&
                       distance <= 8 && ActorDistance(m_Player, s.home) < 10;
    s.action = chase ? NpcAction::Attack : NpcAction::Rest;
    s.target = chase ? PlayerTarget : 0;
    if (!chase)
    {
        Move(bandit, s.home, dt);
        return;
    }
    if (distance > 1.15f || !Sight(position, m_Player))
    {
        Move(bandit, m_Player, dt);
        return;
    }
    s.visualYaw = static_cast<float>(std::atan2(m_Player.x - position.x, m_Player.y - position.y));
    if (s.cooldown <= 0)
    {
        s.cooldown = 1.25f;
        HurtPlayer(bandit.Id(), s.maxHp > 100 ? 17.0f : 11.0f);
    }
}

void LivingWorld::DefeatBandit(WorldNpcActor& bandit)
{
    auto target = std::find(m_BountyTargets.begin(), m_BountyTargets.end(), bandit.Id());
    *target = 0;
    ++m_Kills;
    bandit.Destroy();
    const int remaining = BanditsRemaining();
    LogPlayer(remaining ? "도적 처치 · 남은 도적 " + std::to_string(remaining) + "명"
                        : "소탕 완료 · 의뢰를 받은 마을 게시판에서 보상을 받으세요.");
}
