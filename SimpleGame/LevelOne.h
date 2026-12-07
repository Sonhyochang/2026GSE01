#pragma once
#include "GameplayWorld.h"
#include "GameplayActors.h"
#include <array>
#include <random>

class LevelOneHud;

// Expedition orchestration only. Object behavior and navigation live in reusable modules.
class LevelOne : public GameplayWorld
{
public:
    enum class State
    {
        Dormant,
        Farming,
        Boss,
        Cleared,
        Defeated,
        Leaving
    };
    LevelOne(Renderer& renderer, const float& fireArrowCooldown);
    ~LevelOne() override;
    void Start();
    void Stop();
    void Update(float dt, const std::array<bool, 256>& keys);
    void Key(unsigned char key);
    void Zoom(int direction);
    void Draw();
    State GetState() const;
    bool Active() const;
    double DistanceTravelled() const;
    double RunningDistance() const;
    SceneGraph& Scene() override;
    const SceneGraph& Scene() const override;
    NavigationMap& Navigation() override;
    PlayerActor& Player() override;
    const PlayerActor& Player() const override;
    ActorId DynamicRoot() const override;
    bool CombatActive() const override;
    bool HasFailed() const override;
    void Fail() override;
    void EnemyDefeated(EnemyActor& enemy) override;
    void Message(const std::string& text) override;
    void AddText(ActorPosition position, const std::string& text, Color color) override;

private:
    friend class LevelOneHud;
    static constexpr int BossRequirement = 15;
    static constexpr int MaxEnemies = 18;
    static constexpr int MaxDrops = 128;
    void BuildScene();
    void SpawnEnemy();
    void WakeBoss();
    void ResolveCombat();
    Renderer& m_Renderer;
    const float& m_FireArrowCooldown;
    SceneGraph m_Scene;
    NavigationMap m_Map;
    State m_State = State::Dormant;
    std::mt19937 m_Random;
    std::uint32_t m_Seed = 0;
    ActorId m_DynamicRoot = 0;
    ActorId m_PlayerId = 0;
    ActorId m_AltarId = 0;
    ActorId m_ArenaRingId = 0;
    ActorId m_RangeId = 0;
    ActorPosition m_Camera;
    float m_Time = 0;
    float m_Zoom = 1;
    float m_SpawnTimer = 3;
    float m_MessageTimer = 0;
    bool m_MapVisible = true;
    bool m_RangeVisible = true;
    bool m_BossKilled = false;
    double m_LastDistance = 0;
    double m_LastRunning = 0;
    std::string m_Message;
};
