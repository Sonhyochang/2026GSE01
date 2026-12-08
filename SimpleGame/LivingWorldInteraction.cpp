#include "stdafx.h"
#include "LivingWorld.h"
#include <algorithm>
#include <sstream>
#include <iterator>

WorldNpcActor* LivingWorld::NearbyNpc() const
{
    auto* selected = Npc(m_Selected);
    if (selected && selected->state.alive &&
        ActorDistance(m_Player, selected->WorldPosition()) < 2.8f &&
        Sight(m_Player, selected->WorldPosition()))
    {
        return selected;
    }
    WorldNpcActor* closest = nullptr;
    float distance = 2.8f;
    for (const auto id : m_Npcs)
    {
        auto* npc = Npc(id);
        if (!npc || !npc->state.alive)
        {
            continue;
        }
        const float d = ActorDistance(m_Player, npc->WorldPosition());
        if (d < distance && Sight(m_Player, npc->WorldPosition()))
        {
            distance = d;
            closest = npc;
        }
    }
    return closest;
}

bool LivingWorld::Talk(std::string& speaker, std::string& line)
{
    auto* npc = NearbyNpc();
    if (!npc)
    {
        return false;
    }
    m_Selected = npc->Id();
    const auto& s = npc->state;
    speaker = npc->Name() + " / " + JobName(s.job);
    if (s.relationship <= -50)
    {
        line = "당신을 믿지 않소. 더는 내게 다가오지 마시오.";
    }
    else if (!s.memory.empty())
    {
        line = s.memory;
    }
    else if (s.hp < s.maxHp * 0.5f)
    {
        line = "상처가 깊어요. 약초가 있다면 H로 도와주세요.";
    }
    else
    {
        switch (s.job)
        {
            case NpcJob::Courier:
                line = s.letterId
                           ? "다른 마을에 소식을 전하러 가는 길입니다. 편지는 제가 직접 전합니다."
                           : "역참에서 편지를 기다리고 있어요. 길에서 들은 소식도 주민들에게 "
                             "전하지요.";
                break;
            case NpcJob::Hunter:
                line =
                    "숲과 북쪽 사냥터에서 고기와 가죽을 구해요. 마을에서 팔아 장비를 마련하지요.";
                break;
            case NpcJob::Farmer:
                line = "마을 밖 농경지에서 약초를 길러요. 세 이랑을 돌고 나면 시장에 내다 팔고 "
                       "집으로 돌아가지요.";
                break;
            case NpcJob::Raider:
                line = "경비 없는 길을 혼자 걷다니… 가진 것이 많아 보이는군.";
                break;
            case NpcJob::Merchant:
                line = "장터에서 저를 만나 E를 누르면 상품과 무기 강화 비용을 볼 수 있어요.";
                break;
            case NpcJob::Monk:
                line = "절이나 마을 수행터에서 M을 누르고 마음을 고르시오. 가진 것을 나누는 일도 "
                       "수행이오.";
                break;
            case NpcJob::Guard:
                line = "살해와 약탈을 목격하면 신고하시오. 수배 20부터 제지하며, 50을 넘으면 "
                       "무력으로 진압하오.";
                break;
            default:
                line =
                    "누군가는 재물을 모으고, 누군가는 마음을 닦지요. 오늘은 살아 돌아오고 싶어요.";
                break;
        }
    }
    line += " 지금은 " + std::string(ActionName(s.action)) + " 중입니다. 소지금 " +
            std::to_string(s.inventory.money) + "전, 깨달음 " +
            std::to_string(int(s.enlightenment)) + ".";
    line += " 제 집은 " + std::string(VillageById(s.villageId).name) + " " +
            std::to_string(s.homeId) + "번지입니다.";
    return true;
}

