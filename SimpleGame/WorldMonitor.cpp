#include "stdafx.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include "WorldMonitor.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cctype>
#include <cstdint>
#include <condition_variable>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mutex>
#include <sstream>
#include <system_error>
#include <thread>
#include <vector>
#pragma comment(lib, "Ws2_32.lib")

namespace
{
    bool Send(SOCKET socket, const std::string& text)
    {
        std::size_t offset = 0;
        while (offset < text.size())
        {
            const int sent =
                send(socket,
                     text.data() + offset,
                     static_cast<int>(std::min<std::size_t>(65536, text.size() - offset)),
                     0);
            if (sent <= 0)
            {
                return false;
            }
            offset += sent;
        }
        return true;
    }

    void Reply(SOCKET socket,
               const char* status,
               const char* type,
               const std::string& body,
               bool fileOrigin)
    {
        const std::string headers = std::string("HTTP/1.1 ") + status +
                                    "\r\nContent-Type: " + type +
                                    "\r\nCache-Control: no-store\r\nX-Content-Type-Options: "
                                    "nosniff\r\nConnection: close\r\n" +
                                    (fileOrigin ? "Access-Control-Allow-Origin: null\r\n" : "") +
                                    "Content-Length: " + std::to_string(body.size()) + "\r\n\r\n";
        if (Send(socket, headers))
        {
            Send(socket, body);
        }
    }

    std::string ReadAsset(const std::filesystem::path& path)
    {
        std::ifstream file(path, std::ios::binary | std::ios::ate);
        if (!file)
        {
            return {};
        }
        const std::streamoff bytes = file.tellg();
        if (bytes < 0 || bytes > 2 * 1024 * 1024)
        {
            return {};
        }
        const auto size = static_cast<std::size_t>(bytes);
        std::string data(size, '\0');
        file.seekg(0);
        file.read(data.data(), static_cast<std::streamsize>(size));
        return file ? data : std::string{};
    }
} // namespace

struct WorldMonitor::Impl
{
    struct Client
    {
        SOCKET socket = INVALID_SOCKET;
        std::atomic<bool> done{false};
        std::mutex socketMutex;
        std::thread worker;
    };

    std::atomic<bool> running{false};
    SOCKET listener = INVALID_SOCKET;
    bool winsock = false;
    unsigned short port = 8765;
    std::thread acceptor;
    std::vector<std::unique_ptr<Client>> clients;
    std::mutex mutex;
    std::condition_variable changed;
    std::shared_ptr<const std::string> snapshot;
    std::string page, script, style;
    std::uint64_t revision = 0;

