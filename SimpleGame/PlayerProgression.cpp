#include "stdafx.h"
#include "PlayerProgression.h"
#include <algorithm>
#include <cmath>

float PlayerProgression::MaxHealth() const
{
    return 100.0f + (level - 1) * 15.0f;
}

float PlayerProgression::Damage() const
{
    return 12.0f + (level - 1) * 3.0f + weapon * 4.0f;
}

float PlayerProgression::Cooldown() const
{
    const float levelMultiplier = std::pow(0.91f, static_cast<float>(level - 1));
    const float weaponMultiplier = std::pow(0.96f, static_cast<float>(weapon));
    const float cooldown = 0.85f * levelMultiplier * weaponMultiplier;

    return std::max(0.22f, cooldown);
}

float PlayerProgression::AttackRange() const
{
    return std::min(9.0f, 6.0f + (level - 1) * 0.15f);
}

float PlayerProgression::MoveSpeed() const
{
    return 2.8f + std::min(0.5f, (level - 1) * 0.035f);
}

float PlayerProgression::PickupRange() const
{
    return magnetTimer > 0 ? 12.0f : 1.2f + std::min(0.8f, (level - 1) * 0.05f);
}

int PlayerProgression::NextLevelXp() const
{
    return 18 + (level - 1) * 12;
}

const char* DropName(DropKind kind)
{
    switch (kind)
    {
        case DropKind::Upgrade:
            return "무기 강화석";
        case DropKind::Heal:
            return "회복 약초";
        case DropKind::Soul:
            return "영혼석";
        default:
            return "인력 부적";
    }
}

Color DropColor(DropKind kind)
{
    switch (kind)
    {
        case DropKind::Upgrade:
            return {1.0f, 0.66f, 0.23f, 1, 1.4f};
        case DropKind::Heal:
            return {0.46f, 0.92f, 0.49f, 1, 1.4f};
        case DropKind::Soul:
            return {0.35f, 0.78f, 1.0f, 1, 1.8f};
        default:
            return {0.80f, 0.47f, 1.0f, 1, 1.6f};
    }
}