bool LivingWorld::Key(unsigned char key)
{
    using I = WorldItem;
    if (key == 'n')
    {
        m_Inspect = !m_Inspect;
        return true;
    }
    if (key == 'i')
    {
        m_ShowHudEvents = !m_ShowHudEvents;
        return true;
    }
    if (key == '\t')
    {
        const auto it = std::find(m_Npcs.begin(), m_Npcs.end(), m_Selected);
        m_Selected = it == m_Npcs.end()              ? (m_Npcs.empty() ? 0 : m_Npcs.front())
                     : std::next(it) == m_Npcs.end() ? 0
                                                     : *std::next(it);
        return true;
    }
    if (key == 'j')
    {
        m_Pk = !m_Pk;
        LogPlayer(m_Pk ? "PK 켜짐 · 마을 밖에서는 중립 주민도 겨냥합니다."
                       : "PK 꺼짐 · 마을 주민은 범죄 기록이 50을 넘을 때만 겨냥합니다.");
        return true;
    }
    if (m_PlayerHp <= 0)
    {
        return false;
    }
    if (key == 'q')
    {
        m_AutoAttack = !m_AutoAttack;
        if (!m_AutoAttack)
        {
            m_Bow = {};
            m_BowTarget = 0;
        }
        LogPlayer(m_AutoAttack ? "활 자동공격 켜짐: 사거리 안의 대상을 자동 조준합니다."
                               : "활 자동공격 멈춤");
        return true;
    }
    if (key == 'r' || key == 'y' || key == 'u')
    {
        if (auto* merchant = NearbyMerchant())
        {
            TradeWithPlayer(*merchant, key);
        }
        else
        {
            LogPlayer("장터 상인 가까이에서 E를 누르면 가격과 강화 방법을 볼 수 있습니다.");
        }
        return true;
    }
    if (key == 'x')
    {
        for (const auto id : m_Loot)
        {
            auto* loot = dynamic_cast<WorldLootActor*>(m_Scene.Find(id));
            if (loot && ActorDistance(m_Player, loot->WorldPosition()) < 2.5f &&
                Sight(m_Player, loot->WorldPosition()))
            {
                Loot(m_PlayerInventory, *loot, PlayerTarget);
                return true;
            }
        }
        LogPlayer("가까운 곳에 회수할 유품이 없습니다.");
        return true;
    }
    if (key == 'z')
    {
        if (m_PlayerInventory.Item(I::Meat) <= 0)
        {
            LogPlayer("음식이 없습니다. 사냥하거나 상인에게 구매하세요.");
        }
        else if (m_PlayerHp < m_PlayerMaxHp)
        {
            --m_PlayerInventory.Item(I::Meat);
            m_PlayerHp = std::min(m_PlayerMaxHp, m_PlayerHp + 25);
            LogPlayer("음식을 먹어 체력을 회복했습니다.");
        }
        return true;
    }
    if (key == 'h' || key == 'g')
    {
        auto* npc = NearbyNpc();
        if (key == 'g')
        {
            if (npc && m_PlayerInventory.Item(I::Meat) > 0)
            {
                --m_PlayerInventory.Item(I::Meat);
                ++npc->state.inventory.Item(I::Meat);
                npc->state.relationship = std::min(100, npc->state.relationship + 10);
                npc->state.ChangeWeight(NpcWeight::Mercy, 2);
                m_PlayerEnlightenment = std::min(100.0f, m_PlayerEnlightenment + 1);
                LogPlayer(npc->Name() + "에게 음식을 나누었습니다. 관계 +10");
            }
            else
            {
                LogPlayer("가까운 NPC와 나눌 음식이 필요합니다.");
            }
        }
        else if (m_PlayerInventory.Item(I::Herb) > 0)
        {
            if (npc && npc->state.hp < npc->state.maxHp)
            {
                --m_PlayerInventory.Item(I::Herb);
                npc->state.hp = std::min(npc->state.maxHp, npc->state.hp + 35);
                npc->state.relationship = std::min(100, npc->state.relationship + 20);
                m_PlayerEnlightenment = std::min(100.0f, m_PlayerEnlightenment + 2);
                LogPlayer(npc->Name() + "을(를) 치료했습니다. 관계 +20");
            }
            else if (m_PlayerHp < m_PlayerMaxHp)
            {
                --m_PlayerInventory.Item(I::Herb);
                m_PlayerHp = std::min(m_PlayerMaxHp, m_PlayerHp + 35);
                LogPlayer("약초로 자신을 치료했습니다.");
            }
            else
            {
                LogPlayer("치료가 필요한 대상이 없습니다.");
            }
        }
        else
        {
            LogPlayer("치료에 사용할 약초가 없습니다.");
        }
        return true;
    }
    if (key == 'm')
    {
        if (ActorDistance(m_Player, MeditationFor(NearestVillage(m_Player).id)) > 3)
        {
            LogPlayer("월명사 마당이나 각 마을 수행터에서 수행할 수 있습니다.");
        }
        else if (m_PlayerCooldown <= 0)
        {
            m_PlayerCooldown = 3;
            m_PlayerEnlightenment = std::min(100.0f, m_PlayerEnlightenment + 2);
            m_PlayerHp = std::min(m_PlayerMaxHp, m_PlayerHp + 15);
            LogPlayer("종소리에 마음을 고릅니다. 깨달음 +2, 체력 회복.");
        }
        return true;
    }
    return false;
}

