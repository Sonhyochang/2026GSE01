#pragma once
#include "Actor.h"
#include "CombatMotion.h"
#include "PlayerProgression.h"
#include "NavigationMap.h"
#include <array>
#include <vector>

class GameplayWorld;
class EnemyActor;

class PlayerActor : public Actor
{
public:
    explicit PlayerActor(GameplayWorld& world);
    void Update(float dt) override;
    void Draw(const SceneView& view) const override;
    void SetInput(const std::array<bool, 256>& keys);
    void Damage(float damage);
    void GainXp(int amount);
    void Collect(DropKind kind);
    EnemyActor* FindBowTarget(float range) const;
    bool CastFireArrow();
    PlayerProgression stats;
    ActorId target = 0;
    BowMotion bow;

    float Facing() const
    {
        return m_VisualYaw;
    }

private:
    GameplayWorld& m_World;
    std::array<bool, 256> m_Keys{};
    float m_AnimationTime = 0;
    float m_VisualYaw = 0;
    std::string m_VisualClip = "idle";
};

class WeaponActor : public Actor
{
public:
    explicit WeaponActor(GameplayWorld& world);
    void Update(float dt) override;

private:
    GameplayWorld& m_World;
};

class EnemyActor : public Actor
{
public:
    EnemyActor(GameplayWorld& world, ActorPosition position, int variant, bool boss = false);
    void Update(float dt) override;
    void Draw(const SceneView& view) const override;
    void TakeDamage(float damage);
    float health = 0;
    float maximumHealth = 0;
    float speed = 0;
    float damage = 0;
    float radius = 0.32f;
    float flash = 0;
    int variant = 0;
    bool boss = false;
    bool enraged = false;

private:
    void UpdateBoss(float dt);
    GameplayWorld& m_World;
    ActorPosition m_Waypoint;
    bool m_HasWaypoint = false;
    std::string m_ModelRole;
    std::string m_VisualClip = "idle";
    float m_AnimationTime = 0;
    float m_VisualYaw = 0;
    float m_BossTimer = 2;
    AnimalStrike m_Strike;
    float m_AttackCooldown = 0;
    float m_Time = 0;
};

enum class ProjectileKind
{
    Arrow,
    Hostile,
    FireArrow
};

class ProjectileActor : public Actor
{
public:
    ProjectileActor(GameplayWorld& world,
                    ActorPosition position,
                    ActorPosition velocity,
                    float range,
                    float damage,
                    ProjectileKind kind);
    void Update(float dt) override;
    void Draw(const SceneView& view) const override;

private:
    GameplayWorld& m_World;
    ActorPosition m_Velocity;
    float m_RemainingRange;
    float m_Damage;
    ProjectileKind m_Kind;
    float m_Travelled = 0;
    std::vector<ActorId> m_HitTargets;
};

class DropActor : public Actor
{
public:
    DropActor(GameplayWorld& world, ActorPosition position, DropKind kind);
    void Update(float dt) override;
    void Draw(const SceneView& view) const override;

private:
    GameplayWorld& m_World;
    DropKind m_Kind;
};

class WarningActor : public Actor
{
public:
    WarningActor(GameplayWorld& world, ActorPosition position, float radius, float damage);
    void Update(float dt) override;
    void Draw(const SceneView& view) const override;

private:
    GameplayWorld& m_World;
    float m_Timer = 1.25f;
    float m_Radius;
    float m_Damage;
};

class FloatingTextActor : public Actor
{
public:
    FloatingTextActor(ActorPosition position, std::string text, Color color);
    void Update(float dt) override;
    void Draw(const SceneView& view) const override;

private:
    std::string m_Text;
    Color m_Color;
    float m_Remaining = 1.1f;
};

class TileActor : public Actor
{
public:
    TileActor(ActorPosition position, NavigationMap::Tile tile);
    void Draw(const SceneView& view) const override;

private:
    NavigationMap::Tile m_Tile;
};

class PropActor : public Actor
{
public:
    enum class Kind
    {
        Tree,
        Rock,
        Campfire,
        Altar
    };
    PropActor(ActorPosition position, Kind kind);
    void Draw(const SceneView& view) const override;

private:
    Kind m_Kind;
};

class RingActor : public Actor
{
public:
    enum class Kind
    {
        Camp,
        Arena,
        PlayerRange
    };
    RingActor(GameplayWorld& world, Kind kind);
    void Draw(const SceneView& view) const override;
    bool showRange = true;
    bool awakened = false;

private:
    GameplayWorld& m_World;
    Kind m_Kind;
};
