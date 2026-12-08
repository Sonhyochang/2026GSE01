#include "stdafx.h"
#include "LivingWorld.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iterator>
#include <sstream>

namespace
{
    const Color Ink{0.04f, 0.065f, 0.075f, 0.94f}, Pale{0.86f, 0.88f, 0.8f, 1},
        Gold{0.93f, 0.71f, 0.4f, 1}, Muted{0.53f, 0.66f, 0.64f, 1};

    Color JobColor(NpcJob job)
    {
        switch (job)
        {
            case NpcJob::Hunter:
                return {0.35f, 0.58f, 0.35f, 1};
            case NpcJob::Raider:
                return {0.7f, 0.24f, 0.19f, 1};
            case NpcJob::Merchant:
                return {0.73f, 0.56f, 0.23f, 1};
            case NpcJob::Monk:
                return {0.54f, 0.57f, 0.7f, 1};
            case NpcJob::Guard:
                return {0.25f, 0.49f, 0.73f, 1};
            case NpcJob::Courier:
                return {0.7f, 0.43f, 0.8f, 1};
            case NpcJob::Farmer:
                return {0.67f, 0.69f, 0.36f, 1};
            default:
                return {0.54f, 0.46f, 0.39f, 1};
        }
    }
} // namespace

const char* LivingWorld::JobName(NpcJob job)
{
    const char* names[] = {"사냥꾼", "약탈자", "상인", "수행자", "경비병", "주민", "전령", "농부"};
    static_assert(std::size(names) == static_cast<int>(NpcJob::Count));
    return names[static_cast<int>(job)];
}

const char* LivingWorld::ActionName(NpcAction action)
{
    const char* names[] = {"대기",
                           "사냥",
                           "거래",
                           "전투",
                           "유품 회수",
                           "도주",
                           "휴식",
                           "수행",
                           "순찰",
                           "약초 채집",
                           "치료",
                           "편지 배달",
                           "이주",
                           "약초 농사",
                           "소매치기"};
    static_assert(std::size(names) == static_cast<int>(NpcAction::Count));
    return names[static_cast<int>(action)];
}

void LivingWorld::DrawNpc(const WorldNpcActor& npc, const SceneView& view) const
{
    auto& r = view.renderer;
    const auto& s = npc.state;
    const auto p = view.Project(npc.WorldPosition(), Elevation(npc.WorldPosition()));
    const float z = view.zoom;
    const std::string& clip = s.visualClip;
    const ModelMath::Vec4 tint =
        s.flash > 0 ? ModelMath::Vec4{1.5f, 1.2f, 1.1f, 1} : ModelMath::Vec4{1, 1, 1, 1};
    if (r.Appearance(
            s.appearanceKey,
            s.appearanceSourceName,
            view.ModelAt(npc.WorldPosition(), Elevation(npc.WorldPosition()), 0.5f, s.visualYaw),
            clip,
            s.animationTime,
            tint))
    {
        return;
    }
    const Color cloak = s.flash > 0 ? Color{1, 0.8f, 0.6f, 1} : JobColor(s.job);
    r.Ellipse(p.x, p.y + 2 * z, 10 * z, 4 * z, {0, 0, 0, 0.32f});
    r.Quad({p.x - 6 * z, p.y - 26 * z},
           {p.x + 6 * z, p.y - 26 * z},
           {p.x + 10 * z, p.y - 4 * z},
           {p.x - 10 * z, p.y - 4 * z},
           cloak);
    r.Rect(p.x - 6 * z, p.y - 5 * z, 4 * z, 7 * z, {0.15f, 0.14f, 0.13f, 1});
    r.Rect(p.x + 2 * z, p.y - 5 * z, 4 * z, 7 * z, {0.15f, 0.14f, 0.13f, 1});
    r.Ellipse(p.x, p.y - 32 * z, 6 * z, 7 * z, {0.74f, 0.63f, 0.47f, 1});
    if (s.job != NpcJob::Monk)
    {
        r.Rect(p.x - 7 * z, p.y - 39 * z, 14 * z, 5 * z, {0.14f, 0.15f, 0.17f, 1});
    }
    if (s.job == NpcJob::Hunter || s.job == NpcJob::Raider || s.job == NpcJob::Guard)
    {
        r.Line({p.x + 9 * z, p.y - 25 * z},
               {p.x + 14 * z, p.y - 5 * z},
               s.job == NpcJob::Hunter ? Gold : Pale,
               2 * z);
    }
    if (s.job == NpcJob::Merchant)
    {
        r.Rect(p.x - 13 * z, p.y - 19 * z, 8 * z, 13 * z, {0.42f, 0.26f, 0.12f, 1});
    }
    if (s.job == NpcJob::Courier)
    {
        r.Rect(p.x + 5 * z, p.y - 24 * z, 12 * z, 9 * z, Pale);
        r.Line({p.x + 5 * z, p.y - 24 * z}, {p.x + 11 * z, p.y - 19 * z}, Gold, z);
        r.Line({p.x + 11 * z, p.y - 19 * z}, {p.x + 17 * z, p.y - 24 * z}, Gold, z);
    }
    if (s.action == NpcAction::Migrate)
    {
        r.Ellipse(p.x - 11 * z, p.y - 22 * z, 7 * z, 9 * z, {0.56f, 0.4f, 0.24f, 1});
    }
    if (s.action == NpcAction::Meditate)
    {
        r.Ellipse(p.x, p.y - 45 * z, 3 * z, 3 * z, {0.7f, 0.83f, 0.48f, 1, 2});
    }
}

