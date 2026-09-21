#pragma once
#include "Renderer.h"
#include <array>

enum class DropKind
{
    Upgrade,
    Heal,
    Soul,
    Magnet
};
const char* DropName(DropKind kind);
Color DropColor(DropKind kind);

struct PlayerProgression
{
    static constexpr int MaxLevel = 20;
    static constexpr int MaxWeapon = 8;
    int level = 1;
    int xp = 0;
    int weapon = 0;
    int kills = 0;
    float health = 100;
    float fireTimer = 0;
    float invulnerability = 0;
    float magnetTimer = 0;
    double distance = 0;
    double running = 0;
    std::array<int, 4> collected{};
    float MaxHealth() const;
    float Damage() const;
    float Cooldown() const;
    float AttackRange() const;
    float MoveSpeed() const;
    float PickupRange() const;
    int NextLevelXp() const;
};
