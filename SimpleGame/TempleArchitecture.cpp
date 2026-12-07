#include "stdafx.h"
#include "TempleArchitecture.h"
#include <algorithm>
#include <cmath>

namespace
{
    using TempleArchitecture::Feature;
    using TempleArchitecture::Layout;
    using TempleArchitecture::Style;

    const Color Stone{0.45f, 0.48f, 0.43f, 1};
    const Color Wood{0.36f, 0.18f, 0.13f, 1};
    const Color Trim{0.27f, 0.44f, 0.37f, 1};
    const Color Gold{0.70f, 0.55f, 0.30f, 1};
    const Color Light{0.96f, 0.65f, 0.28f, 1, 3.8f};
    constexpr double BodyMargin = 0.18;
    constexpr double GatePost = 0.78;
    constexpr double BuddhaBaseWidth = 1.18;
    constexpr double BuddhaBaseDepth = 1.02;

    int StyleIndex(std::int64_t x, std::int64_t y)
    {
        const std::int64_t column = (x - 12) / 48;
        const std::int64_t row = (y + 12) / 48;
        return static_cast<int>(((column + 2 * row) % 4 + 4) % 4);
    }

    Color Tint(Color color, float amount)
    {
        return {color.r * amount, color.g * amount, color.b * amount, color.a, color.emission};
    }

    // Local world coordinates keep the visible foundations and collision footprints aligned.
    struct Builder
    {
        Renderer& r;
        Point origin;
        float z;

        Point At(double x, double y, float height) const
        {
            return {origin.x + static_cast<float>(x - y) * 32 * z,
                    origin.y + (static_cast<float>(x + y) * 16 - height) * z};
        }

        void Box(double x, double y, double w, double d, float base, float top, Color color) const
        {
            const Point a = At(x - w, y - d, top);
            const Point b = At(x + w, y - d, top);
            const Point c = At(x + w, y + d, top);
            const Point e = At(x - w, y + d, top);
            r.Quad(e, c, At(x + w, y + d, base), At(x - w, y + d, base), Tint(color, 0.78f));
            r.Quad(c, b, At(x + w, y - d, base), At(x + w, y + d, base), Tint(color, 0.58f));
            r.Quad(a, b, c, e, color);
        }

        void Roof(double w, double d, float height, float rise, Color color) const
        {
            const Point a = At(-w, -d, height + 7);
            const Point b = At(w, -d, height + 7);
            const Point c = At(w, d, height + 7);
            const Point e = At(-w, d, height + 7);
            const Point ridgeA = At(-w, 0, height + rise);
            const Point ridgeB = At(w, 0, height + rise);
            const Point lipA = At(-w, d, height);
            const Point lipB = At(w, d, height);
            r.Quad(a, b, ridgeB, ridgeA, Tint(color, 0.72f));
            r.Triangle(b, c, ridgeB, Tint(Wood, 0.7f));
            r.Quad(ridgeA, ridgeB, c, e, color);
            r.Quad(e, c, lipB, lipA, Tint(color, 0.6f));
            r.Line(lipA, lipB, Trim, 3 * z);
            r.Line(ridgeA, ridgeB, Tint(color, 1.6f), 3 * z);
            r.Triangle(e, At(-w - 0.16, d + 0.1, height + 18), At(-w + 0.4, d, height + 8), color);
            r.Triangle(c, At(w + 0.16, d + 0.1, height + 18), At(w - 0.4, d, height + 8), color);

            for (int i = 1; i < 12; ++i)
            {
                const double x = -w + 2 * w * i / 12;
                r.Line(At(x, 0, height + rise), At(x, d, height + 7), Tint(color, 1.32f), z);
            }
        }

        void Steps(double depth, float height = 14, double halfWidth = 0.64, int count = 5) const
        {
            for (int step = 0; step < count; ++step)
            {
                const double y = depth + 0.15 + step * 0.19;
                const float top = height - step * (height - 4) / (count - 1);
                Box(0, y, halfWidth, 0.11, 0, top, Tint(Stone, 1.08f));
            }
        }