void LivingWorld::DrawAnimal(const WorldAnimalActor& animal, const SceneView& view) const
{
    auto& r = view.renderer;
    const auto p = view.Project(animal.WorldPosition(), Elevation(animal.WorldPosition()));
    const float z = view.zoom;
    if (animal.hp <= 0)
    {
        r.Ellipse(p.x, p.y, 7 * z, 3 * z, {0.2f, 0.12f, 0.1f, 0.4f});
        return;
    }
    const auto binding = r.Assets().Binding(animal.species);
    ModelStyle style;
    if (animal.flash > 0)
    {
        style.tint = {1.6f, 1.3f, 1.2f, 1};
    }
    const bool modeled = !binding.empty() && view.Model(binding,
                                                        animal.WorldPosition(),
                                                        Elevation(animal.WorldPosition()),
                                                        0.5f * animal.WorldScale(),
                                                        animal.visualYaw,
                                                        style,
                                                        animal.visualClip,
                                                        animal.animationTime);
    if (!modeled)
    {
        const auto bodyPoint =
            view.Project(animal.strike.FallbackPosition(animal.WorldPosition(), animal.visualYaw),
                         Elevation(animal.WorldPosition()));
        const Color body = animal.flash > 0 ? Pale
                           : animal.spirit  ? Color{0.31f, 0.68f, 0.69f, 0.7f, 1.8f}
                                            : Color{0.4f, 0.31f, 0.25f, 1};
        r.Ellipse(bodyPoint.x, bodyPoint.y + 2 * z, 13 * z, 5 * z, {0, 0, 0, 0.3f});
        r.Ellipse(bodyPoint.x, bodyPoint.y - 9 * z, 14 * z, 9 * z, body);
        r.Ellipse(bodyPoint.x + 12 * z, bodyPoint.y - 8 * z, 7 * z, 6 * z, body);
        r.Rect(bodyPoint.x - 9 * z, bodyPoint.y - 4 * z, 4 * z, 7 * z, body);
        r.Rect(bodyPoint.x + 5 * z, bodyPoint.y - 4 * z, 4 * z, 7 * z, body);
        r.Rect(bodyPoint.x + 13 * z, bodyPoint.y - 12 * z, 2 * z, 2 * z, Gold);
    }
    if (animal.hp < (animal.spirit ? 75 : 45))
    {
        view.Bar(p.x - 15 * z, p.y - 25 * z, 30 * z, animal.hp / (animal.spirit ? 75 : 45), Gold);
    }
}

