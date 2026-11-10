#pragma once
#include "Actor.h"
#include "Renderer.h"
#include <array>
#include <cstdint>

namespace TempleArchitecture
{
    enum class Style
    {
        GrandHall,
        Tower,
        BellSanctuary,
        LotusHall,
        Coastal
    };

    enum class Feature
    {
        StonePagoda,
        BellTower,
        SideHall,
        Cloister,
        LotusPool,
        Gate,
        Lantern,
        Buddha,
        Bridge
    };

    struct Part
    {
        Feature feature;
        ActorPosition offset;
    };

    // A site has one immutable layout, shared by rendering and collision queries.
    struct Layout
    {
        Style style;
        const char* name;
        const char* character;
        double halfWidth;
        double halfDepth;
        float wallHeight;
        int pagodaTiers;
        Color roof;
        std::array<Part, 5> parts;
        unsigned partCount = 4;
    };

    bool IsCoastalSite(std::int64_t x, std::int64_t y);
    int CourtyardRadiusForSite(std::int64_t x, std::int64_t y);
    Layout ForSite(std::int64_t x, std::int64_t y);
    bool Blocked(const Layout& layout, double localX, double localY);
    void DrawMain(Renderer& renderer, Point origin, const Layout& layout, float zoom);
    void
    DrawPart(Renderer& renderer, Point origin, Feature feature, const Layout& layout, float zoom);
} // namespace TempleArchitecture
