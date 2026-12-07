#pragma once
#include "Actor.h"
#include "ModelMath.h"

struct GltfPose;
class GltfAsset;
struct SceneView;
class Renderer;
struct Point;

namespace FireArrow
{
    constexpr float Cooldown = 5.0f;
    constexpr float DamageMultiplier = 5.0f;
    constexpr float ExtraRange = 4.0f;

    void Draw(const SceneView& view, Point tail, Point tip, float travel);
    void DrawStatus(Renderer& renderer, float x, float y, float remaining);
} // namespace FireArrow

struct BowMotion
{
    static constexpr float ModelScale = 0.5f;
    static constexpr float GripY = 1.65f;
    static constexpr float HandHeight = GripY * ModelScale * 32;
    ActorId target = 0;
    float elapsed = 0, drawTime = 0, recovery = 0;
    float yaw = 0, reach = 0.42f;
    bool released = false;

    bool Update(float dt,
                ActorId candidate,
                ActorPosition from,
                ActorPosition aim,
                float facing,
                float cooldown,
                float readyIn);
    float Lift() const;
    float Tension() const;

    bool Active() const
    {
        return target || released;
    }

    void Release(ActorPosition from, ActorPosition aim, float facing);
    ActorPosition Direction() const;
    ActorPosition Muzzle(ActorPosition from) const;
    static float DrawTime(float cooldown);

private:
    void Aim(ActorPosition from, ActorPosition aim);
};

struct BowHands
{
    ModelMath::Vec4 grip{}, stringHand{};
    bool posed = false;
};

struct AnimalStrike
{
    static constexpr float Contact = 0.20f;
    static constexpr float Duration = 0.46f;
    float time = 0;
    ActorId target = 0;
    bool Advance(float dt);
    ActorPosition FallbackPosition(ActorPosition feet, float yaw) const;
};

void PoseArcher(const GltfAsset& asset, GltfPose& pose, const BowMotion& bow, BowHands& hands);
void PoseAnimalStrike(const GltfAsset& asset, GltfPose& pose, float time);
void DrawHeldBow(const SceneView& view,
                 ActorPosition feet,
                 float height,
                 float scale,
                 float yaw,
                 const BowMotion& bow,
                 const BowHands& hands);
