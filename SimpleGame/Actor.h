#pragma once
#include <cstdint>
#include <string>

class SceneGraph;
struct SceneView;
using ActorId = std::uint64_t;

struct ActorPosition
{
    double x = 0;
    double y = 0;
};

float ActorDistance(ActorPosition a, ActorPosition b);

enum class ActorLayer
{
    Ground,
    GroundEffect,
    World,
    Projectile,
    Atmosphere,
    Overlay,
    Hud
};

enum class ActorPhase
{
    None,
    Player,
    Enemy,
    Hazard,
    Weapon,
    Projectile,
    Pickup,
    Effect
};

// SceneGraph owns actors. Positions are local to the parent; gameplay uses world positions.
class Actor
{
public:
    explicit Actor(std::string name = "Actor");
    virtual ~Actor() = default;
    Actor(const Actor&) = delete;
    Actor& operator=(const Actor&) = delete;
    virtual void Update(float dt);
    virtual void Draw(const SceneView& view) const;
    ActorId Id() const;
    ActorId Parent() const;
    const std::string& Name() const;
    ActorPosition LocalPosition() const;
    void SetLocalPosition(ActorPosition position);
    ActorPosition WorldPosition() const;
    void SetWorldPosition(ActorPosition position);
    float WorldScale() const;
    void SetLocalScale(float scale);
    bool IsAlive() const;
    bool IsActive() const;
    bool IsVisible() const;
    void SetActive(bool active);
    void SetVisible(bool visible);
    void Destroy();
    ActorLayer layer = ActorLayer::World;
    ActorPhase phase = ActorPhase::None;
    int sortOrder = 0;
    // Unzoomed screen-space extent, including roofs above an actor's ground position.
    float visibilityMargin = 180;

private:
    friend class SceneGraph;
    SceneGraph* m_Graph = nullptr;
    ActorId m_Id = 0;
    ActorId m_Parent = 0;
    std::string m_Name;
    ActorPosition m_Position;
    float m_Scale = 1;
    bool m_Active = true;
    bool m_Visible = true;
    bool m_Destroyed = false;
};
