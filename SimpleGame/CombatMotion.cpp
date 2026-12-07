#include "stdafx.h"
#include "CombatMotion.h"
#include "GltfAsset.h"
#include "SceneView.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace
{
    using namespace ModelMath;

    float Unit(float x)
    {
        return std::clamp(x, 0.0f, 1.0f);
    }

    Vec4 Position(const Mat4& m)
    {
        return {m[12], m[13], m[14], 0};
    }

    Vec4 Difference(Vec4 a, Vec4 b)
    {
        return {a[0] - b[0], a[1] - b[1], a[2] - b[2], 0};
    }

    float Dot(Vec4 a, Vec4 b)
    {
        return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
    }

    Vec4 Offset(Vec4 p, Vec4 dir, float d)
    {
        return {p[0] + dir[0] * d, p[1] + dir[1] * d, p[2] + dir[2] * d, 0};
    }

    Vec4 Cross(Vec4 a, Vec4 b)
    {
        return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0], 0};
    }

    void Rotate(Mat4& matrix, Vec4 quaternion)
    {
        const auto pivot = Position(matrix);
        matrix = Multiply(Compose({}, quaternion, {1, 1, 1, 0}), matrix);
        std::copy_n(pivot.begin(), 3, matrix.begin() + 12);
    }

    void PointBone(Mat4& bone, Vec4 oldDirection, Vec4 newDirection)
    {
        const auto a = Normalize(oldDirection), b = Normalize(newDirection);
        auto q = Cross(a, b);
        q[3] = 1 + Dot(a, b);
        if (q[3] < 0.00001f)
        {
            q = Cross(a, std::abs(a[1]) < 0.9f ? Vec4{0, 1, 0, 0} : Vec4{1, 0, 0, 0});
        }
        Rotate(bone, q);
    }

    void Turn(Mat4& bone, Vec4 axis, float radians)
    {
        auto q = Offset({}, axis, std::sin(radians * 0.5f));
        q[3] = std::cos(radians * 0.5f);
        Rotate(bone, q);
    }

    // Two-link IK in model space. Bone lengths and the sampled locomotion pose are preserved.
    void PlaceHand(
        GltfPose& pose, int upper, int lower, int hand, Vec4 destination, float lift, float side)
    {
        auto& joints = pose.global;
        const auto shoulder = Position(joints[upper]);
        const auto elbow = Position(joints[lower]);
        const auto wrist = Position(joints[hand]);
        const auto upperDir = Difference(elbow, shoulder), lowerDir = Difference(wrist, elbow);
        const float a = std::sqrt(Dot(upperDir, upperDir)), b = std::sqrt(Dot(lowerDir, lowerDir));
        if (a < .001f || b < .001f)
        {
            return;
        }
        auto ray = Difference(Offset(wrist, Difference(destination, wrist), lift), shoulder);
        const float distance =
            std::clamp(std::sqrt(Dot(ray, ray)), std::abs(a - b) + .0001f, a + b - .0001f);
        ray = Normalize(ray);
        const float along = (a * a - b * b + distance * distance) / (2 * distance);
        const Vec4 pole{side, -.35f, -.15f, 0};
        const auto aimedBend = Normalize(Offset(pole, ray, -Dot(pole, ray)));
        const auto restingBend = Normalize(Offset(upperDir, ray, -Dot(upperDir, ray)));
        const auto bend = Normalize(Offset(restingBend, Difference(aimedBend, restingBend), lift));
        const auto goalElbow = Offset(
            Offset(shoulder, ray, along), bend, std::sqrt(std::max(0.0f, a * a - along * along)));
        PointBone(joints[upper], upperDir, Difference(goalElbow, shoulder));
        joints[lower] = Multiply(joints[upper], pose.local[lower]);
        joints[hand] = Multiply(joints[lower], pose.local[hand]);
        const auto pivot = Position(joints[lower]);
        PointBone(joints[lower],
                  Difference(Position(joints[hand]), pivot),
                  Difference(Offset(shoulder, ray, distance), pivot));
        joints[hand] = Multiply(joints[lower], pose.local[hand]);
    }
} // namespace

float BowMotion::DrawTime(float cooldown)
{
    return std::min(.28f, cooldown * .55f);
}

float BowMotion::Lift() const
{
    if (!Active())
    {
        return 0;
    }
    return released ? Unit(1 - (elapsed - drawTime) / recovery) : Unit(elapsed / (drawTime * .45f));
}

float BowMotion::Tension() const
{
    if (!Active())
    {
        return 0;
    }
    return released ? Unit(1 - (elapsed - drawTime) / .035f) : Unit(elapsed / drawTime);
}

ActorPosition BowMotion::Direction() const
{
    return {std::sin(yaw), std::cos(yaw)};
}

ActorPosition BowMotion::Muzzle(ActorPosition from) const
{
    const auto d = Direction();
    return {from.x + d.x * reach, from.y + d.y * reach};
}