        void Hall(double w,
                  double d,
                  float base,
                  float height,
                  Color roof,
                  bool doubleRoof,
                  int bays = 5,
                  float plinthHeight = 14) const
        {
            const float ledge = base + plinthHeight * 0.57f;
            const float floor = base + plinthHeight;
            Box(0, 0, w + 0.14, d + 0.14, base, ledge, Tint(Stone, 0.8f));
            Box(0, 0, w + 0.08, d + 0.08, ledge, floor, Stone);
            const float eaves = floor + height;
            Box(0, 0, w, d, floor, eaves, {0.36f, 0.32f, 0.23f, 1});

            // Red columns and bracket sets follow the number of bays in each hall.
            for (int bay = 0; bay < bays; ++bay)
            {
                const double left = -w + 2 * w * bay / bays + 0.08;
                const double right = -w + 2 * w * (bay + 1) / bays - 0.08;
                const float sill = floor + (bay == bays / 2 ? 1 : height * 0.2f);
                const float lintel = floor + height * 0.75f;
                const Color panel =
                    bay == bays / 2 ? Color{0.10f, 0.12f, 0.10f, 1} : Tint(Light, 0.72f);
                r.Quad(At(left, d + 0.01, lintel),
                       At(right, d + 0.01, lintel),
                       At(right, d + 0.01, sill),
                       At(left, d + 0.01, sill),
                       panel);
                for (int bar = 1; bar <= 2; ++bar)
                {
                    const double x = left + (right - left) * bar / 3;
                    r.Line(At(x, d + 0.02, sill), At(x, d + 0.02, lintel), Wood, 1.5f * z);
                }
                r.Line(At(left, d + 0.02, (sill + lintel) * 0.5f),
                       At(right, d + 0.02, (sill + lintel) * 0.5f),
                       Wood,
                       z);
            }
            for (int i = 0; i <= bays; ++i)
            {
                const double x = -w + 2 * w * i / bays;
                Box(x, d + 0.025, 0.045, 0.045, floor, eaves, Wood);
                Box(x, d + 0.06, 0.12, 0.09, eaves - 9, eaves - 4, Trim);
                Box(x, d + 0.08, 0.18, 0.11, eaves - 4, eaves, Gold);
            }
            for (int i = 0; i < 3; ++i)
            {
                Box(w + 0.01, -d + d * i, 0.045, 0.045, floor, eaves, Wood);
            }
            r.Line(At(-w, d + 0.05, eaves - 13), At(w, d + 0.05, eaves - 13), Trim, 5 * z);
            Roof(w + 0.38, d + 0.33, eaves, 29, roof);
            if (doubleRoof)
            {
                Box(0, 0, w * 0.73, d * 0.62, eaves + 17, eaves + 37, Wood);
                r.Line(At(-w * 0.73, d * 0.62, eaves + 29),
                       At(w * 0.73, d * 0.62, eaves + 29),
                       Gold,
                       3 * z);
                Roof(w * 0.87, d * 0.83, eaves + 37, 28, roof);
            }
        }

