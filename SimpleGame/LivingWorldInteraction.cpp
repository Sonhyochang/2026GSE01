#include "stdafx.h"
#include "LivingWorld.h"
#include <algorithm>
#include <sstream>
#include <iterator>

WorldNpcActor* LivingWorld::NearbyNpc(bool merchantOnly) const
{
    auto* selected = Npc(m_Selected);
    if (selected && selected->state.alive &&
        (!merchantOnly || selected->state.job == NpcJob::Merchant) &&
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
        if (!npc || !npc->state.alive || (merchantOnly && npc->state.job != NpcJob::Merchant))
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
            case NpcJob::Hunter:
                line =
                    "숲과 북쪽 사냥터에서 고기와 가죽을 구해요. 마을에서 팔아 장비를 마련하지요.";
                break;
            case NpcJob::Raider:
                line = "경비 없는 길을 혼자 걷다니… 가진 것이 많아 보이는군.";
                break;
            case NpcJob::Merchant:
                line =
                    "마을 시장에서는 R로 전리품 판매, Y로 음식 구매, U로 무기 강화를 할 수 있어요.";
                break;
            case NpcJob::Monk:
                line = "월명사에서 M을 누르고 마음을 고르시오. 가진 것을 나누는 일도 수행이오.";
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
        Log(m_Pk ? "PK 모드 켜짐: Q로 중립 주민도 공격합니다."
                 : "PK 모드 꺼짐: 사냥과 정당방위만 가능합니다.");
        return true;
    }
    if (m_PlayerHp <= 0)
    {
        return false;
    }
    if (key == 'q')
    {
        if (m_PlayerCooldown > 0)
        {
            return true;
        }
        ActorId target = 0;
        float distance = 2.2f;
        auto* selected = Npc(m_Selected);
        if (selected && ActorDistance(m_Player, selected->WorldPosition()) < distance)
        {
            const bool hostile =
                selected->state.wanted > 50 || (selected->state.action == NpcAction::Attack &&
                                                selected->state.target == PlayerTarget);
            if (!m_Pk && !hostile)
            {
                Log("중립 NPC 공격은 J로 PK 모드를 켠 뒤 가능합니다.");
                return true;
            }
            if (selected->state.respawnGrace > 0)
            {
                Log("부활 보호 중인 NPC입니다.");
                return true;
            }
            target = selected->Id();
        }
        if (!target)
        {
            for (const auto id : m_Animals)
            {
                const auto* animal = Animal(id);
                if (!animal || animal->hp <= 0)
                {
                    continue;
                }
                const float d = ActorDistance(m_Player, animal->WorldPosition());
                if (d < distance && Sight(m_Player, animal->WorldPosition()))
                {
                    distance = d;
                    target = id;
                }
            }
            for (const auto id : m_Npcs)
            {
                auto* npc = Npc(id);
                if (!npc || !npc->state.alive || npc->state.respawnGrace > 0)
                {
                    continue;
                }
                const bool hostile =
                    npc->state.wanted > 50 ||
                    (npc->state.action == NpcAction::Attack && npc->state.target == PlayerTarget);
                const float d = ActorDistance(m_Player, npc->WorldPosition());
                if ((m_Pk || hostile) && d < distance && Sight(m_Player, npc->WorldPosition()))
                {
                    distance = d;
                    target = id;
                }
            }
        }
        if (!target || !Sight(m_Player, Position(target)))
        {
            Log("공격할 대상이 없습니다. 사거리 2.2타일 안으로 접근하세요.");
            return true;
        }
        m_PlayerCooldown = 0.65f;
        m_PlayerCombatTimer = 5;
        const float damage = 24.0f + m_PlayerEquipment * 6;
        if (auto* npc = Npc(target))
        {
            HurtNpc(*npc, PlayerTarget, damage);
        }
        else if (auto* animal = Animal(target))
        {
            HurtAnimal(*animal, PlayerTarget, damage);
        }
        return true;
    }
    if (key == 'r' || key == 'y' || key == 'u')
    {
        auto* merchant = NearbyNpc(true);
        if (!merchant || ActorDistance(m_Player, Market) > 5)
        {
            Log("솔내마을 시장의 상인 가까이에서 거래하세요.");
            return true;
        }
        if (m_PlayerWanted >= 20 || merchant->state.relationship <= -50)
        {
            Log("상인이 거래를 거절했습니다. 수배와 관계를 확인하세요.");
            return true;
        }
        auto& stock = merchant->state.inventory;
        const auto before = m_Trades;
        if (key == 'r')
        {
            for (auto item : {I::Hide, I::Meat, I::Herb, I::Weapon})
            {
                const int reserve = item == I::Meat || item == I::Herb ? 1 : 0;
                while (m_PlayerInventory.Item(item) > reserve)
                {
                    if (!Transfer(m_PlayerInventory, stock, item, Price(item, false)))
                    {
                        break;
                    }
                }
            }
        }
        else if (key == 'y')
        {
            Transfer(stock, m_PlayerInventory, I::Meat, Price(I::Meat, true));
        }
        else if (m_PlayerEquipment < 5)
        {
            if (m_PlayerInventory.Item(I::Weapon) == 0)
            {
                Transfer(stock, m_PlayerInventory, I::Weapon, Price(I::Weapon, true));
            }
            if (m_PlayerInventory.Item(I::Weapon) > 0)
            {
                --m_PlayerInventory.Item(I::Weapon);
                ++m_PlayerEquipment;
                m_PlayerMaxHp += 8;
                m_PlayerHp = std::min(m_PlayerMaxHp, m_PlayerHp + 8);
                Log("무기 강화 완료: " + std::to_string(m_PlayerEquipment) + "단계");
                return true;
            }
        }
        if (before != m_Trades)
        {
            merchant->state.relationship = std::min(100, merchant->state.relationship + 5);
            Log(merchant->Name() + "과(와) 거래했습니다. 소지금 " +
                std::to_string(m_PlayerInventory.money) + "전");
        }
        else
        {
            Log("거래 불가: 판매할 물품, 상인 재고 또는 소지금을 확인하세요.");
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
        Log("가까운 곳에 회수할 유품이 없습니다.");
        return true;
    }
    if (key == 'z')
    {
        if (m_PlayerInventory.Item(I::Meat) <= 0)
        {
            Log("음식이 없습니다. 사냥하거나 상인에게 구매하세요.");
        }
        else if (m_PlayerHp < m_PlayerMaxHp)
        {
            --m_PlayerInventory.Item(I::Meat);
            m_PlayerHp = std::min(m_PlayerMaxHp, m_PlayerHp + 25);
            Log("음식을 먹어 체력을 회복했습니다.");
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
                Log(npc->Name() + "에게 음식을 나누었습니다. 관계 +10");
            }
            else
            {
                Log("가까운 NPC와 나눌 음식이 필요합니다.");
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
                Log(npc->Name() + "을(를) 치료했습니다. 관계 +20");
            }
            else if (m_PlayerHp < m_PlayerMaxHp)
            {
                --m_PlayerInventory.Item(I::Herb);
                m_PlayerHp = std::min(m_PlayerMaxHp, m_PlayerHp + 35);
                Log("약초로 자신을 치료했습니다.");
            }
            else
            {
                Log("치료가 필요한 대상이 없습니다.");
            }
        }
        else
        {
            Log("치료에 사용할 약초가 없습니다.");
        }
        return true;
    }
    if (key == 'm')
    {
        if (ActorDistance(m_Player, Temple) > 3)
        {
            Log("월명사 마당에서 수행할 수 있습니다. 지도의 절 표식을 따라가세요.");
        }
        else if (m_PlayerCooldown <= 0)
        {
            m_PlayerCooldown = 3;
            m_PlayerEnlightenment = std::min(100.0f, m_PlayerEnlightenment + 2);
            m_PlayerHp = std::min(m_PlayerMaxHp, m_PlayerHp + 15);
            Log("종소리에 마음을 고릅니다. 깨달음 +2, 체력 회복.");
        }
        return true;
    }
    return false;
}
