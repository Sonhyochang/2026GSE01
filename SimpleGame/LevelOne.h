#pragma once

#include "Renderer.h"
#include <array>
#include <cstdint>
#include <random>
#include <vector>

// A self-contained farming expedition entered from the persistent overworld.
class LevelOne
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

    explicit LevelOne(Renderer& renderer);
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

private:
    struct Position
    {
        float x = 0;
        float y = 0;
    };

    enum class Terrain
    {
        Grass,
        Path,
        Water,
        Tree,
        Rock
    };

    enum class DropKind
    {
        Upgrade,
        Heal,
        Soul,
        Magnet
    };

    struct Tile
    {
        Terrain terrain = Terrain::Grass;
        unsigned variation = 0;
    };

    struct Stats
    {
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
    };

    struct Enemy
    {
        std::uint64_t id = 0;
        Position position;
        float health = 0;
        float maximumHealth = 0;
        float speed = 0;
        float damage = 0;
        float radius = 0.32f;
        float flash = 0;
        int variant = 0;
        bool boss = false;
        Position waypoint;
        bool hasWaypoint = false;
    };

    struct Projectile
    {
        Position position;
        Position velocity;
        float remainingRange = 0;
        float damage = 0;
        bool hostile = false;
    };

    struct Drop
    {
        Position position;
        DropKind kind = DropKind::Soul;
    };

    struct Warning
    {
        Position position;
        float timer = 1.25f;
        float radius = 1.8f;
        float damage = 22;
    };

    struct FloatingText
    {
        Position position;
        std::string text;
        Color color;
        float remaining = 1.1f;
    };

    static constexpr int Radius = 22;
    static constexpr int Side = Radius * 2 + 1;
    static constexpr int BossRequirement = 15;
    static constexpr int MaxLevel = 20;
    static constexpr int MaxWeapon = 8;
    static constexpr int MaxEnemies = 18;
    static constexpr int MaxDrops = 128;
    static constexpr float PlayerRadius = 0.20f;

    static float Distance(Position a, Position b);
    static int Index(int x, int y);
    static Position CellPosition(int index);
    static const char* DropName(DropKind kind);
    static Color DropColor(DropKind kind);
    bool Floor(int x, int y) const;
    bool Walkable(Position position, float radius = PlayerRadius) const;
    bool LineOfSight(Position start, Position end, float radius = 0.04f) const;
    void Move(Position& position, Position delta, float radius);
    std::array<int, Side * Side> Flood(Position source) const;
    void GenerateMap();
    void Carve(int x, int y, int radius);
    void SpawnEnemy();
    void WakeBoss();
    void UpdateEnemies(float dt);
    void UpdateBoss(float dt);
    void UpdateProjectiles(float dt);
    void UpdateDrops(float dt);
    void Fire();
    void DamagePlayer(float damage);
    void GainXp(int amount);
    void Collect(DropKind kind);
    void AddText(Position position, const std::string& text, Color color);
    void Message(const std::string& text);
    float MaxHealth() const;
    float Damage() const;
    float Cooldown() const;
    float AttackRange() const;
    float MoveSpeed() const;
    float PickupRange() const;
    int NextLevelXp() const;
    Point Project(Position position, float height = 0) const;
    void Ring(Position position, float radius, Color color, float thickness = 1);
    void DrawTile(int x, int y);
    void DrawActor(const Enemy& enemy);
    void DrawPlayer();
    void DrawHud();
    void Bar(float x, float y, float width, float ratio, Color color);

    Renderer& m_Renderer;
    State m_State = State::Dormant;
    std::mt19937 m_Random;
    std::uint32_t m_Seed = 0;
    std::uint64_t m_NextEnemy = 1;
    std::uint64_t m_Target = 0;
    std::array<Tile, Side * Side> m_Map{};
    std::array<int, Side * Side> m_Flow{};
    std::vector<Position> m_SpawnCells;
    std::vector<Enemy> m_Enemies;
    std::vector<Projectile> m_Projectiles;
    std::vector<Drop> m_Drops;
    std::vector<Warning> m_Warnings;
    std::vector<FloatingText> m_Text;
    Position m_Player;
    Position m_Camera;
    Position m_BossPosition;
    Stats m_Stats;
    float m_Time = 0;
    float m_Zoom = 1;
    float m_SpawnTimer = 3;
    float m_FlowTimer = 0;
    float m_BossTimer = 2;
    float m_MessageTimer = 0;
    bool m_MapVisible = true;
    bool m_RangeVisible = true;
    bool m_PhaseTwo = false;
    std::string m_Message;
};