        void Buddha() const
        {
            const Color bronze{0.62f, 0.53f, 0.35f, 1};
            const Color robe{0.49f, 0.43f, 0.30f, 1};
            const Color shadow{0.29f, 0.29f, 0.22f, 1};
            const Color hair{0.23f, 0.27f, 0.25f, 1};
            const auto p = [this](float x, float height)
            {
                return Point{origin.x + x * z, origin.y - height * z};
            };
            const auto oval =
                [this, &p](float x, float height, float width, float depth, Color color)
            {
                const Point center = p(x, height);
                r.Ellipse(center.x, center.y, width * z, depth * z, color);
            };

            // A thin metal nimbus catches light; the HDR pass supplies any bloom.
            const Point halo = p(0, 187);
            r.Ring(halo.x, halo.y, 57 * z, 65 * z, {0.92f, 0.76f, 0.40f, 0.85f, 1.6f}, 3 * z);
            r.Ring(halo.x, halo.y, 50 * z, 58 * z, Gold, z);

            oval(0, -3, 78, 20, {0.025f, 0.035f, 0.035f, 0.35f});
            Box(0, 0, BuddhaBaseWidth, BuddhaBaseDepth, 0, 12, Tint(Stone, 0.87f));
            Box(0, 0, 1.04, 0.90, 12, 24, Stone);
            oval(0, 28, 68, 17, shadow);
            oval(0, 40, 70, 18, bronze);
            for (int petal = -3; petal <= 3; ++petal)
            {
                const float x = petal * 17.0f;
                const float height = 38.0f - std::abs(petal) * 2;
                r.Quad(p(x - 12, height + 5),
                       p(x, height + 14),
                       p(x + 12, height + 5),
                       p(x, height - 9),
                       Tint(bronze, 1.08f));
                r.Line(p(x, height + 10), p(x, height - 5), Tint(bronze, 0.72f), z);
            }
            oval(0, 48, 59, 11, shadow);

            // Crossed legs, layered robe and both hands resting in the lap.
            oval(-29, 66, 38, 19, robe);
            oval(29, 66, 38, 19, Tint(robe, 0.84f));
            r.Quad(p(-26, 153), p(27, 153), p(42, 91), p(-42, 91), robe);
            r.Triangle(p(-26, 153), p(8, 141), p(-42, 91), Tint(robe, 1.14f));
            r.Triangle(p(8, 141), p(27, 153), p(42, 91), Tint(robe, 0.76f));
            oval(0, 85, 43, 18, robe);
            for (int fold = 0; fold < 5; ++fold)
            {
                const float y = 133.0f - fold * 11;
                r.Line(
                    p(-20 - fold * 2.0f, y), p(19 + fold * 3.0f, y - 16), Tint(robe, 0.70f), 2 * z);
            }
            r.Quad(p(-28, 146), p(-18, 132), p(-34, 101), p(-48, 105), Tint(robe, 1.12f));
            r.Quad(p(28, 146), p(48, 105), p(34, 101), p(18, 132), Tint(robe, 0.87f));
            r.Quad(p(-48, 108), p(-36, 113), p(-5, 93), p(-12, 85), bronze);
            r.Quad(p(48, 108), p(36, 113), p(5, 93), p(12, 85), Tint(bronze, 0.85f));
            oval(-6, 90, 15, 5, Tint(bronze, 1.08f));
            oval(6, 94, 14, 5, bronze);
            r.Line(p(-5, 94), p(3, 98), Tint(bronze, 1.12f), 2 * z);
            oval(-13, 59, 23, 6, bronze);
            oval(15, 64, 22, 6, Tint(bronze, 0.89f));
            r.Line(p(-56, 64), p(-25, 72), shadow, 2 * z);
            r.Line(p(56, 64), p(25, 72), shadow, 2 * z);

            // Elongated ears, closed eyes and a crown knot distinguish the seated Buddha.
            oval(0, 155, 11, 14, bronze);
            oval(-26, 181, 5, 15, bronze);
            oval(26, 181, 5, 15, Tint(bronze, 0.83f));
            oval(0, 189, 25, 32, Tint(bronze, 0.84f));
            oval(-3, 185, 21, 28, bronze);
            oval(0, 209, 25, 13, hair);
            oval(0, 225, 10, 9, hair);
            for (int curl = -2; curl <= 2; ++curl)
            {
                oval(curl * 9.0f, 205 + (curl % 2 == 0 ? 4.0f : 0.0f), 4, 4, Tint(hair, 1.3f));
            }
            r.Line(p(-15, 188), p(-7, 186), shadow, 2 * z);
            r.Line(p(7, 186), p(15, 188), shadow, 2 * z);
            r.Line(p(0, 185), p(-2, 177), Tint(bronze, 0.74f), 2 * z);
            r.Line(p(-2, 177), p(3, 177), Tint(bronze, 1.15f), z);
            r.Line(p(-6, 170), p(6, 170), shadow, z);
            oval(0, 195, 2, 2, Gold);
        }

        void OpenPavilion(double w, double d, float height, Color roof, bool bell) const
        {
            Box(-w, -d, 0.055, 0.055, 0, height, Wood);
            Box(w, -d, 0.055, 0.055, 0, height, Wood);
            if (bell)
            {
                const Point p = At(0, 0, height - 24);
                r.Line(At(0, 0, height), p, Gold, 3 * z);
                r.Ellipse(p.x, p.y + 3 * z, 10 * z, 7 * z, Gold);
                r.Quad({p.x - 10 * z, p.y},
                       {p.x + 10 * z, p.y},
                       {p.x + 15 * z, p.y + 23 * z},
                       {p.x - 15 * z, p.y + 23 * z},
                       Tint(Gold, 0.75f));
                r.Ellipse(p.x, p.y + 23 * z, 16 * z, 5 * z, Gold);
                r.Line({p.x - 24 * z, p.y + 13 * z}, {p.x + 8 * z, p.y + 20 * z}, Wood, 5 * z);
            }
            Box(-w, d, 0.055, 0.055, 0, height, Wood);
            Box(w, d, 0.055, 0.055, 0, height, Wood);
            Roof(w + 0.32, d + 0.28, height, 25, roof);
        }
    };

