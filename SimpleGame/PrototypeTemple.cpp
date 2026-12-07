#include "stdafx.h"
#include "Prototype.h"
#include "FrameProfiler.h"
#include "TempleArchitecture.h"
#include <algorithm>
#include <cmath>

namespace
{
    constexpr float HealingPerSecond = 8.0f;
    constexpr float DoorRange = 0.85f;
    constexpr ActorPosition InteriorDoor{0, 2.65};
    constexpr Color Panel{0.04f, 0.065f, 0.065f, 0.94f};
    constexpr Color Text{0.89f, 0.84f, 0.72f, 1};
    constexpr Color Green{0.43f, 0.91f, 0.55f, 1};
} // namespace

bool Prototype::TryEnterTemple()
{
    const Cell site = NearestTemple(m_X, m_Y);
    const auto layout = TempleArchitecture::ForSite(site.first, site.second);
    if (m_LivingWorld.PlayerDead() ||
        !TempleArchitecture::AtEntrance(layout, {m_X - site.first, m_Y - site.second}))
    {
        return false;
    }
    ClearInput();
    m_TempleInterior.emplace(TempleInterior{site, InteriorDoor, 3.14159265f});
    return true;
}

void Prototype::LeaveTemple()
{
    if (ActorDistance(m_TempleInterior->position, InteriorDoor) > DoorRange)
    {
        return;
    }
    m_TempleInterior.reset();
    ClearInput();
    m_LivingWorld.Update(0, {m_X, m_Y}, true);
}

void Prototype::UpdateTempleInterior(float dt)
{
    auto& interior = *m_TempleInterior;
    m_Time += dt;
    m_MessageTimer = std::max(0.0f, m_MessageTimer - dt);
    m_LivingWorld.RestorePlayerHealth(HealingPerSecond * dt);

    const int horizontal = m_Keys['d'] - m_Keys['a'];
    const int vertical = m_Keys['s'] - m_Keys['w'];
    const ActorPosition direction{double(horizontal + vertical), double(vertical - horizontal)};
    const double length = std::hypot(direction.x, direction.y);
    const bool running = m_Keys[' '];
    const auto before = interior.position;
    if (length > 0)
    {
        const double step = std::min(dt, 0.05f) *
                            (running ? LivingWorld::PlayerRunSpeed : LivingWorld::PlayerWalkSpeed);
        interior.position.x = std::clamp(before.x + direction.x / length * step, -2.65, 2.65);
        interior.position.y = std::clamp(before.y + direction.y / length * step, -1.42, 2.8);
    }
    const float distance = ActorDistance(before, interior.position);
    const std::string clip = distance > 0 ? (running ? "run" : "walk") : "idle";
    if (distance > 0)
    {
        interior.yaw = static_cast<float>(
            std::atan2(interior.position.x - before.x, interior.position.y - before.y));
        m_Life.distance += distance;
        if (running)
        {
            m_Life.running += distance;
        }
    }
    if (interior.clip != clip)
    {
        interior.clip = clip;
        interior.animationTime = 0;
    }
    else
    {
        interior.animationTime += dt;
    }
}

