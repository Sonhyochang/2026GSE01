#include "stdafx.h"
#include "GameplayActors.h"
#include "GameplayWorld.h"
#include "SceneView.h"
#include "GamePalette.h"
#include <algorithm>
#include <cmath>

#include "LevelOne.h"
#include "LevelOneHud.h"
#include <iomanip>
#include <sstream>

using namespace GamePalette;

LevelOneHud::LevelOneHud(const LevelOne& level)
    : Actor("LevelOne HUD"),
      m_Level(level)
{
    layer = ActorLayer::Hud;
}

void LevelOneHud::Draw(const SceneView& view) const
{
    const auto& stats = m_Level.Player().stats;
    const auto playerPosition = m_Level.Player().WorldPosition();
    const auto enemies = m_Level.Scene().Actors<EnemyActor>();
    constexpr int Side = NavigationMap::Side;
    constexpr int Radius = NavigationMap::Radius;

    auto& r = view.renderer;
    const float width = static_cast<float>(r.Width());
    const float height = static_cast<float>(r.Height());
    r.Rect(0, 0, width, 78, Panel);
    r.Text(24, 29, "레벨 1 · 잿빛 숲의 첫 수확", Gold, true);
    r.Text(24, 54, "자동 조준 → 처치 → 드랍 수집 → 성장 → 수문장", Muted);
    r.Text(width - 283, 28, "무작위 지형 / 연결된 이동 경로", Pale);
    r.Text(width - 283, 52, "시드 " + std::to_string(m_Level.m_Seed), Muted);
    FireArrow::DrawStatus(r, width - 145, 52, m_Level.m_FireArrowCooldown);

    r.Rect(20, 94, 248, 212, Panel);
    r.Text(34,
           119,
           "성장 레벨 " + std::to_string(stats.level) + "   무기 +" + std::to_string(stats.weapon),
           Gold,
           true);
    r.Text(34,
           144,
           "체력 " + std::to_string(static_cast<int>(stats.health)) + " / " +
               std::to_string(static_cast<int>(stats.MaxHealth())),
           Pale);
    view.Bar(34, 154, 219, stats.health / stats.MaxHealth(), HealthColor);
    r.Text(34,
           181,
           stats.level == PlayerProgression::MaxLevel
               ? "최대 레벨"
               : "경험치 " + std::to_string(stats.xp) + " / " + std::to_string(stats.NextLevelXp()),
           Pale);
    view.Bar(34,
             191,
             219,
             stats.level == PlayerProgression::MaxLevel
                 ? 1
                 : static_cast<float>(stats.xp) / stats.NextLevelXp(),
             {0.29f, 0.66f, 0.92f, 1});
    std::ostringstream combat;
    combat << "피해 " << static_cast<int>(stats.Damage()) << " / 발사 " << std::fixed
           << std::setprecision(2) << stats.Cooldown() << "초";
    r.Text(34, 218, combat.str(), Pale);
    std::ostringstream range;
    range << "사거리 " << std::fixed << std::setprecision(1) << stats.AttackRange() << " / 적 "
          << enemies.size();
    r.Text(34, 242, range.str(), Muted);
    r.Text(34,
           270,
           stats.magnetTimer > 0
               ? "자석 효과 " + std::to_string(static_cast<int>(std::ceil(stats.magnetTimer))) +
                     "초"
               : "아이템 가까이에서 자동 습득",
           Pale);
    view.Bar(34, 286, 219, 1 - stats.fireTimer / stats.Cooldown(), Gold);

    r.Rect(20, 320, 248, 152, Panel);
    r.Text(34, 345, "파밍 도감 · 네 가지 드랍", Gold);
    for (int i = 0; i < 4; ++i)
    {
        const DropKind kind = static_cast<DropKind>(i);
        r.Text(34,
               370 + i * 24.0f,
               std::string(stats.collected[i] ? "[획득] " : "[미획득] ") + DropName(kind),
               stats.collected[i] ? DropColor(kind) : Muted);
    }
    r.Rect(width - 242, 94, 222, 102, Panel);
    r.Text(width - 226,
           120,
           m_Level.m_State == LevelOne::State::Cleared ? "레벨 1 클리어"
           : m_Level.m_State == LevelOne::State::Boss  ? "수문장 토벌"
                                                       : "파밍 목표",
           Gold,
           true);
    r.Text(width - 226,
           145,
           "일반 적 처치 " + std::to_string(stats.kills) + " / " +
               std::to_string(LevelOne::BossRequirement),
           Pale);
    r.Text(width - 226,
           171,
           m_Level.m_State == LevelOne::State::Farming ? "15마리 처치 시 보스 각성"
           : m_Level.m_State == LevelOne::State::Cleared
               ? "T : 마을로 귀환"
               : "붉은 제단까지 " +
                     std::to_string(static_cast<int>(
                         ActorDistance(playerPosition, m_Level.m_Map.BossPosition()))) +
                     "타일",
           Muted);

    if (m_Level.m_MapVisible)
    {
        const float left = width - 226;
        const float top = 216;
        const float scale = 4;
        r.Rect(left - 8, top - 8, Side * scale + 16, Side * scale + 44, Panel);
        for (int i = 0; i < Side * Side; ++i)
        {
            const ActorPosition cell = NavigationMap::CellPosition(i);
            const Color color =
                m_Level.m_Map.Floor(static_cast<int>(cell.x), static_cast<int>(cell.y))
                    ? Color{0.24f, 0.39f, 0.32f, 1}
                    : Color{0.075f, 0.14f, 0.17f, 1};
            r.Rect(left + (static_cast<float>(cell.x) + Radius) * scale,
                   top + (static_cast<float>(cell.y) + Radius) * scale,
                   scale - 0.5f,
                   scale - 0.5f,
                   color);
        }
        r.Rect(left + Radius * scale - 2, top + Radius * scale - 2, 6, 6, {0.40f, 0.89f, 0.64f, 1});
        r.Rect(left + (static_cast<float>(m_Level.m_Map.BossPosition().x) + Radius) * scale - 2,
               top + (static_cast<float>(m_Level.m_Map.BossPosition().y) + Radius) * scale - 2,
               7,
               7,
               HealthColor);
        r.Rect(left + (static_cast<float>(playerPosition.x) + Radius) * scale - 2,
               top + (static_cast<float>(playerPosition.y) + Radius) * scale - 2,
               5,
               5,
               Gold);
        r.Text(left, top + Side * scale + 22, "초록: 야영지 / 빨강: 수문장", Muted);
    }
    for (const auto* enemy : enemies)
    {
        if (enemy->boss)
        {
            const float barWidth = std::max(120.0f, std::min(500.0f, width - 580));
            r.Rect((width - barWidth) * 0.5f - 12, 93, barWidth + 24, 58, Panel);
            r.Text((width - barWidth) * 0.5f,
                   116,
                   enemy->enraged ? "폐허의 수문장 · 격노" : "폐허의 수문장",
                   HealthColor,
                   true);
            view.Bar((width - barWidth) * 0.5f,
                     134,
                     barWidth,
                     enemy->health / enemy->maximumHealth,
                     HealthColor);
        }
    }
    r.Rect(0, height - 93, width, 93, Panel);
    r.Text(
        24,
        height - 66,
        "WASD 이동   SPACE 달리기   자동 조준·발사   G 사거리   C 지도   +/- 확대   T 야영지 귀환",
        Pale);
    r.Text(24,
           height - 43,
           "O 후처리   B 블룸   V 비넷   F 가장자리 흐림   [ / ] 노출   0 효과 초기화   ESC 종료",
           Muted);
    r.Text(24,
           height - 20,
           "입장마다 새 파밍 원정 · 원정 성장은 이번 입장에만 유지 · 사망하면 마을에 전승자 생성",
           Muted);
    if (m_Level.m_MessageTimer > 0 || m_Level.m_State == LevelOne::State::Cleared)
    {
        const float panelWidth = std::min(width - 40, 950.0f);
        const float left = (width - panelWidth) * 0.5f;
        r.Rect(left, height - 158, panelWidth, 54, Panel);
        r.TextWrapped(left + 14, height - 135, panelWidth - 28, 20, m_Level.m_Message, Gold);
    }
}
