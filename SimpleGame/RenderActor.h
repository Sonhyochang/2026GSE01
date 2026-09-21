#pragma once
#include "Actor.h"
#include <functional>
#include <utility>

// Adapts existing presentation code without rebuilding placement records every frame.
class RenderActor : public Actor
{
public:
    using DrawFunction = std::function<void(const Actor&, const SceneView&)>;
    using UpdateFunction = std::function<void(Actor&, float)>;

    RenderActor(std::string name,
                ActorPosition position,
                ActorLayer drawLayer,
                DrawFunction draw,
                UpdateFunction update = {})
        : Actor(std::move(name)),
          m_Draw(std::move(draw)),
          m_Update(std::move(update))
    {
        SetLocalPosition(position);
        layer = drawLayer;
    }

    void Update(float dt) override
    {
        if (m_Update)
        {
            m_Update(*this, dt);
        }
    }

    void Draw(const SceneView& view) const override
    {
        if (m_Draw)
        {
            m_Draw(*this, view);
        }
    }

private:
    DrawFunction m_Draw;
    UpdateFunction m_Update;
};