    bool FootprintContains(double x, double y, double w, double d)
    {
        return std::abs(x) <= w + BodyMargin && std::abs(y) <= d + BodyMargin;
    }
} // namespace

bool TempleArchitecture::IsCoastalSite(std::int64_t x, std::int64_t y)
{
    return x == 12 && y == 36;
}

int TempleArchitecture::CourtyardRadiusForSite(std::int64_t x, std::int64_t y)
{
    if (IsCoastalSite(x, y))
    {
        return 8;
    }
    return StyleIndex(x, y) == static_cast<int>(Style::GrandHall) ? 6 : 4;
}

bool TempleArchitecture::OnCoastalDeck(double localX, double localY)
{
    return std::abs(localX) <= 1.28 && localY >= 1.6 && localY <= 8.0;
}

float TempleArchitecture::CoastalDeckHeight(double localY)
{
    return static_cast<float>(54 - 48 * std::clamp(localY - 7.0, 0.0, 1.0));
}

TempleArchitecture::Layout TempleArchitecture::ForSite(std::int64_t x, std::int64_t y)
{
    if (IsCoastalSite(x, y))
    {
        return {Style::Coastal,
                "해암사",
                "바위 해안 · 삼연 석교와 관음상",
                2.4,
                1.15,
                84,
                5,
                {0.12f, 0.15f, 0.16f, 1},
                {{{Feature::SideHall, {-4.8, 0}},
                  {Feature::SideHall, {4.8, 0}},
                  {Feature::StonePagoda, {-3.3, 1}},
                  {Feature::Buddha, {0, -5}},
                  {Feature::Bridge, {0, 4.8}}}},
                5,
                {0, -1.5}};
    }
    const std::int64_t column = (x - 12) / 48;
    const std::int64_t row = (y + 12) / 48;
    const int index = StyleIndex(x, y);
    const std::uint64_t seed = static_cast<std::uint64_t>(column) * 0x9e3779b97f4a7c15ULL ^
                               static_cast<std::uint64_t>(row) * 0xbf58476d1ce4e5b9ULL;
    static const std::array<Layout, 4> designs = {{{Style::GrandHall,
                                                    "월명사",
                                                    "칠칸 대법당 · 대불과 쌍석탑",
                                                    2.8,
                                                    2.1,
                                                    88,
                                                    3,
                                                    {0.17f, 0.25f, 0.29f, 1},
                                                    {{{Feature::StonePagoda, {-4.6, 0.8}},
                                                      {Feature::StonePagoda, {4.5, 0.8}},
                                                      {Feature::Lantern, {-0.4, 4.6}},
                                                      {Feature::Lantern, {4.7, 2.7}},
                                                      {Feature::Buddha, {2.9, -4.6}}}},
                                                    5},
                                                   {Style::Tower,
                                                    "청운사",
                                                    "하늘에 닿는 삼층 목탑",
                                                    1.25,
                                                    1.15,
                                                    47,
                                                    4,
                                                    {0.27f, 0.31f, 0.37f, 1},
                                                    {{{Feature::SideHall, {-2.8, -0.4}},
                                                      {Feature::SideHall, {0.1, -2.8}},
                                                      {Feature::Lantern, {-0.3, 3.3}},
                                                      {Feature::Lantern, {3.3, -0.3}}}}},
                                                   {Style::BellSanctuary,
                                                    "현암사",
                                                    "산문 너머의 범종각",
                                                    1.65,
                                                    1.35,
                                                    72,
                                                    3,
                                                    {0.23f, 0.24f, 0.23f, 1},
                                                    {{{Feature::BellTower, {-2.9, 0.1}},
                                                      {Feature::Gate, {2.7, 2.7}},
                                                      {Feature::Lantern, {-0.1, 3.2}},
                                                      {Feature::StonePagoda, {3.2, -0.5}}}}},
                                                   {Style::LotusHall,
                                                    "연화사",
                                                    "연꽃 석지와 푸른 회랑",
                                                    1.95,
                                                    1.3,
                                                    58,
                                                    5,
                                                    {0.12f, 0.33f, 0.29f, 1},
                                                    {{{Feature::Cloister, {-2.9, 0}},
                                                      {Feature::Cloister, {0, -2.8}},
                                                      {Feature::LotusPool, {0.2, 3.1}},
                                                      {Feature::Lantern, {3.2, 0.1}}}}}}};
    Layout layout = designs[index];
    layout.halfWidth += (seed % 3) * 0.045;
    layout.wallHeight += static_cast<float>((seed >> 8) % 3) * 3;
    layout.roof = Tint(layout.roof, 0.96f + static_cast<float>((seed >> 16) % 5) * 0.025f);
    return layout;
}