void LivingWorld::DrawLabels(const SceneView& view) const
{
    for (const auto& house : m_Houses)
    {
        if (ActorDistance(house.entrance, m_Player) > 4 || !view.Visible(house.position, 90))
        {
            continue;
        }
        const auto* owner = Npc(house.resident ? house.resident : house.reservedBy);
        const std::string label =
            owner ? owner->Name() + (house.resident ? "의 집" : " · 입주 예정") : "빈집";
        const auto p = view.Project(house.position, Elevation(house.position) + 83);
        view.renderer.Text(p.x - 38, p.y, label + " #" + std::to_string(house.id), Muted);
    }
    for (const auto id : m_Npcs)
    {
        const auto* npc = Npc(id);
        if (!npc || !view.Visible(npc->WorldPosition(), 40) ||
            (id != m_Selected && ActorDistance(npc->WorldPosition(), m_Player) > 6))
        {
            continue;
        }
        const auto& s = npc->state;
        const auto foot = view.Project(npc->WorldPosition(), Elevation(npc->WorldPosition()));
        const float z = view.zoom;
        if (s.respawnGrace > 0)
        {
            view.Ring(npc->WorldPosition(), 0.4f, {0.4f, 0.9f, 1, 0.8f, 2});
        }
        if (s.hp < s.maxHp || id == m_Selected)
        {
            view.Bar(foot.x - 17 * z, foot.y - 55 * z, 34 * z, s.hp / s.maxHp, JobColor(s.job));
        }
        if (id == m_Selected)
        {
            view.Ring(npc->WorldPosition(), 0.55f, Gold, 1.5f);
        }
        if (s.action == NpcAction::Farm && !s.moving && s.actionTimer > 0)
        {
            const float swing = std::sin(s.actionTimer * 5);
            const Point grip{foot.x + 6 * z, foot.y - 16 * z};
            const Point blade{grip.x + (10 + 4 * swing) * z, grip.y + (5 + 10 * swing) * z};
            view.renderer.Line(grip, blade, {0.62f, 0.44f, 0.24f, 1}, 2 * z);
            view.renderer.Line(blade, {blade.x - 4 * z, blade.y + 3 * z}, Pale, 3 * z);
        }
        const auto p = view.Project(npc->WorldPosition(), Elevation(npc->WorldPosition()) + 59);
        std::string label = npc->Name();
        if (s.action == NpcAction::Farm || s.action == NpcAction::Hunt ||
            s.action == NpcAction::Steal)
        {
            label += " · ";
            label += s.action == NpcAction::Farm && s.actionTimer == 0 ? "밭으로 이동"
                                                                       : ActionName(s.action);
        }
        view.renderer.Text(p.x - 22, p.y, label, id == m_Selected ? Gold : Pale);
    }
    if (m_BountyVillage && BanditsRemaining())
    {
        const auto camp = m_BountyVillage->banditCamp;
        if (view.Visible(camp, 100))
        {
            const auto p = view.Project(camp, Elevation(camp) + 112);
            view.renderer.Text(p.x - 43, p.y, "도적 야영지", {1, 0.51f, 0.31f, 1});
        }
        for (const auto id : m_BountyTargets)
        {
            const auto* npc = Npc(id);
            if (!npc || !view.Visible(npc->WorldPosition(), 60))
            {
                continue;
            }
            const auto position = npc->WorldPosition();
            const auto p = view.Project(position, Elevation(position) + 54);
            const Color red{1, 0.51f, 0.31f, 1};
            view.Bar(p.x - 18, p.y, 36, npc->state.hp / npc->state.maxHp, red);
            view.renderer.Text(p.x - 35, p.y - 5, npc->Name(), red);
        }
    }
}