    void Handle(Client& client)
    {
        const SOCKET socket = client.socket;
        const DWORD timeout = 2000;
        setsockopt(socket,
                   SOL_SOCKET,
                   SO_RCVTIMEO,
                   reinterpret_cast<const char*>(&timeout),
                   sizeof(timeout));
        setsockopt(socket,
                   SOL_SOCKET,
                   SO_SNDTIMEO,
                   reinterpret_cast<const char*>(&timeout),
                   sizeof(timeout));
        std::string request;
        char buffer[2048];
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);
        while (running && request.find("\r\n\r\n") == std::string::npos && request.size() < 8192 &&
               std::chrono::steady_clock::now() < deadline)
        {
            const int received = recv(socket, buffer, sizeof(buffer), 0);
            if (received <= 0)
            {
                return;
            }
            request.append(buffer, received);
        }
        if (!running || request.find("\r\n\r\n") == std::string::npos)
        {
            Reply(socket,
                  "431 Request Header Fields Too Large",
                  "text/plain; charset=utf-8",
                  "Invalid request",
                  false);
            return;
        }
        std::istringstream lines(request);
        std::string method, path, version;
        lines >> method >> path >> version;
        if (method != "GET")
        {
            Reply(socket, "405 Method Not Allowed", "text/plain; charset=utf-8", "GET only", false);
            return;
        }
        std::string line, origin;
        std::getline(lines, line);
        while (std::getline(lines, line) && line != "\r")
        {
            const auto colon = line.find(':');
            if (colon == std::string::npos)
            {
                continue;
            }
            std::string name = line.substr(0, colon);
            std::transform(name.begin(),
                           name.end(),
                           name.begin(),
                           [](unsigned char c)
                           {
                               return char(std::tolower(c));
                           });
            if (name == "origin")
            {
                origin = line.substr(colon + 1);
                const auto first = origin.find_first_not_of(" \t");
                origin = first == std::string::npos ? "" : origin.substr(first);
                const auto end = origin.find_last_not_of(" \t\r");
                origin = end == std::string::npos ? "" : origin.substr(0, end + 1);
            }
        }
        const bool fileOrigin = origin == "null";
        if (!origin.empty() && !fileOrigin &&
            origin != "http://127.0.0.1:" + std::to_string(port) &&
            origin != "http://localhost:" + std::to_string(port))
        {
            Reply(socket,
                  "403 Forbidden",
                  "text/plain; charset=utf-8",
                  "Local dashboard only",
                  false);
            return;
        }
        path = path.substr(0, path.find('?'));
        if (path == "/api/events")
        {
            const std::string header =
                "HTTP/1.1 200 OK\r\nContent-Type: text/event-stream; charset=utf-8\r\n"
                "Cache-Control: no-store\r\nConnection: keep-alive\r\nX-Content-Type-Options: "
                "nosniff\r\n" +
                std::string(fileOrigin ? "Access-Control-Allow-Origin: null\r\n" : "") +
                "\r\nretry: 2000\n\n";
            if (!Send(socket, header))
            {
                return;
            }
            std::uint64_t last = 0;
            while (running)
            {
                std::shared_ptr<const std::string> data;
                std::uint64_t current = 0;
                {
                    std::unique_lock<std::mutex> lock(mutex);
                    changed.wait_for(lock,
                                     std::chrono::seconds(10),
                                     [&]
                                     {
                                         return !running || revision != last;
                                     });
                    if (!running)
                    {
                        break;
                    }
                    data = snapshot;
                    current = revision;
                }
                if (data && current != last)
                {
                    if (!Send(socket,
                              "id: " + std::to_string(current) + "\nevent: state\ndata: " + *data +
                                  "\n\n"))
                    {
                        break;
                    }
                    last = current;
                }
                else if (!Send(socket, ": heartbeat\n\n"))
                {
                    break;
                }
            }
        }
        else if (path == "/api/state")
        {
            std::shared_ptr<const std::string> data;
            {
                std::lock_guard<std::mutex> lock(mutex);
                data = snapshot;
            }
            Reply(socket,
                  data ? "200 OK" : "503 Service Unavailable",
                  "application/json; charset=utf-8",
                  data ? *data : "{\"type\":\"waiting\"}",
                  fileOrigin);
        }
        else if (path == "/" || path == "/index.html")
        {
            Reply(socket, "200 OK", "text/html; charset=utf-8", page, false);
        }
        else if (path == "/dashboard.js")
        {
            Reply(socket, "200 OK", "text/javascript; charset=utf-8", script, false);
        }
        else if (path == "/style.css")
        {
            Reply(socket, "200 OK", "text/css; charset=utf-8", style, false);
        }
        else
        {
            Reply(socket, "404 Not Found", "text/plain; charset=utf-8", "Not found", false);
        }
    }

    void Accept()
    {
        while (running)
        {
            clients.erase(std::remove_if(clients.begin(),
                                         clients.end(),
                                         [](auto& client)
                                         {
                                             if (!client->done)
                                             {
                                                 return false;
                                             }
                                             client->worker.join();
                                             return true;
                                         }),
                          clients.end());
            fd_set sockets;
            FD_ZERO(&sockets);
            FD_SET(listener, &sockets);
            timeval wait{0, 100000};
            const int ready = select(0, &sockets, nullptr, nullptr, &wait);
            if (ready < 0)
            {
                std::cerr << "[Monitor] Listener socket error: " << WSAGetLastError() << '\n';
                break;
            }
            if (!ready)
            {
                continue;
            }
            const SOCKET socket = accept(listener, nullptr, nullptr);
            if (socket == INVALID_SOCKET)
            {
                continue;
            }
            if (clients.size() >= 16)
            {
                closesocket(socket);
                continue;
            }
            Client* current = nullptr;
            try
            {
                auto client = std::make_unique<Client>();
                client->socket = socket;
                current = client.get();
                clients.push_back(std::move(client));
            }
            catch (...)
            {
                closesocket(socket);
                throw;
            }
            try
            {
                current->worker = std::thread(
                    [this, current]
                    {
                        try
                        {
                            Handle(*current);
                        }
                        catch (...)
                        { /* Monitoring must not terminate the game. */
                        }
                        {
                            std::lock_guard<std::mutex> lock(current->socketMutex);
                            shutdown(current->socket, SD_BOTH);
                            closesocket(current->socket);
                            current->socket = INVALID_SOCKET;
                            current->done = true;
                        }
                    });
            }
            catch (const std::system_error&)
            {
                closesocket(socket);
                clients.pop_back();
            }
        }
    }
};