ActorPosition TempleArchitecture::Entrance(const Layout& layout)
{
    const double steps = layout.style == Style::GrandHall ? 1.58 : 1.15;
    const double side = layout.style == Style::LotusHall ? -0.65 : 0.0;
    return {layout.hallOffset.x + side, layout.hallOffset.y + layout.halfDepth + steps};
}

bool TempleArchitecture::AtEntrance(const Layout& layout, ActorPosition localPosition)
{
    const double facade = layout.hallOffset.y + layout.halfDepth + 0.32;
    return localPosition.y > facade && ActorDistance(localPosition, Entrance(layout)) <= 0.85f;
}

bool TempleArchitecture::Blocked(const Layout& layout, double localX, double localY)
{
    if (FootprintContains(localX - layout.hallOffset.x,
                          localY - layout.hallOffset.y,
                          layout.halfWidth + 0.14,
                          layout.halfDepth + 0.14))
    {
        return true;
    }
    for (unsigned i = 0; i < layout.partCount; ++i)
    {
        const Part& part = layout.parts[i];
        const double x = localX - part.offset.x;
        const double y = localY - part.offset.y;
        switch (part.feature)
        {
            case Feature::StonePagoda:
                if (FootprintContains(x, y, 0.48, 0.48))
                {
                    return true;
                }
                break;
            case Feature::SideHall:
                if (FootprintContains(x,
                                      y,
                                      layout.style == Style::Coastal ? 1.31 : 0.94,
                                      layout.style == Style::Coastal ? 1.04 : 0.72))
                {
                    return true;
                }
                break;
            case Feature::Cloister:
                if (FootprintContains(x - 0.8, y - 0.42, 0.055, 0.055) ||
                    FootprintContains(x + 0.8, y - 0.42, 0.055, 0.055) ||
                    FootprintContains(x - 0.8, y + 0.42, 0.055, 0.055) ||
                    FootprintContains(x + 0.8, y + 0.42, 0.055, 0.055))
                {
                    return true;
                }
                break;
            case Feature::BellTower:
                if (FootprintContains(x, y, 0.72, 0.72))
                {
                    return true;
                }
                break;
            case Feature::LotusPool:
                if (std::hypot(x, y) < 0.88)
                {
                    return true;
                }
                break;
            case Feature::Gate:
                // The gate is open. Only the two diagonal posts obstruct the entrance.
                if (FootprintContains(x - GatePost, y + GatePost, 0.09, 0.09) ||
                    FootprintContains(x + GatePost, y - GatePost, 0.09, 0.09))
                {
                    return true;
                }
                break;
            case Feature::Lantern:
                if (FootprintContains(x, y, 0.18, 0.18))
                {
                    return true;
                }
                break;
            case Feature::Bridge:
                if (std::abs(y) <= 3.3 && std::abs(x) >= 0.92 && std::abs(x) <= 1.5)
                {
                    return true;
                }
                break;
            case Feature::Buddha:
                if (FootprintContains(x, y, BuddhaBaseWidth, BuddhaBaseDepth))
                {
                    return true;
                }
                break;
        }
    }
    return false;
}

void TempleArchitecture::DrawMain(Renderer& renderer,
                                  Point origin,
                                  const Layout& layout,
                                  float zoom)
{
    const Builder b{renderer, origin, zoom};
    renderer.Ellipse(origin.x,
                     origin.y + 9 * zoom,
                     static_cast<float>(layout.halfWidth + layout.halfDepth) * 36 * zoom,
                     36 * zoom,
                     {0.025f, 0.035f, 0.035f, 0.36f});
    const bool grandHall = layout.style == Style::GrandHall;
    b.Steps(layout.halfDepth + 0.14,
            grandHall ? 24.0f : 14.0f,
            grandHall ? 1.05 : 0.64,
            grandHall ? 7 : 5);
    if (layout.style == Style::Tower)
    {
        float base = 0;
        for (int tier = 0; tier < 3; ++tier)
        {
            const double scale = 1.0 - tier * 0.19;
            const float height = layout.wallHeight - tier * 5;
            b.Hall(layout.halfWidth * scale,
                   layout.halfDepth * scale,
                   base,
                   height,
                   layout.roof,
                   false);
            base += height + 34;
        }
        const Point top = b.At(0, 0, base + 10);
        renderer.Line(b.At(0, 0, base - 1), b.At(0, 0, base + 30), Gold, 3 * zoom);
        renderer.Ellipse(top.x, top.y, 6 * zoom, 3 * zoom, Gold);
    }
    else
    {
        b.Hall(layout.halfWidth,
               layout.halfDepth,
               0,
               layout.wallHeight,
               layout.roof,
               grandHall || layout.style == Style::LotusHall,
               grandHall ? 7 : 5,
               grandHall ? 24.0f : 14.0f);
    }
}

