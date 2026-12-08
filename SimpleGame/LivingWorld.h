#pragma once
#include "SceneGraph.h"
#include "CombatMotion.h"
#include "SceneView.h"
#include "WorldMonitor.h"
#include <chrono>
#include <map>
#include <array>
#include <deque>
#include <functional>
#include <random>
#include <set>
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
                    float damage,
                    float launchHeight,
                    bool fireArrow = false);
    void Update(float dt) override;
    void Draw(const SceneView& view) const override;

private:
    LivingWorld& m_World;
    ActorPosition m_Velocity;
    ActorId m_Target;
    float m_RemainingRange;
    float m_Damage;
    float m_LaunchHeight;
    float m_AimHeight;
    float m_AimDistance;
    float m_Travelled = 0;
    bool m_FireArrow;
    std::vector<ActorId> m_HitTargets;
};

enum class NpcJob
{
    Hunter,
    Raider,
    Merchant,
    Monk,
    Guard,
    Citizen,
    Courier,
    Farmer,
    Count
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
    Deliver,
    Migrate,
    Farm,
    Steal,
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

struct VillageNews
{
    std::uint64_t id = 0;
    std::string villageId;
    float createdAt = 0;
    float receivedAt = 0;
    float security = 100;
    float commerce = 60;
    float hunting = 60;
    float spirituality = 60;
    int residents = 30;
    int vacantHomes = 0;
    std::string via;
};

struct WorldHouse
{
    std::uint64_t id = 0;
    std::string villageId;
    ActorPosition position;
    ActorPosition entrance;
    ActorId resident = 0;
    ActorId reservedBy = 0;
};

enum class LetterState
{
    Queued,
    Carried,
    Delivered
};

struct WorldLetter
{
    std::uint64_t id = 0;
    std::string from;
    std::string to;
    ActorId carrier = 0;
    float createdAt = 0;
    float deliveredAt = 0;
    LetterState state = LetterState::Queued;
    VillageNews news;
};

enum class FarmStop
{
    Field,
    Market,
    Home
};

struct NpcState
{
    NpcJob job = NpcJob::Citizen;
    int faction = 0;
    std::string villageId = "solnae";
    std::string appearanceKey;
    std::string appearanceSourceName;
    float animationTime = 0;
    std::string visualClip = "idle";
    float visualYaw = 0;
    bool moving = false;
    float hp = 100, maxHp = 100, stamina = 100;
    float enlightenment = 0, faith = 0, skill = 0;
    int equipment = 0, relationship = 0;
    float crime = 0, wanted = 0;
    bool alive = true;
    WorldInventory inventory;
    std::array<float, 15> weights{};
    std::array<float, static_cast<int>(NpcAction::Count)> scores{};
    ActorPosition home;
    std::uint64_t homeId = 0;
    std::uint64_t letterId = 0;
    std::uint64_t reservedHome = 0;
    std::string migrationTarget;
    std::string migrationReason;
    float migrationCooldown = 60;
    float journeyTime = 0;
    std::map<std::string, VillageNews> knownNews;
    NpcAction action = NpcAction::Idle;
    ActorId target = 0;
    float perceptionTimer = 0, decisionTimer = 0, needTimer = 0, actionTimer = 0;
    float cooldown = 0, flash = 0, pathTimer = 0, respawnGrace = 0;
    float guardRisk = 0;
    float theftCooldown = 0;
    FarmStop farmStop = FarmStop::Field;
    int farmRow = 0;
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
    WorldAnimalActor(LivingWorld& world,
                     ActorPosition position,
                     bool spirit,
                     const char* speciesRole = "boar",
                     const char* displayName = "멧돼지");
    void Update(float dt) override;
    void Draw(const SceneView& view) const override;
    float hp = 45, cooldown = 0, flash = 0, respawnTimer = 0;
    std::string species;
    std::string visualClip = "idle";
    float animationTime = 0;
    float visualYaw = 0;
    bool spirit = false;
    AnimalStrike strike;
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
    float radius = 20;
    float commerce = 60;
    float hunting = 60;
    float spirituality = 60;
    ActorPosition farm;
    ActorPosition banditCamp;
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
    static constexpr int NavRadius = 88;
    static constexpr float PlayerWalkSpeed = 2.8f;
    static constexpr float PlayerRunSpeed = 5.0f;
    static constexpr int InitialResidents = 30;
    static constexpr float HighCrimeThreshold = 50;
    static constexpr ActorPosition Village{0, 0};
    static constexpr ActorPosition Market{2, 1};
    static constexpr ActorPosition Forest{-24, 8};
    static constexpr ActorPosition HuntingGround{14, 24};
    static constexpr ActorPosition Battlefield{24, -14};
    // Meditation takes place in the open southeast courtyard, clear of the enlarged hall.
    static constexpr ActorPosition Temple{14, -8};

