#pragma once
#include "Actor.h"
#include <map>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

// Hierarchy edges are actor IDs. Only this registry owns actor lifetimes.
class SceneGraph
{
public:
    SceneGraph() = default;
    SceneGraph(const SceneGraph&) = delete;
    SceneGraph& operator=(const SceneGraph&) = delete;

    template <class T, class... Args> T& Spawn(ActorId parent, Args&&... args)
    {
        static_assert(std::is_base_of_v<Actor, T>);
        if (parent != 0 && !Find(parent))
        {
            throw std::invalid_argument("Cannot spawn under a missing or destroyed actor");
        }
        auto actor = std::make_unique<T>(std::forward<Args>(args)...);
        actor->m_Id = m_NextId++;
        actor->m_Parent = parent;
        actor->m_Graph = this;
        T& result = *actor;
        m_Actors.emplace(actor->m_Id, std::move(actor));
        return result;
    }

    Actor* Find(ActorId id);
    const Actor* Find(ActorId id) const;
    std::vector<ActorId> Children(ActorId parent) const;
    bool Reparent(ActorId child, ActorId parent, bool preserveWorld = true);
    void Update(ActorPhase phase, float dt);
    void Draw(const SceneView& view, ActorLayer first, ActorLayer last) const;
    void CollectGarbage();
    void Clear();

    template <class T> std::vector<T*> Actors()
    {
        std::vector<T*> result;
        for (auto& entry : m_Actors)
        {
            if (entry.second->IsActive())
            {
                if (auto actor = dynamic_cast<T*>(entry.second.get()))
                {
                    result.push_back(actor);
                }
            }
        }
        return result;
    }

    template <class T> std::vector<const T*> Actors() const
    {
        std::vector<const T*> result;
        for (const auto& entry : m_Actors)
        {
            if (entry.second->IsActive())
            {
                if (auto actor = dynamic_cast<const T*>(entry.second.get()))
                {
                    result.push_back(actor);
                }
            }
        }
        return result;
    }

private:
    friend class Actor;
    const Actor* Lookup(ActorId id) const;
    std::map<ActorId, std::unique_ptr<Actor>> m_Actors;
    ActorId m_NextId = 1;
    mutable unsigned m_TraversalDepth = 0;
};