void LivingWorld::DrawRoster(Renderer& r) const
{
    const int rows = std::clamp((r.Height() - 345) / 41, 0, 6);
    if (!rows)
    {
        return;
    }

    const auto& village = NearestVillage(m_Player);

    struct Resident
    {
        const WorldNpcActor* npc;
        float distance;
    };

    std::vector<Resident> residents;
    for (const auto id : m_Npcs)
    {
        const auto* npc = Npc(id);
        if (npc && npc->state.villageId == village.id)
        {
            residents.push_back({npc, ActorDistance(m_Player, npc->WorldPosition())});
        }
    }
    std::sort(residents.begin(),
              residents.end(),
              [this](const Resident& a, const Resident& b)
              {
                  const bool aSelected = a.npc->Id() == m_Selected;
                  const bool bSelected = b.npc->Id() == m_Selected;
                  if (aSelected != bSelected)
                  {
                      return aSelected;
                  }
                  return a.distance == b.distance ? a.npc->Id() < b.npc->Id()
                                                  : a.distance < b.distance;
              });

    const int count = std::min(rows, static_cast<int>(residents.size()));
    constexpr Color Row{0.085f, 0.12f, 0.13f, 0.94f};
    constexpr Color SelectedRow{0.27f, 0.22f, 0.14f, 0.95f};
    constexpr Color BarTrack{0.045f, 0.060f, 0.065f, 1};
    constexpr Color Healthy{0.50f, 0.72f, 0.49f, 1};
    constexpr Color Injured{0.87f, 0.44f, 0.32f, 1};
    r.Rect(18, 94, 250, float(count * 41 + 44), Ink);
    for (int i = 0; i < count; ++i)
    {
        const auto& npc = *residents[i].npc;
        const auto& s = npc.state;
        const bool selected = npc.Id() == m_Selected;
        const float top = 131.0f + i * 41;
        const float hp = std::clamp(s.hp / s.maxHp, 0.0f, 1.0f);
        r.Rect(27, top, 232, 38, selected ? SelectedRow : Row);
        r.Rect(27, top, 3, 38, selected ? Gold : JobColor(s.job));
        r.Rect(191, top + 25, 58, 6, BarTrack);
        if (hp > 0)
        {
            r.Rect(191, top + 25, 58 * hp, 6, hp > 0.4f ? Healthy : Injured);
        }
    }
    r.Text(30, 119, std::string(village.name) + " 주민", Gold, true);
    r.Text(188, 119, std::to_string(count) + "/" + std::to_string(residents.size()), Muted);
    if (!count)
    {
        r.Text(30, 134, "등록된 주민이 없습니다.", Muted);
    }
    for (int i = 0; i < count; ++i)
    {
        const auto& npc = *residents[i].npc;
        const float top = 131.0f + i * 41;
        r.Text(38, top + 15, npc.Name(), npc.Id() == m_Selected ? Gold : Pale);
        r.Text(160, top + 15, JobName(npc.state.job), Muted);
        r.Text(38, top + 33, ActionName(npc.state.action), Pale);
        r.Text(160, top + 33, "체력", Muted);
    }
}