    LivingWorld(SceneGraph& scene,
                std::function<bool(double, double)> walkable,
                std::function<float(double, double)> elevation);
    void Initialize();
    void Update(float dt,
                ActorPosition player,
                bool playerPresent,
                bool playerCanAttack = true,
                ActorId playerActor = 0);
    void UpdateNpc(WorldNpcActor& npc, float dt);
    void UpdateAnimal(WorldAnimalActor& animal, float dt);
    void DrawNpc(const WorldNpcActor& npc, const SceneView& view) const;
    void DrawAnimal(const WorldAnimalActor& animal, const SceneView& view) const;
    void DrawHud(Renderer& renderer, float fireArrowCooldown) const;
    bool CastFireArrow(float facing);

    float PlayerHealth() const
    {
        return m_PlayerHp;
    }

    float PlayerMaxHealth() const
    {
        return m_PlayerMaxHp;
    }

    void RestorePlayerHealth(float amount);
    void DrawLabels(const SceneView& view) const;

    const BowMotion& PlayerBow() const
    {
        return m_Bow;
    }

    void SetTravelFacing(float yaw)
    {
        m_TravelYaw = yaw;
    }
    bool Key(unsigned char key);
    bool Talk(std::string& speaker, std::string& line);
    bool OpenVillageMenu();
    bool VillageMenuKey(unsigned char key);

    bool VillageMenuOpen() const
    {
        return m_MarketMerchant || m_OpenBoard;
    }

    void CloseVillageMenu();
    void DrawVillageMenu(Renderer& renderer) const;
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

