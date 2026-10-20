#include "stdafx.h"
#include "GltfModelActor.h"
#include "SceneView.h"

GltfModelActor::GltfModelActor(Renderer& renderer,
                               std::string name,
                               std::string assetId,
                               ActorPosition position)
    : Actor(std::move(name)),
      m_Renderer(renderer),
      m_AssetId(std::move(assetId))
{
    SetLocalPosition(position);
    layer = ActorLayer::World;
    phase = ActorPhase::Enemy;
    visibilityMargin = 400;
    m_Asset = m_Renderer.Assets().Get(m_AssetId);
    m_Animator.Bind(m_Asset);
}

bool GltfModelActor::Play(const std::string& clip, bool loop, float speed)
{
    m_Clip = clip;
    m_Loop = loop;
    m_Speed = speed;
    return m_Animator.Play(clip, loop, speed);
}

void GltfModelActor::Update(float dt)
{
    const auto asset = m_Renderer.Assets().Get(m_AssetId);
    if (asset != m_Asset)
    {
        m_Asset = asset;
        m_Animator.Bind(asset);
        if (!m_Clip.empty())
        {
            m_Animator.Play(m_Clip, m_Loop, m_Speed);
        }
    }
    m_Animator.Update(dt);
}

void GltfModelActor::Draw(const SceneView& view) const
{
    const auto projection =
        view.ModelAt(WorldPosition(), elevation, modelScale * WorldScale(), yaw);
    const auto asset = m_Renderer.Assets().Get(m_AssetId);
    m_Renderer.Model(
        m_AssetId, projection, style, "", 0, asset == m_Asset ? &m_Animator.Pose() : nullptr);
}