void BowMotion::Aim(ActorPosition from, ActorPosition aim)
{
    const float distance = ActorDistance(from, aim);
    if (distance > .0001f)
    {
        yaw = std::atan2(float(aim.x - from.x), float(aim.y - from.y));
    }
    reach = std::min(.42f, distance * .65f);
}

void BowMotion::Release(ActorPosition from, ActorPosition aim, float facing)
{
    *this = {};
    yaw = facing;
    Aim(from, aim);
    recovery = .16f;
    released = true;
}

bool BowMotion::Update(float dt,
                       ActorId candidate,
                       ActorPosition from,
                       ActorPosition aim,
                       float facing,
                       float cooldown,
                       float readyIn)
{
    if (released)
    {
        elapsed += dt;
        if (elapsed < drawTime + recovery)
        {
            return false;
        }
        *this = {};
    }
    if (!candidate || (target && target != candidate))
    {
        *this = {};
    }
    if (!candidate || (!target && readyIn > DrawTime(cooldown)))
    {
        return false;
    }
    if (!target)
    {
        target = candidate;
        drawTime = DrawTime(cooldown);
        recovery = std::min(.16f, cooldown * .3f);
        yaw = facing;
    }
    Aim(from, aim);
    elapsed = std::min(drawTime, elapsed + dt);
    released = elapsed >= drawTime && readyIn <= 0;
    return released;
}

bool AnimalStrike::Advance(float dt)
{
    const float before = time;
    time += dt;
    if (time >= Duration)
    {
        target = 0;
    }
    return before < Contact && time >= Contact;
}

ActorPosition AnimalStrike::FallbackPosition(ActorPosition feet, float yaw) const
{
    if (!target)
    {
        return feet;
    }
    const float gather = Unit(time / .14f);
    const float hit = Unit((time - .14f) / (Contact - .14f));
    const float recover = 1 - Unit((time - Contact) / (Duration - Contact));
    const float forward = (-.09f * gather + .36f * hit) * recover;
    return {feet.x + std::sin(yaw) * forward, feet.y + std::cos(yaw) * forward};
}

void PoseArcher(const GltfAsset& asset, GltfPose& pose, const BowMotion& bow, BowHands& hands)
{
    int upper[2]{-1, -1}, lower[2]{-1, -1}, hand[2]{-1, -1};
    const float lift = bow.Lift();
    for (int i : asset.hierarchy)
    {
        const auto& node = asset.nodes[i];
        if (lift > 0)
        {
            if (node.parent >= 0)
            {
                pose.global[i] = Multiply(pose.global[node.parent], pose.local[i]);
            }
            if (node.name == "spine")
            {
                Turn(pose.global[i], {0, 1, 0, 0}, -.98f * lift);
            }
            if (node.name == "neck")
            {
                Turn(pose.global[i], {0, 1, 0, 0}, .98f * lift);
            }
        }
        if (node.name == "upper_arm.L")
        {
            upper[0] = i;
        }
        else if (node.name == "upper_arm.R")
        {
            upper[1] = i;
        }
        else if (node.name == "forearm.L")
        {
            lower[0] = i;
        }
        else if (node.name == "forearm.R")
        {
            lower[1] = i;
        }
        else if (node.name == "hand.L")
        {
            hand[0] = i;
        }
        else if (node.name == "hand.R")
        {
            hand[1] = i;
        }
    }
    for (int side = 0; side < 2; ++side)
    {
        if (upper[side] < 0 || lower[side] < 0 || hand[side] < 0)
        {
            return;
        }
    }
    if (lift > 0)
    {
        const float front = bow.reach / BowMotion::ModelScale;
        PlaceHand(pose, upper[0], lower[0], hand[0], {0, BowMotion::GripY, front, 0}, lift, 1);
        const float pull = bow.released ? 1 : bow.Tension();
        PlaceHand(pose,
                  upper[1],
                  lower[1],
                  hand[1],
                  {-.10f, BowMotion::GripY, front - .18f - .62f * pull, 0},
                  lift,
                  -1);
    }
    hands.grip = Position(pose.global[hand[0]]);
    hands.stringHand = Position(pose.global[hand[1]]);
    hands.posed = true;
}

void PoseAnimalStrike(const GltfAsset& asset, GltfPose& pose, float time)
{
    const float gather = Unit(time / .14f);
    const float strike = Unit((time - .14f) / (AnimalStrike::Contact - .14f));
    const float settle =
        1 - Unit((time - AnimalStrike::Contact) / (AnimalStrike::Duration - AnimalStrike::Contact));
    const float pitch = (-.34f * gather + .86f * strike) * settle;
    for (int i : asset.hierarchy)
    {
        auto& matrix = pose.global[i];
        const auto& node = asset.nodes[i];
        if (node.parent >= 0)
        {
            matrix = Multiply(pose.global[node.parent], pose.local[i]);
        }
        if (node.name == "spine" || node.name == "neck")
        {
            Turn(matrix, {1, 0, 0, 0}, pitch * .64f);
        }
        else if (node.name == "jaw")
        {
            Turn(matrix, {1, 0, 0, 0}, .60f * gather * (1 - strike));
        }
        else if (node.name == "upper_FL" || node.name == "upper_FR")
        {
            Turn(matrix, {1, 0, 0, 0}, -.65f * strike * settle);
        }
    }
}

