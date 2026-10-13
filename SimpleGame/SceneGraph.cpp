#include "stdafx.h"
#include "FrameProfiler.h"
#include "SceneGraph.h"
#include "SceneView.h"
#include <algorithm>

namespace
{
    struct Traversal
    {
        explicit Traversal(unsigned& depth)
            : depth(depth)
        {
            ++depth;
        }

        ~Traversal()
        {
            --depth;
        }

        unsigned& depth;
    };
} // namespace

const Actor* SceneGraph::Lookup(ActorId id) const
{
    const auto found = m_Actors.find(id);
    return found == m_Actors.end() ? nullptr : found->second.get();
}

const Actor* SceneGraph::Find(ActorId id) const
{
    const Actor* actor = Lookup(id);
    return actor && actor->IsAlive() ? actor : nullptr;
}

Actor* SceneGraph::Find(ActorId id)
{
    return const_cast<Actor*>(static_cast<const SceneGraph&>(*this).Find(id));
}

std::vector<ActorId> SceneGraph::Children(ActorId parent) const
{
    std::vector<ActorId> result;
    for (const auto& entry : m_Actors)
    {
        if (entry.second->Parent() == parent && entry.second->IsAlive())
        {
            result.push_back(entry.first);
        }
    }
    return result;
}

bool SceneGraph::Reparent(ActorId child, ActorId parent, bool preserveWorld)
{
    Actor* actor = Find(child);
    if (!actor || (parent != 0 && !Find(parent)))
    {
        return false;
    }
    for (const Actor* ancestor = Find(parent); ancestor; ancestor = Find(ancestor->Parent()))
    {
        if (ancestor->Id() == child)
        {
            return false;
        }
    }
    const ActorPosition position = actor->WorldPosition();
    const float scale = actor->WorldScale();
    actor->m_Parent = parent;
    if (preserveWorld)
    {
        actor->SetWorldPosition(position);
        actor->SetLocalScale(scale / (parent ? Find(parent)->WorldScale() : 1.0f));
    }
    return true;
}

void SceneGraph::Update(ActorPhase phase, float dt)
{
    FrameProfiler::Scope timer(FrameProfiler::Cpu::SceneUpdate);
    Traversal guard(m_TraversalDepth);

    struct Entry
    {
        ActorId id;
        std::size_t depth;
    };

    std::vector<Entry> snapshot;
    for (const auto& entry : m_Actors)
    {
        if (entry.second->phase == phase && entry.second->IsActive())
        {
            std::size_t depth = 0;
            for (const Actor* parent = Lookup(entry.second->Parent()); parent;
                 parent = Lookup(parent->Parent()))
            {
                ++depth;
            }
            snapshot.push_back({entry.first, depth});
        }
    }
    std::stable_sort(snapshot.begin(),
                     snapshot.end(),
                     [](const Entry& a, const Entry& b)
                     {
                         return a.depth < b.depth;
                     });
    for (const Entry& entry : snapshot)
    {
        Actor* actor = Find(entry.id);
        if (actor && actor->IsActive() && actor->phase == phase)
        {
            actor->Update(dt);
        }
    }
}

void SceneGraph::Draw(const SceneView& view, ActorLayer first, ActorLayer last) const
{
    FrameProfiler::Scope timer(FrameProfiler::Cpu::SceneDraw);
    FrameProfiler::Add(FrameProfiler::Counter::SceneVisited, m_Actors.size());
    Traversal guard(m_TraversalDepth);

    struct Entry
    {
        const Actor* actor;
        ActorPosition position;
    };

    std::vector<Entry> ordered;
    {
        FrameProfiler::Scope gatherTimer(FrameProfiler::Cpu::GatherSort);
        for (const auto& entry : m_Actors)
        {
            const Actor* actor = entry.second.get();
            if (actor->IsVisible() && actor->layer >= first && actor->layer <= last)
            {
                const ActorPosition position = actor->WorldPosition();
                if ((actor->layer == ActorLayer::Ground || actor->layer == ActorLayer::World) &&
                    !view.Visible(position, actor->visibilityMargin * actor->WorldScale()))
                {
                    FrameProfiler::Add(FrameProfiler::Counter::SceneCulled);
                    continue;
                }
                ordered.push_back({actor, position});
            }
        }
        std::stable_sort(
            ordered.begin(),
            ordered.end(),
            [](const Entry& a, const Entry& b)
            {
                if (a.actor->layer != b.actor->layer)
                {
                    return a.actor->layer < b.actor->layer;
                }
                if (a.actor->layer == ActorLayer::Ground || a.actor->layer == ActorLayer::World)
                {
                    const double depthA = a.position.x + a.position.y;
                    const double depthB = b.position.x + b.position.y;
                    if (depthA != depthB)
                    {
                        return depthA < depthB;
                    }
                    if (a.actor->layer == ActorLayer::Ground && a.position.x != b.position.x)
                    {
                        return a.position.x < b.position.x;
                    }
                }
                if (a.actor->sortOrder != b.actor->sortOrder)
                {
                    return a.actor->sortOrder < b.actor->sortOrder;
                }
                return a.actor->Id() < b.actor->Id();
            });
    }
    for (const Entry& entry : ordered)
    {
        if (entry.actor->IsVisible())
        {
            FrameProfiler::Add(FrameProfiler::Counter::SceneDrawn);
            entry.actor->Draw(view);
        }
    }
}

void SceneGraph::CollectGarbage()
{
    if (m_TraversalDepth != 0)
    {
        return;
    }
    // Determine the whole subtree before erasing parents, so descendants cannot become orphans.
    std::vector<ActorId> dead;
    for (const auto& entry : m_Actors)
    {
        if (!entry.second->IsAlive())
        {
            dead.push_back(entry.first);
        }
    }
    for (ActorId id : dead)
    {
        m_Actors.erase(id);
    }
}

void SceneGraph::Clear()
{
    for (auto& entry : m_Actors)
    {
        entry.second->Destroy();
    }
    CollectGarbage();
}