void LivingWorld::DrawHud(Renderer& r, float fireArrowCooldown) const
{
    const float width = float(r.Width()), height = float(r.Height());
    r.Rect(0, 0, width, 82, Ink);
    r.Text(22, 28, std::string(NearestVillage(m_Player).name) + " · 살아가는 사람들", Gold, true);
    std::string status = "체력 " + std::to_string(int(m_PlayerHp)) + "/" +
                         std::to_string(int(m_PlayerMaxHp)) + "   소지금 " +
                         std::to_string(m_PlayerInventory.money) + "전   무기 +" +
                         std::to_string(m_PlayerEquipment) + "   깨달음 " +
                         std::to_string(int(m_PlayerEnlightenment));
    r.Text(22, 51, status, Pale);
    r.Text(22,
           73,
           "고기 " + std::to_string(m_PlayerInventory.Item(WorldItem::Meat)) + "  가죽 " +
               std::to_string(m_PlayerInventory.Item(WorldItem::Hide)) + "  약초 " +
               std::to_string(m_PlayerInventory.Item(WorldItem::Herb)) + "  무기 " +
               std::to_string(m_PlayerInventory.Item(WorldItem::Weapon)) + "   |   NPC " +
               std::to_string(m_Npcs.size()) + "명 · 즉시 부활 / 몹 5~7초 리젠",
           Muted);
    r.Text(width - 370,
           28,
           std::string("PK ") + (m_Pk ? "켜짐" : "꺼짐") + "   수배 " +
               std::to_string(int(m_PlayerWanted)) + "   범죄 " +
               std::to_string(int(m_PlayerCrime)),
           m_Pk ? Color{1, 0.45f, 0.3f, 1} : Gold);
    r.Text(width - 370,
           51,
           "마을 치안 " + std::to_string(int(m_Stability)) + "   거래 " + std::to_string(m_Trades) +
               "회",
           Pale);
    std::ostringstream bowStatus;
    bowStatus << "활 자동공격 " << (m_AutoAttack ? "켜짐" : "멈춤") << " · 사거리 " << std::fixed
              << std::setprecision(1) << BowRange() << "타일 · Q 전환";
    r.Text(width - 370, 73, bowStatus.str(), m_AutoAttack ? Gold : Muted);
    FireArrow::DrawStatus(r, width - 175, 51, fireArrowCooldown);
    if (m_Inspect)
    {
        DrawRoster(r);
    }
    const auto* selected = Npc(m_Selected);
    if (!selected)
    {
        selected = NearbyNpc();
    }
    if (selected && m_Inspect)
    {
        const auto& s = selected->state;
        const float x = width - 342;
        r.Rect(x - 12, 94, 324, 285, Ink);
        r.Text(x, 119, selected->Name() + " / " + JobName(s.job), Gold, true);
        r.Text(x,
               145,
               "행동: " + std::string(ActionName(s.action)) + " / 거리 " +
                   std::to_string(int(ActorDistance(m_Player, selected->WorldPosition()))) + "타일",
               Pale);
        r.Text(x,
               168,
               "체력 " + std::to_string(int(s.hp)) + "/" + std::to_string(int(s.maxHp)) +
                   "  기력 " + std::to_string(int(s.stamina)),
               Pale);
        r.Text(x,
               191,
               "자산 " + std::to_string(Assets(s.inventory, s.villageId)) + "전  장비 +" +
                   std::to_string(s.equipment) + "  숙련 " + std::to_string(int(s.skill)),
               Pale);
        r.Text(x,
               214,
               "깨달음 " + std::to_string(int(s.enlightenment)) + "  신앙 " +
                   std::to_string(int(s.faith)),
               Pale);
        r.Text(x,
               237,
               "관계 " + std::to_string(s.relationship) + "  범죄 " + std::to_string(int(s.crime)) +
                   "  수배 " + std::to_string(int(s.wanted)),
               Pale);
        r.Text(x,
               260,
               "약탈 " + std::to_string(int(s.Weight(NpcWeight::Plunder))) + "  사냥 " +
                   std::to_string(int(s.Weight(NpcWeight::Hunt))) + "  거래 " +
                   std::to_string(int(s.Weight(NpcWeight::Trade))),
               Muted);
        r.Text(x,
               283,
               "탐욕 " + std::to_string(int(s.Weight(NpcWeight::Greed))) + "  자비 " +
                   std::to_string(int(s.Weight(NpcWeight::Mercy))) + "  경비위험 " +
                   std::to_string(int(s.guardRisk)),
               Muted);
        r.Text(x,
               306,
               "고기 " + std::to_string(s.inventory.Item(WorldItem::Meat)) + "  가죽 " +
                   std::to_string(s.inventory.Item(WorldItem::Hide)) + "  약초 " +
                   std::to_string(s.inventory.Item(WorldItem::Herb)),
               Muted);
        r.Text(x,
               330,
               std::string(VillageById(s.villageId).name) + " " + std::to_string(s.homeId) +
                   "번지" +
                   (s.migrationTarget.empty()
                        ? ""
                        : " → " + std::string(VillageById(s.migrationTarget).name)),
               Gold);
        r.Text(x,
               354,
               s.respawnGrace > 0 ? "부활 보호 중 · 5초" : "E 대화  G 음식 선물  H 치료",
               Muted);
    }
    // Compact geographic map; simulation continues beyond the visible chunk window.
    const float mapX = width - 180, mapY = height - 302, scale = 68.0f / NavRadius;
    r.Rect(mapX - 77, mapY - 71, 154, 154, Ink);
    const auto mark = [&](ActorPosition p, float size, Color c)
    {
        if (std::abs(p.x) <= NavRadius && std::abs(p.y) <= NavRadius)
        {
            r.Rect(mapX + float(p.x) * scale - size / 2,
                   mapY + float(p.y) * scale - size / 2,
                   size,
                   size,
                   c);
        }
    };
    for (const auto& road : Roads())
    {
        r.Line({mapX + float(road.first.x) * scale, mapY + float(road.first.y) * scale},
               {mapX + float(road.second.x) * scale, mapY + float(road.second.y) * scale},
               Muted);
    }
    for (const auto& village : Villages())
    {
        mark(village.center, 5, Gold);
        mark(MeditationFor(village.id), 3, {0.7f, 0.7f, 1, 1});
        mark(village.farm, 5, {0.53f, 0.79f, 0.32f, 1});
    }
    mark(Forest, 6, {0.3f, 0.7f, 0.3f, 1});
    mark(HuntingGround, 6, {0.3f, 0.7f, 0.3f, 1});
    mark(Battlefield, 6, {0.9f, 0.3f, 0.2f, 1});
    mark(Temple, 7, {0.7f, 0.7f, 1, 1});
    for (auto id : m_Npcs)
    {
        if (const auto* npc = Npc(id))
        {
            mark(npc->WorldPosition(), 2, JobColor(npc->state.job));
        }
    }
    mark(m_Player, 6, Pale);
    r.Text(mapX - 72, mapY + 91, "금 마을 · 초록 농장", Muted);
    if (m_BountyVillage)
    {
        const auto remaining = BanditsRemaining();
        const auto destination =
            remaining ? m_BountyVillage->banditCamp : BoardFor(*m_BountyVillage);
        const Color red{1, 0.51f, 0.31f, 1};
        mark(destination, 6, red);
        const int distance = static_cast<int>(std::ceil(ActorDistance(m_Player, destination)));
        r.Text(width - 256,
               mapY + 112,
               remaining ? "소탕 " + std::to_string(3 - remaining) + "/3 · " +
                               std::to_string(distance) + "타일"
                         : "보상 · " + std::string(m_BountyVillage->name) + " 게시판",
               red);
    }
    if (!VillageMenuOpen())
    {
        const char* prompt = NearbyBoard()      ? "E  의뢰 게시판"
                             : NearbyMerchant() ? "E  상점 · 구매 / 강화"
                                                : nullptr;
        if (prompt)
        {
            r.Rect(width * 0.5f - 110, 94, 220, 32, Ink);
            r.Text(width * 0.5f - 94, 115, prompt, Gold);
        }
    }
    if (m_ShowHudEvents && !m_HudEvents.empty())
    {
        r.Rect(18, height - 200, std::max(300.0f, width - 290), 62, Ink);
        int line = 0;
        for (const auto& event : m_HudEvents)
        {
            r.Text(28, height - 184 + line * 18, event, line == 0 ? Gold : Muted);
            ++line;
        }
    }
    if (m_Time < m_PlayerFeedbackUntil)
    {
        r.Rect(18, height - 136, std::max(300.0f, width - 290), 26, Ink);
        r.Text(28, height - 117, m_PlayerFeedback, Gold);
    }
    r.Rect(0, height - 104, width, 104, Ink);
    r.Text(20,
           height - 80,
           "WASD 이동 / SPACE 달리기 / Q 자동공격 전환 / J PK / E 대화 / X 유품 / Z 음식",
           Pale);
    r.Text(20,
           height - 56,
           "R 판매 / Y 음식 구매 / U 무기 강화 / H 치료 / G 선물 / M 수행 / T 마을 귀환",
           Pale);
    r.Text(20,
           height - 32,
           std::string("TAB 대상 / N 주민 목록 ") + (m_Inspect ? "켜짐" : "꺼짐") +
               " / I 주민 로그 " + (m_ShowHudEvents ? "켜짐" : "꺼짐") +
               " / C 청크 / L 파밍 원정 / P 전승 저장 / +/- 확대 / ESC 종료",
           Muted);
    r.Text(20,
           height - 12,
           "F7 해암사 이동 · O 후처리 · B 블룸 · V 비넷 · F 흐림 · F9 배치 비교   |   NPC "
           "사회·재산은 이번 실행 "
           "동안 유지",
           Muted);
}
