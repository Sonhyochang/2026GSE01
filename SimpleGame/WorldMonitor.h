#pragma once
#include <memory>
#include <string>

// HTTP/SSE workers only see immutable JSON snapshots, never live game actors or OpenGL.
class WorldMonitor
{
public:
    WorldMonitor();
    ~WorldMonitor();
    WorldMonitor(const WorldMonitor&) = delete;
    WorldMonitor& operator=(const WorldMonitor&) = delete;
    bool Start(const std::wstring& assetDirectory);
    void Stop();
    bool Running() const;
    void Publish(std::string json);

private:
    struct Impl;
    std::unique_ptr<Impl> m_Impl;
};
