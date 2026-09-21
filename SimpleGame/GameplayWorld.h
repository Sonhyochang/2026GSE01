#pragma once
#include "SceneGraph.h"
#include "NavigationMap.h"
#include "PlayerProgression.h"

class PlayerActor;
class EnemyActor;

// Actors depend on level services, never on LevelOne or its progression state machine.
class GameplayWorld
{
public:
    virtual ~GameplayWorld() = default;
    virtual SceneGraph& Scene() = 0;
    virtual const SceneGraph& Scene() const = 0;
    virtual NavigationMap& Navigation() = 0;
    virtual PlayerActor& Player() = 0;
    virtual const PlayerActor& Player() const = 0;
    virtual ActorId DynamicRoot() const = 0;
    virtual bool CombatActive() const = 0;
    virtual bool HasFailed() const = 0;
    virtual void Fail() = 0;
    virtual void EnemyDefeated(EnemyActor& enemy) = 0;
    virtual void Message(const std::string& text) = 0;
    virtual void AddText(ActorPosition position, const std::string& text, Color color) = 0;
};
