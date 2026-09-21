#include "stdafx.h"
#include "NavigationMap.h"
#include <algorithm>
#include <cmath>
#include <queue>

namespace
{
    constexpr int NeighborX[] = {1, -1, 0, 0};
    constexpr int NeighborY[] = {0, 0, 1, -1};
} // namespace

int NavigationMap::Index(int x, int y)
{
    return (y + Radius) * Side + x + Radius;
}

NavigationMap::Position NavigationMap::CellPosition(int index)
{
    return {static_cast<float>(index % Side - Radius), static_cast<float>(index / Side - Radius)};
}

bool NavigationMap::Floor(int x, int y) const
{
    if (std::abs(x) >= Radius || std::abs(y) >= Radius)
    {
        return false;
    }
    const auto kind = m_Map[Index(x, y)].terrain;
    return kind == Terrain::Grass || kind == Terrain::Path;
}

bool NavigationMap::Walkable(Position position, float radius) const
{
    for (float x : {-radius, radius})
    {
        for (float y : {-radius, radius})
        {
            if (!Floor(static_cast<int>(std::floor(position.x + x + 0.5f)),
                       static_cast<int>(std::floor(position.y + y + 0.5f))))
            {
                return false;
            }
        }
    }
    return true;
}

bool NavigationMap::LineOfSight(Position start, Position end, float radius) const
{
    const int steps = std::max(1, static_cast<int>(std::ceil(ActorDistance(start, end) / 0.15f)));
    for (int i = 1; i <= steps; ++i)
    {
        const float t = static_cast<float>(i) / steps;
        if (!Walkable({start.x + (end.x - start.x) * t, start.y + (end.y - start.y) * t}, radius))
        {
            return false;
        }
    }
    return true;
}

void NavigationMap::Move(Position& position, Position delta, float radius) const
{
    const int steps =
        std::max(1, static_cast<int>(std::ceil(std::hypot(delta.x, delta.y) / 0.12f)));
    for (int i = 0; i < steps; ++i)
    {
        if (Walkable({position.x + delta.x / steps, position.y}, radius))
        {
            position.x += delta.x / steps;
        }
        if (Walkable({position.x, position.y + delta.y / steps}, radius))
        {
            position.y += delta.y / steps;
        }
    }
}

std::array<int, NavigationMap::Side * NavigationMap::Side>
NavigationMap::Flood(Position source) const
{
    std::array<int, Side * Side> distances;
    distances.fill(-1);
    const int x = static_cast<int>(std::floor(source.x + 0.5f));
    const int y = static_cast<int>(std::floor(source.y + 0.5f));
    if (!Floor(x, y))
    {
        return distances;
    }
    std::queue<int> pending;
    pending.push(Index(x, y));
    distances[Index(x, y)] = 0;
    while (!pending.empty())
    {
        const int current = pending.front();
        pending.pop();
        const Position cell = CellPosition(current);
        for (int n = 0; n < 4; ++n)
        {
            const int nx = static_cast<int>(cell.x) + NeighborX[n];
            const int ny = static_cast<int>(cell.y) + NeighborY[n];
            if (Floor(nx, ny) && distances[Index(nx, ny)] < 0)
            {
                distances[Index(nx, ny)] = distances[current] + 1;
                pending.push(Index(nx, ny));
            }
        }
    }
    return distances;
}

void NavigationMap::Carve(int x, int y, int radius)
{
    for (int oy = -radius; oy <= radius; ++oy)
    {
        for (int ox = -radius; ox <= radius; ++ox)
        {
            if (std::abs(x + ox) < Radius && std::abs(y + oy) < Radius)
            {
                m_Map[Index(x + ox, y + oy)].terrain = Terrain::Path;
            }
        }
    }
}

void NavigationMap::Generate(std::mt19937& random)
{
    for (int y = -Radius; y <= Radius; ++y)
    {
        for (int x = -Radius; x <= Radius; ++x)
        {
            Tile& tile = m_Map[Index(x, y)];
            tile.variation = random();
            const unsigned roll = random() % 100;
            tile.terrain = roll < 9    ? Terrain::Water
                           : roll < 19 ? Terrain::Tree
                           : roll < 25 ? Terrain::Rock
                                       : Terrain::Grass;
            if (std::abs(x) == Radius || std::abs(y) == Radius)
            {
                tile.terrain = Terrain::Rock;
            }
        }
    }
    const int bx = random() % 2 ? 14 : -14;
    const int by = random() % 2 ? 14 : -14;
    m_BossPosition = {static_cast<float>(bx), static_cast<float>(by)};

    // Guaranteed three-tile-wide spine, open start, and roomy boss arena.
    for (int x = std::min(0, bx); x <= std::max(0, bx); ++x)
    {
        Carve(x, 0, 1);
    }
    for (int y = std::min(0, by); y <= std::max(0, by); ++y)
    {
        Carve(bx, y, 1);
    }
    Carve(0, 0, 3);
    Carve(bx, by, 4);

    // Runtime connectivity construction, not a test: discard isolated walkable pockets.
    m_Flow = Flood({0, 0});
    m_SpawnCells.clear();
    for (int i = 0; i < Side * Side; ++i)
    {
        if (m_Flow[i] >= 0)
        {
            m_SpawnCells.push_back(CellPosition(i));
        }
        else if (m_Map[i].terrain == Terrain::Grass || m_Map[i].terrain == Terrain::Path)
        {
            m_Map[i].terrain = Terrain::Rock;
        }
    }
    m_FlowTimer = 0;
}

void NavigationMap::UpdateFlow(Position target, float dt)
{
    m_FlowTimer -= dt;
    if (m_FlowTimer <= 0)
    {
        m_Flow = Flood(target);
        m_FlowTimer = 0.20f;
    }
}

NavigationMap::Position NavigationMap::NextWaypoint(Position position) const
{
    const int x = static_cast<int>(std::floor(position.x + 0.5));
    const int y = static_cast<int>(std::floor(position.y + 0.5));
    Position waypoint{static_cast<double>(x), static_cast<double>(y)};
    if (!Floor(x, y) || ActorDistance(position, waypoint) >= 0.08f)
    {
        return waypoint;
    }
    int best = m_Flow[Index(x, y)];
    for (int n = 0; n < 4; ++n)
    {
        const int nx = x + NeighborX[n];
        const int ny = y + NeighborY[n];
        if (Floor(nx, ny))
        {
            const int distance = m_Flow[Index(nx, ny)];
            if (distance >= 0 && (best < 0 || distance < best))
            {
                best = distance;
                waypoint = {static_cast<double>(nx), static_cast<double>(ny)};
            }
        }
    }
    return waypoint;
}