WorldMonitor::WorldMonitor()
    : m_Impl(std::make_unique<Impl>())
{
}

WorldMonitor::~WorldMonitor()
{
    Stop();
}

bool WorldMonitor::Running() const
{
    return m_Impl->running;
}

bool WorldMonitor::Start(const std::wstring& directory)
{
    auto& server = *m_Impl;
    if (server.running)
    {
        return true;
    }
    if (server.acceptor.joinable() || server.winsock)
    {
        Stop();
    }
    server.page = ReadAsset(std::filesystem::path(directory) / L"index.html");
    server.script = ReadAsset(std::filesystem::path(directory) / L"dashboard.js");
    server.style = ReadAsset(std::filesystem::path(directory) / L"style.css");
    if (server.page.empty() || server.script.empty() || server.style.empty())
    {
        std::cerr << "[Monitor] Missing Monitoring assets next to the executable.\n";
        return false;
    }
    char portSetting[6]{};
    const DWORD portLength =
        GetEnvironmentVariableA("GSE_MONITOR_PORT", portSetting, sizeof(portSetting));
    if (portLength > 0 && portLength < sizeof(portSetting))
    {
        const std::string setting(portSetting, portLength);
        if (!setting.empty() && setting.size() <= 5 &&
            std::all_of(setting.begin(),
                        setting.end(),
                        [](char c)
                        {
                            return c >= '0' && c <= '9';
                        }))
        {
            const auto port = std::strtoul(setting.c_str(), nullptr, 10);
            if (port >= 1024 && port <= 65535)
            {
                server.port = static_cast<unsigned short>(port);
            }
        }
    }
    WSADATA data{};
    const int startup = WSAStartup(MAKEWORD(2, 2), &data);
    if (startup)
    {
        std::cerr << "[Monitor] Winsock startup failed: " << startup << '\n';
        return false;
    }
    server.winsock = true;
    server.listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    const BOOL exclusive = TRUE;
    if (server.listener != INVALID_SOCKET)
    {
        setsockopt(server.listener,
                   SOL_SOCKET,
                   SO_EXCLUSIVEADDRUSE,
                   reinterpret_cast<const char*>(&exclusive),
                   sizeof(exclusive));
    }
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(server.port);
    if (server.listener == INVALID_SOCKET ||
        bind(server.listener, reinterpret_cast<sockaddr*>(&address), sizeof(address)) ||
        listen(server.listener, SOMAXCONN))
    {
        std::cerr << "[Monitor] Cannot listen on 127.0.0.1:" << server.port << " (Winsock "
                  << WSAGetLastError() << ").\n";
        Stop();
        return false;
    }
    server.clients.reserve(16);
    server.running = true;
    try
    {
        server.acceptor = std::thread(
            [&server]
            {
                try
                {
                    server.Accept();
                }
                catch (const std::exception&)
                {
                    std::cerr << "[Monitor] Listener stopped after a monitoring error.\n";
                }
                server.running = false;
                server.changed.notify_all();
            });
    }
    catch (const std::system_error&)
    {
        Stop();
        return false;
    }
    std::cout << "[Monitor] http://127.0.0.1:" << server.port
              << "/ | JSON /api/state | SSE /api/events\n";
    return true;
}

void WorldMonitor::Publish(std::string json)
{
    if (!Running())
    {
        return;
    }
    auto data = std::make_shared<const std::string>(std::move(json));
    {
        std::lock_guard<std::mutex> lock(m_Impl->mutex);
        m_Impl->snapshot = std::move(data);
        ++m_Impl->revision;
    }
    m_Impl->changed.notify_all();
}

void WorldMonitor::Stop()
{
    auto& server = *m_Impl;
    server.running = false;
    server.changed.notify_all();
    if (server.acceptor.joinable())
    {
        server.acceptor.join();
    }
    if (server.listener != INVALID_SOCKET)
    {
        closesocket(server.listener);
        server.listener = INVALID_SOCKET;
    }
    // Accept is stopped: completed sockets cannot be reused by new monitor connections.
    for (auto& client : server.clients)
    {
        std::lock_guard<std::mutex> lock(client->socketMutex);
        if (client->socket != INVALID_SOCKET)
        {
            shutdown(client->socket, SD_BOTH);
        }
    }
    for (auto& client : server.clients)
    {
        if (client->worker.joinable())
        {
            client->worker.join();
        }
    }
    server.clients.clear();
    if (server.winsock)
    {
        WSACleanup();
        server.winsock = false;
    }
}