void DrawHeldBow(const SceneView& view,
                 ActorPosition feet,
                 float height,
                 float scale,
                 float yaw,
                 const BowMotion& bow,
                 const BowHands& hands)
{
    const auto project = [&](Vec4 v)
    {
        const double x = (std::cos(yaw) * v[0] + std::sin(yaw) * v[2]) * scale;
        const double y = (-std::sin(yaw) * v[0] + std::cos(yaw) * v[2]) * scale;
        return view.Project({feet.x + x, feet.y + y}, height + 32 * scale * v[1]);
    };
    const Vec4 grip =
        hands.posed ? hands.grip : Vec4{0, BowMotion::GripY, bow.reach / BowMotion::ModelScale, 0};
    auto top = grip, bottom = grip, nock = grip;
    top[0] += .16f;
    bottom[0] -= .16f;
    top[1] += .76f;
    bottom[1] -= .76f;
    top[2] -= .18f;
    bottom[2] -= .18f;
    nock[2] -= .18f;
    if (bow.Active())
    {
        if (hands.posed && !bow.released)
        {
            nock = Offset(nock, Difference(hands.stringHand, nock), bow.Lift());
        }
        else
        {
            nock[2] -= .62f * bow.Tension();
        }
    }
    auto& r = view.renderer;
    const Color wood{.70f, .46f, .22f, 1}, string{.85f, .82f, .73f, 1};
    if (!hands.posed && bow.Active())
    {
        r.Line(project({.38f, 1.60f, 0, 0}), project(grip), wood, 3 * view.zoom);
        r.Line(project({-.38f, 1.60f, 0, 0}), project(nock), wood, 3 * view.zoom);
    }
    r.Line(project(top), project(grip), wood, 2 * view.zoom);
    r.Line(project(grip), project(bottom), wood, 2 * view.zoom);
    r.Line(project(top), project(nock), string, view.zoom);
    r.Line(project(nock), project(bottom), string, view.zoom);
    if (bow.target && !bow.released)
    {
        auto tip = nock;
        tip[2] += .96f;
        r.Line(project(nock), project(tip), wood, 2 * view.zoom);
    }
}

void FireArrow::Draw(const SceneView& view, Point tail, Point tip, float travel)
{
    auto& renderer = view.renderer;
    const float scale = view.zoom;
    const float length = std::max(0.001f, std::hypot(tip.x - tail.x, tip.y - tail.y));
    const float dx = (tip.x - tail.x) / length, dy = (tip.y - tail.y) / length;
    const Color ember{1.0f, .24f, .045f, .8f, 3.6f};
    const Color flame{1.0f, .54f, .12f, .94f, 4.4f};
    const Color core{1.0f, .90f, .51f, 1, 5.0f};
    renderer.Line(tail, tip, ember, 6 * scale);
    renderer.Line(tail, tip, core, 2 * scale);
    for (int i = 0; i < 3; ++i)
    {
        const float along = .18f + i * .26f;
        const float sway = (2.2f + std::sin(travel * 12 + i * 4) * 1.3f) * scale;
        const Point base{tip.x - dx * length * along, tip.y - dy * length * along};
        renderer.Triangle(
            {base.x - dy * sway, base.y + dx * sway},
            {base.x + dy * sway, base.y - dx * sway},
            {base.x - dx * 10 * scale - dy * sway, base.y - dy * 10 * scale + dx * sway},
            flame);
    }
    renderer.Ellipse(tip.x, tip.y, 3.5f * scale, 3.5f * scale, core);
    renderer.Triangle({tip.x + dx * 4 * scale, tip.y + dy * 4 * scale},
                      {tip.x - (dx + dy) * 4 * scale, tip.y + (dx - dy) * 4 * scale},
                      {tip.x - (dx - dy) * 4 * scale, tip.y - (dx + dy) * 4 * scale},
                      core);
}

void FireArrow::DrawStatus(Renderer& renderer, float x, float y, float remaining)
{
    std::ostringstream status;
    status << "4 불화살 ";
    if (remaining > 0)
    {
        status << std::fixed << std::setprecision(1) << std::ceil(remaining * 10) / 10 << "초";
    }
    else
    {
        status << "준비";
    }
    renderer.Text(
        x, y, status.str(), remaining > 0 ? Color{.61f, .65f, .60f, 1} : Color{1.0f, .66f, .3f, 1});
}