    static const std::array<WorldVillage, 7>& Villages();
    static const WorldVillage& VillageById(const std::string& id);
    static const WorldVillage& NearestVillage(ActorPosition position);
    static bool VillageFloor(double x, double y);
    static ActorPosition MarketFor(const std::string& id);
    static ActorPosition FarmFor(const std::string& id);
    static bool FarmFloor(double x, double y);
    static ActorPosition BoardFor(const WorldVillage& village);
    static ActorPosition ForageFor(const std::string& id);
    static ActorPosition MeditationFor(const std::string& id);
    static const std::vector<std::pair<ActorPosition, ActorPosition>>& Roads();
    bool HousingBlocked(double x, double y) const;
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
    static constexpr int BountyReward = 150;
    static constexpr int RestPrice = 25;
    static constexpr float RestHealing = 45;
    bool BowTargetAllowed(ActorId target) const;
    ActorId FindBowTarget(float range) const;
    void UpdatePlayerBow(float dt);
    void ClearPlayerArrows();
    float BowRange() const;
    float BowCooldown() const;
    float BowDamage() const;
    WorldNpcActor* Npc(ActorId id) const;
    WorldAnimalActor* Animal(ActorId id) const;
    ActorPosition Position(ActorId id) const;
    WorldNpcActor* NearbyNpc() const;
    WorldNpcActor* NearbyMerchant() const;
    void TradeWithPlayer(WorldNpcActor& merchant, unsigned char key);
    bool CanTradeWith(const WorldNpcActor& merchant) const;
    const WorldVillage* NearbyBoard() const;
    void AcceptBounty(const WorldVillage& village);
    bool IsBountyBandit(ActorId id) const;
    int BanditsRemaining() const;
    void UpdateBandit(WorldNpcActor& bandit, float dt);
    void DefeatBandit(WorldNpcActor& bandit);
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
    void RecordPropertyCrime(ActorId taker, ActorId owner, ActorPosition where);
    void Loot(WorldInventory& recipient, WorldLootActor& corpse, ActorId taker);
    void Trade(WorldNpcActor& npc);
    bool Transfer(WorldInventory& seller, WorldInventory& buyer, WorldItem item, int price);
    int Price(WorldItem item, bool retail, const std::string& villageId = "") const;
    int Assets(const WorldInventory& inventory, const std::string& villageId = "") const;
    void Need(WorldNpcActor& npc);
    void Grow(WorldNpcActor& npc);
    void Meditate(WorldNpcActor& npc, float amount);
    void Economy();
    void InitializeHousing();
    std::uint64_t CreateHouse(const std::string& villageId);
    WorldHouse* House(std::uint64_t id);
    const WorldHouse* House(std::uint64_t id) const;
    WorldHouse* VacantHouse(const std::string& villageId);
    void DrawHouse(std::uint64_t id, const SceneView& view) const;
    int Residents(const std::string& villageId, bool includeReserved = false) const;
    int Vacancies(const std::string& villageId) const;
    void UpdateCommunications(float dt);
    void RefreshLocalNews();
    void QueueLetters();
    void ShareNews(WorldNpcActor& npc, const std::string& villageId);
    void ConsiderMigration(WorldNpcActor& npc);
    bool UpdateJourney(WorldNpcActor& npc, float dt);
    void CancelJourney(WorldNpcActor& npc, const char* reason);
    float NewsPreference(const NpcState& state, const VillageNews& news) const;
    void PublishMonitoring();
    std::string MonitoringJson();
    void WorldPulse();
    void Log(const std::string& message, bool visible = true);
    void LogPlayer(const std::string& message);
    void RecordEvent(const std::string& message, bool visible);
    void DrawRoster(Renderer& renderer) const;
    float Random(float low, float high);
    SceneGraph& m_Scene;
    std::function<bool(double, double)> m_Walkable;
    std::function<float(double, double)> m_Elevation;
    std::vector<ActorId> m_Npcs, m_Animals, m_Loot;
    std::vector<unsigned char> m_NavWalkable;
    std::vector<WorldHouse> m_Houses;
    std::map<std::pair<int, int>, std::uint64_t> m_HouseCells;
    std::map<std::string, std::map<std::string, VillageNews>> m_VillageNews;
    std::deque<WorldLetter> m_Letters;
    std::uint64_t m_NextNews = 1, m_NextLetter = 1, m_DeliveredLetters = 0, m_Migrations = 0;
    unsigned m_DispatchRound = 0;
    float m_SocialTimer = 0, m_NewsTimer = 0;
    mutable std::uint64_t m_PathQueries = 0, m_PathExpanded = 0, m_PathFallbacks = 0;
    mutable double m_PathMilliseconds = 0;
    std::deque<std::string> m_Events;
    std::deque<std::string> m_HudEvents;
    std::string m_PendingHudEvent;
    std::string m_PlayerFeedback;
    float m_NextHudEventTime = 0;
    float m_PlayerFeedbackUntil = 0;
    bool m_ShowHudEvents = true;
    std::mt19937 m_Random{20260928};
    ActorPosition m_Player;
    WorldInventory m_PlayerInventory;
    ActorId m_MarketMerchant = 0;
    const WorldVillage* m_OpenBoard = nullptr;
    const WorldVillage* m_BountyVillage = nullptr;
    std::array<ActorId, 3> m_BountyTargets{};
    std::set<std::string> m_CompletedBounties;
    float m_PlayerHp = 120, m_PlayerMaxHp = 120, m_PlayerEnlightenment = 0;
    float m_PlayerCrime = 0, m_PlayerWanted = 0, m_PlayerCooldown = 0, m_PlayerCombatTimer = 0,
          m_Grace = 4;
    int m_PlayerEquipment = 0;
    bool m_AutoAttack = true, m_PlayerCanAttack = true;
    float m_BowTimer = 0;
    ActorId m_BowTarget = 0;
    BowMotion m_Bow;
    float m_TravelYaw = 0;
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