void TempleArchitecture::DrawPart(
    Renderer& renderer, Point origin, Feature feature, const Layout& layout, float zoom)
{
    const Builder b{renderer, origin, zoom};
    switch (feature)
    {
        case Feature::StonePagoda:
        {
            b.Box(0, 0, 0.48, 0.48, 0, 10, Stone);
            for (int i = 0; i < layout.pagodaTiers; ++i)
            {
                const double w = 0.36 - i * 0.04;
                const float base = 10.0f + i * 20;
                b.Box(0, 0, w * 0.65, w * 0.65, base, base + 15, Tint(Stone, 1.12f));
                b.Roof(w + 0.12, w + 0.12, base + 14, 10, Tint(Stone, 0.87f));
            }
            renderer.Line(b.At(0, 0, 15.0f + layout.pagodaTiers * 20),
                          b.At(0, 0, 30.0f + layout.pagodaTiers * 20),
                          Gold,
                          2 * zoom);
            break;
        }
        case Feature::BellTower:
            b.Box(0, 0, 0.72, 0.72, 0, 9, Stone);
            b.OpenPavilion(0.57, 0.57, 82, layout.roof, true);
            break;
        case Feature::SideHall:
            b.Hall(0.8, 0.58, 0, 32, layout.roof, false);
            break;
        case Feature::Cloister:
            b.OpenPavilion(0.8, 0.42, 42, layout.roof, false);
            break;
        case Feature::LotusPool:
        {
            // A shallow stone basin with leaves and a warm lotus at its center.
            renderer.Ellipse(origin.x, origin.y, 33 * zoom, 16 * zoom, Tint(Stone, 0.7f));
            renderer.Ellipse(origin.x, origin.y - 5 * zoom, 32 * zoom, 16 * zoom, Stone);
            renderer.Ellipse(
                origin.x, origin.y - 6 * zoom, 27 * zoom, 12 * zoom, {0.09f, 0.24f, 0.25f, 1});
            for (int i = -1; i <= 1; ++i)
            {
                renderer.Ellipse(origin.x + i * 15 * zoom,
                                 origin.y - (6 + i * 2) * zoom,
                                 8 * zoom,
                                 3.5f * zoom,
                                 {0.22f, 0.39f, 0.28f, 1});
                renderer.Triangle({origin.x + i * 7 * zoom, origin.y - 6 * zoom},
                                  {origin.x + (i * 7 - 4) * zoom, origin.y - 15 * zoom},
                                  {origin.x + (i * 7 + 4) * zoom, origin.y - 12 * zoom},
                                  {0.83f, 0.56f, 0.51f, 1});
            }
            break;
        }
        case Feature::Gate:
            // Posts straddle the diagonal approach; no wall or foundation across the passage.
            b.Box(-GatePost, GatePost, 0.09, 0.09, 0, 78, Wood);
            b.Box(GatePost, -GatePost, 0.09, 0.09, 0, 78, Wood);
            renderer.Line(
                b.At(-GatePost, GatePost, 70), b.At(GatePost, -GatePost, 70), Trim, 6 * zoom);
            b.Roof(1.06, 1.06, 78, 27, layout.roof);
            break;
        case Feature::Lantern:
        {
            b.Box(0, 0, 0.18, 0.18, 0, 6, Stone);
            b.Box(0, 0, 0.065, 0.065, 6, 27, Stone);
            b.Box(0, 0, 0.12, 0.12, 27, 37, Light);
            b.Roof(0.26, 0.26, 38, 9, layout.roof);
            break;
        }
        case Feature::Bridge:
            b.Box(0, -0.5, 1.28, 2.7, -4, 0, Stone);
            renderer.Quad(b.At(-1.28, 2.2, 0),
                          b.At(1.28, 2.2, 0),
                          b.At(1.28, 3.2, -48),
                          b.At(-1.28, 3.2, -48),
                          Stone);
            break;
        case Feature::Buddha:
            b.Buddha();
            break;
    }
}
