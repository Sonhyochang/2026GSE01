#include "stdafx.h"
#include "SceneView.h"
#include <algorithm>
#include <cmath>

Point SceneView::Project(ActorPosition position, float height) const
{
    const float x = static_cast<float>(position.x - camera.x);
    const float y = static_cast<float>(position.y - camera.y);
    return {renderer.Width() * 0.5f + (x - y) * 32 * zoom,
            renderer.Height() * 0.49f + ((x + y) * 16 - height) * zoom};
}

bool SceneView::Visible(ActorPosition position, float margin) const
{
    const Point p = Project(position);
    return p.x >= -margin * zoom && p.x <= renderer.Width() + margin * zoom &&
           p.y >= -margin * zoom && p.y <= renderer.Height() + margin * zoom;
}

void SceneView::Ring(ActorPosition position, float radius, Color color, float thickness) const
{
    constexpr float pi = 3.14159265f;
    for (int i = 0; i < 64; ++i)
    {
        const float a = i * pi / 32;
        const float b = (i + 1) * pi / 32;
        const Point p =
            Project({position.x + std::cos(a) * radius, position.y + std::sin(a) * radius}, 1);
        const Point q =
            Project({position.x + std::cos(b) * radius, position.y + std::sin(b) * radius}, 1);
        renderer.Line(p, q, color, thickness);
    }
}

void SceneView::Bar(float x, float y, float width, float ratio, Color color) const
{
    renderer.Rect(x, y, width, 6, {0.055f, 0.065f, 0.07f, 0.95f});
    renderer.Rect(x, y, width * std::clamp(ratio, 0.0f, 1.0f), 6, color);
}