void Prototype::DrawTempleInterior()
{
    const auto& interior = *m_TempleInterior;
    const auto layout = TempleArchitecture::ForSite(interior.site.first, interior.site.second);
    auto& r = m_Renderer;
    const float width = static_cast<float>(r.Width());
    const float height = static_cast<float>(r.Height());
    const float zoom = std::clamp(std::min(width / 460, height / 355), 0.45f, 1.6f);
    const SceneView view{r, {0, -1.25}, zoom, m_Time};
    FrameProfiler::SetScene(3, 0, zoom, view.camera.x, view.camera.y);
    r.Begin();

    const auto project = [&](double x, double y, float elevation = 0)
    {
        return view.Project({x, y}, elevation);
    };

    constexpr double Edge = 3.0;
    constexpr float WallHeight = 78;
    const auto rear = project(-Edge, -Edge);
    const auto left = project(-Edge, Edge);
    const auto right = project(Edge, -Edge);
    r.Quad(rear, right, project(Edge, Edge), left, {0.30f, 0.22f, 0.16f, 1});
    for (int row = 0; row < 12; ++row)
    {
        const double y = -Edge + row * 0.5;
        const Color plank = row % 2 ? Color{0.33f, 0.24f, 0.17f, 1} : Color{0.37f, 0.27f, 0.18f, 1};
        r.Quad(project(-Edge, y),
               project(Edge, y),
               project(Edge, y + 0.48),
               project(-Edge, y + 0.48),
               plank);
    }
    r.Quad(rear,
           right,
           project(Edge, -Edge, WallHeight),
           project(-Edge, -Edge, WallHeight),
           {0.25f, 0.15f, 0.11f, 1});
    r.Quad(rear,
           left,
           project(-Edge, Edge, WallHeight),
           project(-Edge, -Edge, WallHeight),
           {0.18f, 0.12f, 0.09f, 1});
    r.Line(project(-Edge, -Edge, 74), project(Edge, -Edge, 74), layout.roof, 8 * zoom);
    r.Line(project(-Edge, -Edge, 74), project(-Edge, Edge, 74), layout.roof, 8 * zoom);
    for (double x : {-2.7, -1.5, 1.5, 2.7})
    {
        r.Line(
            project(x, -Edge), project(x, -Edge, WallHeight), {0.46f, 0.25f, 0.16f, 1}, 5 * zoom);
    }
    r.Quad(project(-0.72, -1.4),
           project(0.72, -1.4),
           project(0.72, Edge),
           project(-0.72, Edge),
           {0.38f, 0.14f, 0.12f, 1});
    for (double x : {-0.72, 0.72})
    {
        r.Line(project(x, -1.4), project(x, Edge), {0.68f, 0.48f, 0.24f, 1}, 2 * zoom);
    }
    TempleArchitecture::DrawPart(
        r, project(0, -2.27), TempleArchitecture::Feature::Buddha, layout, 0.43f * zoom);
    for (double x : {-1.45, 1.45})
    {
        r.Line(project(x, -2.2), project(x, -2.2, 19), {0.62f, 0.46f, 0.27f, 1}, 4 * zoom);
        const auto flame = project(x, -2.2, 21);
        r.Ellipse(flame.x, flame.y, 3 * zoom, 5 * zoom, {1.0f, 0.69f, 0.27f, 1, 3});
    }

    const auto feet = view.Project(interior.position);
    const float hp = m_LivingWorld.PlayerHealth();
    const float maxHp = m_LivingWorld.PlayerMaxHealth();
    const bool recovering = hp < maxHp;
    const float pulse = 0.5f + 0.5f * std::sin(m_Time * 4);
    view.Ring(interior.position,
              0.62f + 0.08f * pulse,
              {0.23f, 0.92f, 0.40f, recovering ? 0.66f : 0.42f, 2.5f},
              2 * zoom);
    r.Ellipse(feet.x, feet.y, 20 * zoom, 10 * zoom, {0.19f, 0.77f, 0.33f, 0.19f, 1.7f});
    if (!r.Appearance("__player__",
                      "",
                      view.ModelAt(interior.position, 0, BowMotion::ModelScale, interior.yaw),
                      interior.clip,
                      interior.animationTime))
    {
        DrawPerson(feet, {0.72f, 0.62f, 0.43f, 1}, true, zoom);
    }
    const int motes = recovering ? 10 : 6;
    for (int i = 0; i < motes; ++i)
    {
        const float angle = m_Time * 1.55f + i * 2.4f;
        const float rise = std::fmod(m_Time * 0.68f + i * 0.113f, 1.0f);
        const Point p = view.Project({interior.position.x + 0.48 * std::cos(angle),
                                      interior.position.y + 0.48 * std::sin(angle)},
                                     7 + 42 * rise);
        const float size = (2.3f - rise) * zoom;
        r.Ellipse(p.x, p.y, size, size, {0.40f, 1.0f, 0.54f, 0.8f * (1 - rise), 3.2f});
    }
    r.FinishWorld();

    r.Rect(0, 0, width, 86, Panel);
    r.Text(24, 30, std::string(layout.name) + " · 법당", Text, true);
    r.Text(24,
           59,
           "체력 " + std::to_string(static_cast<int>(hp)) + " / " +
               std::to_string(static_cast<int>(maxHp)) +
               (recovering ? "   ·   초당 +8 회복" : "   ·   체력 가득"),
           Green);
    view.Bar(24, 68, std::min(238.0f, width - 48), hp / maxHp, Green);
    const Point door = view.Project(InteriorDoor);
    const bool nearExit = ActorDistance(interior.position, InteriorDoor) <= DoorRange;
    r.Text(door.x - 32, door.y + 19, nearExit ? "E 밖으로" : "출입문", Text);
    r.Rect(0, height - 44, width, 44, Panel);
    r.Text(24, height - 17, "WASD 이동   ·   출입문 앞 E 밖으로", Text);
    r.Flush();
}