bool LivingWorld::CanTradeWith(const WorldNpcActor& merchant) const
{
    return m_PlayerWanted < 20 && merchant.state.relationship > -50;
}

void LivingWorld::TradeWithPlayer(WorldNpcActor& merchant, unsigned char key)
{
    using I = WorldItem;
    if (!CanTradeWith(merchant))
    {
        LogPlayer("상인이 거래를 거절했습니다. 수배와 관계를 확인하세요.");
        return;
    }
    auto& stock = merchant.state.inventory;
    const auto before = m_Trades;
    if (key == 'r')
    {
        for (auto item : {I::Hide, I::Meat, I::Herb, I::Weapon})
        {
            const int reserve = item == I::Meat || item == I::Herb ? 1 : 0;
            while (m_PlayerInventory.Item(item) > reserve)
            {
                if (!Transfer(m_PlayerInventory,
                              stock,
                              item,
                              Price(item, false, merchant.state.villageId)))
                {
                    break;
                }
            }
        }
    }
    else if (key == 'y' || key == '1')
    {
        const auto item = key == 'y' ? I::Meat : I::Herb;
        const int price = Price(item, true, merchant.state.villageId);
        if (stock.Item(item) <= 0 || m_PlayerInventory.money < price)
        {
            LogPlayer(stock.Item(item) <= 0 ? "상인의 재고가 떨어졌습니다."
                                            : "소지금이 부족합니다.");
            return;
        }
        Transfer(stock, m_PlayerInventory, item, price);
    }
    else if (key == '2')
    {
        if (m_PlayerHp >= m_PlayerMaxHp || m_PlayerInventory.money < RestPrice)
        {
            LogPlayer(m_PlayerHp >= m_PlayerMaxHp ? "체력이 가득합니다."
                                                  : "휴식 비용이 부족합니다.");
            return;
        }
        m_PlayerInventory.money -= RestPrice;
        stock.money += RestPrice;
        RestorePlayerHealth(RestHealing);
        LogPlayer("장터에서 쉬었습니다. 체력 회복 · " + std::to_string(RestPrice) + "전 사용");
        return;
    }
    else if (key == 'u')
    {
        if (m_PlayerEquipment >= 5)
        {
            LogPlayer("이미 최대 강화 단계입니다.");
            return;
        }
        const int price = Price(I::Weapon, true, merchant.state.villageId);
        if (!m_PlayerInventory.Item(I::Weapon) &&
            (stock.Item(I::Weapon) <= 0 || m_PlayerInventory.money < price))
        {
            LogPlayer(stock.Item(I::Weapon) <= 0 ? "강화에 쓸 무기 재고가 없습니다."
                                                 : "강화에 필요한 소지금이 부족합니다.");
            return;
        }
        if (m_PlayerInventory.Item(I::Weapon) == 0)
        {
            Transfer(stock,
                     m_PlayerInventory,
                     I::Weapon,
                     Price(I::Weapon, true, merchant.state.villageId));
        }
        if (m_PlayerInventory.Item(I::Weapon) > 0)
        {
            --m_PlayerInventory.Item(I::Weapon);
            ++m_PlayerEquipment;
            m_PlayerMaxHp += 8;
            m_PlayerHp = std::min(m_PlayerMaxHp, m_PlayerHp + 8);
            m_VillageEconomies[merchant.state.villageId].trades += m_Trades - before;
            LogPlayer("무기 강화 완료: " + std::to_string(m_PlayerEquipment) + "단계");
            return;
        }
    }
    if (before != m_Trades)
    {
        m_VillageEconomies[merchant.state.villageId].trades += m_Trades - before;
        merchant.state.relationship = std::min(100, merchant.state.relationship + 5);
        LogPlayer(merchant.Name() + "과(와) 거래했습니다. 소지금 " +
                  std::to_string(m_PlayerInventory.money) + "전");
    }
    else
    {
        LogPlayer("거래 불가: 판매할 물품, 상인 재고 또는 소지금을 확인하세요.");
    }
}
