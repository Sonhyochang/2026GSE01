#pragma once
#include "Renderer.h"
#include "LevelOne.h"
#include "SceneView.h"
#include "LivingWorld.h"
#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <utility>

class Prototype
{
public:
    explicit Prototype(Renderer& renderer);
    void Update(float dt);
    void Draw();
    void Key(unsigned char key, bool down);

    void ClearInput()
    {
        m_Keys.fill(false);
    }

    void Zoom(int direction);
    void VisitCoastalTemple();
    bool Save();

private:
    using Coord = std::int64_t;
    using Cell = std::pair<Coord, Coord>;
    enum class Ground
    {
        Grass,
        Road,
        Water,
        Stone,
        Farm
    };

    struct Tile
    {
        Coord x = 0;
        Coord y = 0;
        Ground ground = Ground::Grass;
        float height = 0;
        unsigned detail = 0;
        bool tree = false;
        bool rock = false;
        bool temple = false;
    };

    static constexpr int ChunkSize = 8;

    struct Chunk
    {
        std::array<Tile, ChunkSize * ChunkSize> tiles;
    };

    // Emotional tone is explicitly selected; movement is not evidence of real emotion.
    struct Life
    {
        double distance = 0;
        double running = 0;
        int talks = 0;
        int shrines = 0;
        int tone = 0;
    };

    struct Heir
    {
        std::uint64_t id;
        double x;
        double y;
        Life life;
        int meetings = 0;
    };

    struct TempleInterior
    {
        Cell site;
        ActorPosition position;
        float yaw = 0;
        float animationTime = 0;
        std::string clip = "idle";
    };

    static std::uint64_t Hash(Coord x, Coord y);
    static Coord FloorDiv(Coord value, Coord divisor);
    static Coord Mod(Coord value, Coord divisor);
    static Cell NearestTemple(double x, double y);
    static Tile Generate(Coord x, Coord y);
    static std::string Trait(const Life& life);
    static const char* Tone(int tone);
    void Stream();
    bool Walkable(double x, double y) const;
    float Elevation(double x, double y) const;
    Point Project(double x, double y, float height = 0) const;
    void SyncScene();
    void CreateScene();
    void UpdatePlayerActor(Actor& actor, float dt);
    void AddChunkActors(const Cell& cell, const Chunk& chunk);
    void DrawTile(const Tile& tile, const SceneView& view, const Actor& actor);
    void DrawTree(Point p, unsigned variation, float zoom);
    void DrawPerson(Point p, Color cloak, bool player, float zoom);
    void DrawHud();
    bool TryEnterTemple();
    void LeaveTemple();
    void UpdateTempleInterior(float dt);
    void DrawTempleInterior();
    void Interact();
    void Die();
    void Notify(const std::string& message);
    void Load();

    Renderer& m_Renderer;
    float m_FireArrowCooldown = 0;
    LevelOne m_LevelOne;
    SceneGraph m_Scene;
    LivingWorld m_LivingWorld;
    std::map<Cell, ActorId> m_ChunkActors;
    std::map<std::uint64_t, ActorId> m_HeirActors;
    ActorId m_PlayerActor = 0;
    std::map<Cell, Chunk> m_Chunks;
    std::set<Cell> m_Claimed;
    std::optional<TempleInterior> m_TempleInterior;
    std::vector<Heir> m_Heirs;
    std::array<bool, 256> m_Keys{};
    Life m_Life;
    double m_X = 0;
    double m_Y = 0;
    double m_CameraX = 0;
    double m_CameraY = 0;
    float m_Zoom = 1.0f;
    float m_Time = 0;
    float m_PlayerAnimationTime = 0;
    float m_PlayerYaw = 0;
    std::string m_PlayerClip = "idle";
    float m_SaveTimer = 0;
    float m_HeirRetryAt = 0;
    float m_MessageTimer = 10;
    std::uint64_t m_Deaths = 0;
    bool m_Grid = false;
    bool m_Dialogue = false;
    bool m_LoadBlocked = false;
    int m_Radius = 3;
    std::string m_Message =
        "솔내마을: E 대화 / 자동 활 사냥 / Q 전환 / J PK / TAB 관찰 / R·Y·U 시장 거래";
    std::string m_Speaker;
    std::string m_Line;
};
