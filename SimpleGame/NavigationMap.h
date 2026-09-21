#pragma once
#include "Actor.h"
#include <array>
#include <random>
#include <vector>

class NavigationMap
{
public:
    using Position = ActorPosition;
    enum class Terrain
    {
        Grass,
        Path,
        Water,
        Tree,
        Rock
    };

    struct Tile
    {
        Terrain terrain = Terrain::Grass;
        unsigned variation = 0;
    };

    static constexpr int Radius = 22;
    static constexpr int Side = Radius * 2 + 1;
    static constexpr float PlayerRadius = 0.20f;
    static int Index(int x, int y);
    static Position CellPosition(int index);
    void Generate(std::mt19937& random);
    bool Floor(int x, int y) const;
    bool Walkable(Position position, float radius = PlayerRadius) const;
    bool LineOfSight(Position start, Position end, float radius = 0.04f) const;
    void Move(Position& position, Position delta, float radius) const;
    void UpdateFlow(Position target, float dt);
    Position NextWaypoint(Position position) const;

    const std::array<Tile, Side * Side>& Tiles() const
    {
        return m_Map;
    }

    const std::vector<Position>& SpawnCells() const
    {
        return m_SpawnCells;
    }

    Position BossPosition() const
    {
        return m_BossPosition;
    }

private:
    std::array<int, Side * Side> Flood(Position source) const;
    void Carve(int x, int y, int radius);
    std::array<Tile, Side * Side> m_Map{};
    std::array<int, Side * Side> m_Flow{};
    std::vector<Position> m_SpawnCells;
    Position m_BossPosition;
    float m_FlowTimer = 0;
};
