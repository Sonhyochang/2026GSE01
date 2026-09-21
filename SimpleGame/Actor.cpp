#include "stdafx.h"
#include "Actor.h"
#include "SceneGraph.h"
#include <cmath>
#include <utility>

float ActorDistance(ActorPosition a, ActorPosition b)
{
    return static_cast<float>(std::hypot(a.x - b.x, a.y - b.y));
}

Actor::Actor(std::string name)
    : m_Name(std::move(name))
{
}

void Actor::Update(float)
{
}

void Actor::Draw(const SceneView&) const
{
}

ActorId Actor::Id() const
{
    return m_Id;
}

ActorId Actor::Parent() const
{
    return m_Parent;
}

const std::string& Actor::Name() const
{
    return m_Name;
}

ActorPosition Actor::LocalPosition() const
{
    return m_Position;
}

void Actor::SetLocalPosition(ActorPosition position)
{
    m_Position = position;
}

ActorPosition Actor::WorldPosition() const
{
    const Actor* parent = m_Graph ? m_Graph->Lookup(m_Parent) : nullptr;
    if (!parent)
    {
        return m_Position;
    }
    const ActorPosition origin = parent->WorldPosition();
    const float scale = parent->WorldScale();
    return {origin.x + m_Position.x * scale, origin.y + m_Position.y * scale};
}

void Actor::SetWorldPosition(ActorPosition position)
{
    const Actor* parent = m_Graph ? m_Graph->Lookup(m_Parent) : nullptr;
    if (!parent)
    {
        m_Position = position;
        return;
    }
    const ActorPosition origin = parent->WorldPosition();
    const float scale = parent->WorldScale();
    m_Position = {(position.x - origin.x) / scale, (position.y - origin.y) / scale};
}

float Actor::WorldScale() const
{
    const Actor* parent = m_Graph ? m_Graph->Lookup(m_Parent) : nullptr;
    return m_Scale * (parent ? parent->WorldScale() : 1.0f);
}

void Actor::SetLocalScale(float scale)
{
    if (std::isfinite(scale) && scale > 0)
    {
        m_Scale = scale;
    }
}

bool Actor::IsAlive() const
{
    const Actor* parent = m_Graph ? m_Graph->Lookup(m_Parent) : nullptr;
    return !m_Destroyed && (!parent || parent->IsAlive());
}

bool Actor::IsActive() const
{
    const Actor* parent = m_Graph ? m_Graph->Lookup(m_Parent) : nullptr;
    return !m_Destroyed && m_Active && (!parent || parent->IsActive());
}

bool Actor::IsVisible() const
{
    const Actor* parent = m_Graph ? m_Graph->Lookup(m_Parent) : nullptr;
    return !m_Destroyed && m_Active && m_Visible && (!parent || parent->IsVisible());
}

void Actor::SetActive(bool active)
{
    m_Active = active;
}

void Actor::SetVisible(bool visible)
{
    m_Visible = visible;
}

void Actor::Destroy()
{
    m_Destroyed = true;
}
