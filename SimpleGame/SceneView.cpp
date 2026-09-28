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
    const Point center = Project(position, 1);
    constexpr float rootTwo = 1.41421356237f;
    renderer.Ring(center.x,
                  center.y,
                  32 * rootTwo * radius * zoom,
                  16 * rootTwo * radius * zoom,
                  color,
                  thickness);
}

void SceneView::Bar(float x, float y, float width, float ratio, Color color) const
{
    renderer.Rect(x, y, width, 6, {0.055f, 0.065f, 0.07f, 0.95f});
    renderer.Rect(x, y, width * std::clamp(ratio, 0.0f, 1.0f), 6, color);
}
