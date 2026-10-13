#pragma once
#include "SceneGraph.h"
#include "SceneView.h"
#include "WorldMonitor.h"
#include <chrono>
#include <map>
#include <array>
#include <deque>
#include <functional>
#include <random>
#include <string>
#include <vector>

class LivingWorld;

class WorldArrowActor : public Actor
{
public:
    WorldArrowActor(LivingWorld& world,
                    ActorPosition origin,
                    ActorPosition velocity,
                    ActorId target,
                    float range,
                    float damage);
    void Update(float dt) override;
    void Draw(const SceneView& view) const override;

private:
    LivingWorld& m_World;
    ActorPosition m_Velocity;
    ActorId m_Target;
    float m_RemainingRange;
    float m_Damage;
};

enum class NpcJob
{
    Hunter,
    Raider,
    Merchant,
    Monk,
    Guard,
    Citizen
};
enum class NpcAction
{
    Idle,
    Hunt,
    Trade,
    Attack,
    Plunder,
    Escape,
    Rest,
    Meditate,
    Patrol,
    Explore,
    Heal,
    Count
};
enum class NpcWeight
{
    Survival,
    Wealth,
    Aggression,
    Plunder,
    Trade,
    Hunt,
    Exploration,
    Enlightenment,
    Faith,
    Loyalty,
    Fear,
    Greed,
    Mercy,
    Social,
    Crime,
    Count
};
enum class WorldItem
{
    Meat,
    Hide,
    Herb,
    Weapon,
    Count
};

struct WorldInventory
{
    int money = 60;
    std::array<int, 4> items{2, 0, 1, 0};

    int& Item(WorldItem item)
    {
        return items[static_cast<int>(item)];
    }

    int Item(WorldItem item) const
    {
        return items[static_cast<int>(item)];
    }
};

struct NpcState
{
    NpcJob job = NpcJob::Citizen;
    int faction = 0;
    std::string villageId = "solnae";
    float hp = 100, maxHp = 100, stamina = 100;
    float enlightenment = 0, faith = 0, skill = 0;
    int equipment = 0, relationship = 0;
    float crime = 0, wanted = 0;
    bool alive = true;
    WorldInventory inventory;
    std::array<float, 15> weights{};
    std::array<float, static_cast<int>(NpcAction::Count)> scores{};
    ActorPosition home;
    NpcAction action = NpcAction::Idle;
    ActorId target = 0;
    float perceptionTimer = 0, decisionTimer = 0, needTimer = 0, actionTimer = 0;
    float cooldown = 0, flash = 0, pathTimer = 0, respawnGrace = 0;
    float guardRisk = 0;
    ActorId threat = 0;
    ActorId assaultTarget = 0;
    float assaultTimer = 0;
    ActorId opportunity = 0;
    std::vector<ActorPosition> path;
    ActorPosition pathGoal;
    std::size_t waypoint = 0;
    std::string memory;

    float Weight(NpcWeight weight) const
    {
        return weights[static_cast<int>(weight)];
    }

    void ChangeWeight(NpcWeight weight, float delta);
};

class WorldNpcActor : public Actor
{
public:
    WorldNpcActor(LivingWorld& world, std::string name, ActorPosition position, NpcState state);
    void Update(float dt) override;
    void Draw(const SceneView& view) const override;
    NpcState state;

private:
    LivingWorld& m_World;
};

class WorldAnimalActor : public Actor
{
public:
    WorldAnimalActor(LivingWorld& world, ActorPosition position, bool spirit);
    void Update(float dt) override;
    void Draw(const SceneView& view) const override;
    float hp = 45, cooldown = 0, flash = 0, respawnTimer = 0;
    bool spirit = false;
    ActorId attacker = 0;
    ActorPosition home;

private:
    LivingWorld& m_World;
};

class WorldLootActor : public Actor
{
public:
    WorldLootActor(LivingWorld& world,
                   std::string owner,
                   ActorPosition position,
                   WorldInventory contents,
                   ActorId ownerId);
    void Update(float dt) override;
    void Draw(const SceneView& view) const override;
    WorldInventory inventory;
    float remaining = 60;
    ActorId ownerId = 0;

private:
    LivingWorld& m_World;
};

struct WorldVillage
{
    const char* id;
    const char* name;
    ActorPosition center;
    float radius = 4;
};

struct VillageEconomy
{
    std::array<int, 4> prices{10, 20, 15, 100};
    std::uint64_t trades = 0;
};

// The simulation is independent of visible chunks. All entity placement remains in SceneGraph.
class LivingWorld
{
public:
    static constexpr ActorId PlayerTarget = ~ActorId{0};
    static constexpr int NavRadius = 22;
    static constexpr ActorPosition Village{0, 0};
    static constexpr ActorPosition Market{2, 1};
    static constexpr ActorPosition Forest{-12, 0};
    static constexpr ActorPosition HuntingGround{0, -14};
    static constexpr ActorPosition Battlefield{14, 3};
    // Meditation takes place in the open southeast courtyard, clear of the enlarged hall.
    static constexpr ActorPosition Temple{14, -8};

