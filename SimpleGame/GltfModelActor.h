#pragma once
#include "Actor.h"
#include "AssetLibrary.h"

class Renderer;

// Reusable SceneGraph actor for an exported building, creature or full rigged character.
class GltfModelActor : public Actor
{
public:
    GltfModelActor(Renderer& renderer,
                   std::string name,
                   std::string assetId,
                   ActorPosition position);
    bool Play(const std::string& clip, bool loop = true, float speed = 1);
    void Update(float dt) override;
    void Draw(const SceneView& view) const override;
    float elevation = 0;
    float modelScale = 0.5f;
    float yaw = 0;
    ModelStyle style;

private:
    Renderer& m_Renderer;
    std::string m_AssetId;
    std::string m_Clip;
    bool m_Loop = true;
    float m_Speed = 1;
    std::shared_ptr<const GltfAsset> m_Asset;
    ModelAnimator m_Animator;
};
