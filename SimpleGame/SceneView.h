#pragma once
#include "Renderer.h"
#include "Actor.h"

struct SceneView
{
    Renderer& renderer;
    ActorPosition camera;
    float zoom = 1;
    float time = 0;
    bool grid = false;

    Point Project(ActorPosition position, float height = 0) const;
    bool Visible(ActorPosition position, float margin = 160) const;
    void Ring(ActorPosition position, float radius, Color color, float thickness = 1) const;
    void Bar(float x, float y, float width, float ratio, Color color) const;
};
