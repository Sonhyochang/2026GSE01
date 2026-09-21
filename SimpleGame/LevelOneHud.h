#pragma once
#include "Actor.h"
class LevelOne;

class LevelOneHud : public Actor
{
public:
    explicit LevelOneHud(const LevelOne& level);
    void Draw(const SceneView& view) const override;

private:
    const LevelOne& m_Level;
};