    LivingWorld(SceneGraph& scene,
                std::function<bool(double, double)> walkable,
                std::function<float(double, double)> elevation);
    void Initialize();
    void Update(float dt, ActorPosition player, bool playerPresent, bool playerCanAttack = true);
    void UpdateNpc(WorldNpcActor& npc, float dt);
    void UpdateAnimal(WorldAnimalActor& animal, float dt);
    void DrawNpc(const WorldNpcActor& npc, const SceneView& view) const;
    void DrawAnimal(const WorldAnimalActor& animal, const SceneView& view) const;
    void DrawHud(Renderer& renderer) const;
    void DrawLabels(const SceneView& view) const;
    void DrawPlayerBow(const SceneView& view, ActorPosition position) const;
    bool Key(unsigned char key);
    bool Talk(std::string& speaker, std::string& line);
    void RespawnPlayer();

    bool PlayerDead() const
    {
        return m_PlayerHp <= 0;
    }

    bool CanRecall() const;

    ActorId Selected() const
    {
        return m_Selected;
    }

    static const std::array<WorldVillage, 6>& Villages();
    static const WorldVillage& VillageById(const std::string& id);
    static const WorldVillage& NearestVillage(ActorPosition position);
    static bool VillageFloor(double x, double y);
    static ActorPosition MarketFor(const std::string& id);
    static bool SettlementFloor(double x, double y);
    static bool SettlementRoad(double x, double y);
    static const char* JobName(NpcJob job);
    static const char* ActionName(NpcAction action);

    float Elevation(ActorPosition p) const
    {
        return m_Elevation(p.x, p.y);
    }

    ActorId AddHeir(
        std::uint64_t id, ActorPosition position, int tone, int shrines, int talks, bool runner);

private:
    friend class WorldArrowActor;
    bool BowTargetAllowed(ActorId target) const;
    ActorId FindBowTarget() const;
    void UpdatePlayerBow(float dt);
    void ClearPlayerArrows();
    float BowRange() const;
    float BowCooldown() const;
    WorldNpcActor* Npc(ActorId id) const;
    WorldAnimalActor* Animal(ActorId id) const;
    ActorPosition Position(ActorId id) const;
    WorldNpcActor* NearbyNpc(bool merchantOnly = false) const;
    void Perceive(WorldNpcActor& npc);
    void Decide(WorldNpcActor& npc);
    void Act(WorldNpcActor& npc, float dt);
    void Move(WorldNpcActor& npc, ActorPosition goal, float dt);
    std::vector<ActorPosition> FindPath(ActorPosition start, ActorPosition goal) const;
    bool Sight(ActorPosition a, ActorPosition b) const;
    void Attack(WorldNpcActor& npc, ActorId target);
    void HurtNpc(WorldNpcActor& victim, ActorId attacker, float damage);
    void HurtPlayer(ActorId attacker, float damage);
    void HurtAnimal(WorldAnimalActor& animal, ActorId attacker, float damage);
    void Crime(ActorId offender, ActorId victim, bool kill);
    void Loot(WorldInventory& recipient, WorldLootActor& corpse, ActorId taker);
    void Trade(WorldNpcActor& npc);
    bool Transfer(WorldInventory& seller, WorldInventory& buyer, WorldItem item, int price);
    int Price(WorldItem item, bool retail, const std::string& villageId = "") const;
    int Assets(const WorldInventory& inventory, const std::string& villageId = "") const;
    void Need(WorldNpcActor& npc);
    void Grow(WorldNpcActor& npc);
    void Meditate(WorldNpcActor& npc, float amount);
    void Economy();
    void PublishMonitoring();
    std::string MonitoringJson();
    void WorldPulse();
    void Log(const std::string& message, bool visible = true);
    float Random(float low, float high);
    SceneGraph& m_Scene;
    std::function<bool(double, double)> m_Walkable;
    std::function<float(double, double)> m_Elevation;
    std::vector<ActorId> m_Npcs, m_Animals, m_Loot;
    std::array<bool, (NavRadius * 2 + 1) * (NavRadius * 2 + 1)> m_NavWalkable{};
    std::deque<std::string> m_Events;
    std::mt19937 m_Random{20260928};
    ActorPosition m_Player;
    WorldInventory m_PlayerInventory;
    float m_PlayerHp = 120, m_PlayerMaxHp = 120, m_PlayerEnlightenment = 0;
    float m_PlayerCrime = 0, m_PlayerWanted = 0, m_PlayerCooldown = 0, m_PlayerCombatTimer = 0,
          m_Grace = 4;
    int m_PlayerEquipment = 0;
    bool m_AutoAttack = true, m_PlayerCanAttack = true;
    float m_BowTimer = 0;
    ActorId m_BowTarget = 0;
    ActorPosition m_BowDirection{1, 0};
    bool m_PlayerPresent = true, m_Pk = false, m_Inspect = true, m_Initialized = false;
    ActorId m_Selected = 0;
    ActorId m_PlayerAssaultTarget = 0;
    float m_PlayerAssaultTimer = 0;
    float m_Time = 0, m_EconomyTimer = 0, m_WorldTimer = 0, m_PlayerNeedTimer = 0;
    float m_Stability = 100;
    std::map<std::string, VillageEconomy> m_VillageEconomies;
    std::uint64_t m_Trades = 0, m_Kills = 0;
    std::uint64_t m_MonitorSequence = 0;
    std::string m_MonitorSession;
    std::chrono::steady_clock::time_point m_LastMonitorPublish;
    WorldMonitor m_Monitor;
};
