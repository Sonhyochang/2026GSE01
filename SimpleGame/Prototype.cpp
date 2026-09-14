#include "stdafx.h"
#include "Prototype.h"
#include <algorithm>
#include <cmath>
#include <cctype>
#include <fstream>
#include <iomanip>
#include <limits>
#include <sstream>

namespace
{
    constexpr double CoordinateLimit = 1000000000.0;

    Color Shade(Color c, float factor)
    {
        return {c.r * factor, c.g * factor, c.b * factor, c.a, c.emission};
    }

    float Distance(double x, double y, double a, double b)
    {
        return static_cast<float>(std::hypot(x - a, y - b));
    }

    const Color Ink{0.055f, 0.082f, 0.093f, 1};
    const Color Gold{0.89f, 0.68f, 0.36f, 1};
    const Color Pale{0.83f, 0.85f, 0.77f, 1};
    const Color Muted{0.47f, 0.59f, 0.58f, 1};
} // namespace

Prototype::Prototype(Renderer& renderer)
    : m_Renderer(renderer),
      m_LevelOne(renderer)
{
    Load();
    m_CameraX = m_X;
    m_CameraY = m_Y;
    Stream();
}

Prototype::Coord Prototype::FloorDiv(Coord n, Coord d)
{
    return n / d - (n % d < 0 ? 1 : 0);
}

Prototype::Coord Prototype::Mod(Coord n, Coord d)
{
    return (n % d + d) % d;
}

std::uint64_t Prototype::Hash(Coord x, Coord y)
{
    std::uint64_t h = static_cast<std::uint64_t>(x) * 0x9e3779b97f4a7c15ULL;
    h ^= static_cast<std::uint64_t>(y) * 0xbf58476d1ce4e5b9ULL + 2026;
    h = (h ^ (h >> 30)) * 0xbf58476d1ce4e5b9ULL;
    h = (h ^ (h >> 27)) * 0x94d049bb133111ebULL;
    return h ^ (h >> 31);
}

Prototype::Cell Prototype::NearestTemple(double x, double y)
{
    return {static_cast<Coord>(std::llround((x - 12) / 48)) * 48 + 12,
            static_cast<Coord>(std::llround((y + 12) / 48)) * 48 - 12};
}

Prototype::Tile Prototype::Generate(Coord x, Coord y)
{
    Tile t;
    t.x = x;
    t.y = y;
    t.detail = static_cast<unsigned>(Hash(x, y));
    const Cell temple = NearestTemple(static_cast<double>(x), static_cast<double>(y));
    const Coord dx = std::abs(x - temple.first);
    const Coord dy = std::abs(y - temple.second);
    const bool courtyard = dx <= 2 && dy <= 2;
    const bool village = std::abs(x) <= 4 && std::abs(y) <= 4;
    // Roads are world-coordinate functions, so both sides of a chunk agree.
    const Coord diagonal = Mod(x + y, 48);
    const bool road = diagonal <= 1 || diagonal >= 47;
    const bool river = std::abs(std::sin(x * 0.13 + y * 0.075 + 0.3)) < 0.17;
    const float hill = static_cast<float>(std::sin(x * 0.09) * std::cos(y * 0.08));
    t.height = std::floor((hill + 1.0f) * 2.0f) * 3.0f;
    if (river)
    {
        t.ground = Ground::Water;
        t.height = -3;
    }
    if (road)
    {
        t.ground = Ground::Road;
        t.height = 6;
    }
    if (courtyard)
    {
        t.ground = Ground::Stone;
        t.height = 12;
    }
    if (village)
    {
        t.ground = Ground::Stone;
        t.height = 6;
    }
    t.temple = x == temple.first && y == temple.second;
    t.tree = !courtyard && !village && !road && !river && t.detail % 11 == 0;
    t.rock = !courtyard && !village && !road && !river && !t.tree && t.detail % 23 == 0;
    return t;
}

void Prototype::Stream()
{
    m_Radius = static_cast<int>(std::ceil(
                   ((m_Renderer.Width() / 128.0f + m_Renderer.Height() / 64.0f) / m_Zoom + 6) /
                   ChunkSize)) +
               1;
    const Coord cx = FloorDiv(static_cast<Coord>(std::floor(m_X)), ChunkSize);
    const Coord cy = FloorDiv(static_cast<Coord>(std::floor(m_Y)), ChunkSize);
    for (auto it = m_Chunks.begin(); it != m_Chunks.end();)
    {
        if (std::abs(it->first.first - cx) > m_Radius || std::abs(it->first.second - cy) > m_Radius)
        {
            it = m_Chunks.erase(it);
        }
        else
        {
            ++it;
        }
    }
    for (Coord y = cy - m_Radius; y <= cy + m_Radius; ++y)
    {
        for (Coord x = cx - m_Radius; x <= cx + m_Radius; ++x)
        {
            const Cell key{x, y};
            if (m_Chunks.count(key))
            {
                continue;
            }
            Chunk chunk;
            for (int ty = 0; ty < ChunkSize; ++ty)
            {
                for (int tx = 0; tx < ChunkSize; ++tx)
                {
                    chunk.tiles[ty * ChunkSize + tx] =
                        Generate(x * ChunkSize + tx, y * ChunkSize + ty);
                }
            }
            m_Chunks.emplace(key, std::move(chunk));
        }
    }
}

bool Prototype::Walkable(double x, double y) const
{
    if (!std::isfinite(x) || !std::isfinite(y) || std::abs(x) > CoordinateLimit ||
        std::abs(y) > CoordinateLimit)
    {
        return false;
    }
    // A small footprint keeps the traveller out of water and tree trunks.
    for (double ox : {-0.16, 0.16})
    {
        for (double oy : {-0.16, 0.16})
        {
            const Tile t = Generate(static_cast<Coord>(std::floor(x + ox + 0.5)),
                                    static_cast<Coord>(std::floor(y + oy + 0.5)));
            if (t.ground == Ground::Water || t.tree || t.rock)
            {
                return false;
            }
        }
    }
    // Village huts and the temple building are solid; the south courtyard stays accessible.
    if (Distance(x, y, -3, 0) < 0.85f || Distance(x, y, 0, 3) < 0.85f)
    {
        return false;
    }
    const Cell temple = NearestTemple(x, y);
    if (Distance(x, y, static_cast<double>(temple.first), static_cast<double>(temple.second)) <
        0.85f)
    {
        return false;
    }
    return true;
}

float Prototype::Elevation(double x, double y) const
{
    return Generate(static_cast<Coord>(std::floor(x + 0.5)),
                    static_cast<Coord>(std::floor(y + 0.5)))
        .height;
}

Point Prototype::Project(double x, double y, float height) const
{
    // Subtract in double precision before converting to GPU-friendly float coordinates.
    const float dx = static_cast<float>(x - m_CameraX);
    const float dy = static_cast<float>(y - m_CameraY);
    return {m_Renderer.Width() * 0.5f + (dx - dy) * 32 * m_Zoom,
            m_Renderer.Height() * 0.49f + ((dx + dy) * 16 - height) * m_Zoom};
}

const char* Prototype::Tone(int tone)
{
    return tone == 1 ? "슬픔" : tone == 2 ? "결의" : "희망";
}

std::string Prototype::Trait(const Life& life)
{
    if (life.shrines > 0)
    {
        return "안식처를 찾는 이";
    }
    if (life.talks >= 2)
    {
        return "벗을 찾는 이";
    }
    if (life.running > life.distance * 0.5 && life.distance > 3)
    {
        return "머무르지 않는 나그네";
    }
    return "말없는 나그네";
}

void Prototype::Notify(const std::string& message)
{
    m_Message = message;
    m_MessageTimer = 7;
}

void Prototype::Update(float dt)
{
    if (m_LevelOne.Active())
    {
        m_LevelOne.Update(dt, m_Keys);
        const auto state = m_LevelOne.GetState();
        if (state == LevelOne::State::Defeated || state == LevelOne::State::Leaving)
        {
            m_Life.distance += m_LevelOne.DistanceTravelled();
            m_Life.running += m_LevelOne.RunningDistance();
            m_LevelOne.Stop();
            ClearInput();
            if (state == LevelOne::State::Defeated)
            {
                Die();
            }
            else
            {
                if (Save())
                {
                    Notify(
                        "파밍 원정에서 돌아왔습니다. L로 새로운 레벨 1 원정을 시작할 수 있습니다.");
                }
            }
        }
        return;
    }
    dt = std::min(dt, 0.05f);
    m_Time += dt;
    m_SaveTimer += dt;
    m_MessageTimer = std::max(0.0f, m_MessageTimer - dt);
    if (!m_Dialogue)
    {
        const float sx = (m_Keys['d'] ? 1.0f : 0) - (m_Keys['a'] ? 1.0f : 0);
        const float sy = (m_Keys['s'] ? 1.0f : 0) - (m_Keys['w'] ? 1.0f : 0);
        double dx = sx + sy;
        double dy = sy - sx;
        const double length = std::hypot(dx, dy);
        if (length > 0)
        {
            const bool running = m_Keys[' '];
            const double speed = running ? 5.0 : 2.8;
            dx = dx / length * speed * dt;
            dy = dy / length * speed * dt;
            const double beforeX = m_X;
            const double beforeY = m_Y;
            if (Walkable(m_X + dx, m_Y))
            {
                m_X += dx;
            }
            if (Walkable(m_X, m_Y + dy))
            {
                m_Y += dy;
            }
            const double moved = std::hypot(m_X - beforeX, m_Y - beforeY);
            m_Life.distance += moved;
            if (running)
            {
                m_Life.running += moved;
            }
        }
    }
    const float blend = 1.0f - std::exp(-8.0f * dt);
    m_CameraX += (m_X - m_CameraX) * blend;
    m_CameraY += (m_Y - m_CameraY) * blend;
    Stream();
    if (m_SaveTimer >= 20)
    {
        m_SaveTimer = 0;
        Save();
    }
}

void Prototype::Zoom(int direction)
{
    if (m_LevelOne.Active())
    {
        m_LevelOne.Zoom(direction);
        return;
    }
    // Capped view size keeps the visible diamond inside the resident chunks.
    m_Zoom = std::max(0.8f, std::min(1.6f, m_Zoom + direction * 0.1f));
}

void Prototype::Key(unsigned char key, bool down)
{
    key = static_cast<unsigned char>(std::tolower(key));
    const bool pressed = down && !m_Keys[key];
    m_Keys[key] = down;
    if (!pressed)
    {
        return;
    }
    auto& effects = m_Renderer.Effects().settings;
    if (key == 'o')
    {
        effects.enabled = !effects.enabled;
        Notify(effects.enabled ? "후처리 켜짐" : "후처리 꺼짐 · 원본 화면");
    }
    if (key == 'b')
    {
        effects.bloom = !effects.bloom;
    }
    if (key == 'v')
    {
        effects.vignette = !effects.vignette;
    }
    if (key == 'f')
    {
        effects.edgeBlur = !effects.edgeBlur;
    }
    if (key == '[')
    {
        effects.exposure = std::max(0.4f, effects.exposure - 0.1f);
    }
    if (key == ']')
    {
        effects.exposure = std::min(2.5f, effects.exposure + 0.1f);
    }
    if (key == '0')
    {
        effects = PostProcessSettings{};
        Notify("후처리 설정을 기본값으로 되돌렸습니다.");
    }
    if (m_LevelOne.Active())
    {
        if (key == '+' || key == '=')
        {
            Zoom(1);
        }
        if (key == '-')
        {
            Zoom(-1);
        }
        if (key == '1' || key == '2' || key == '3')
        {
            m_Life.tone = key - '1';
        }
        m_LevelOne.Key(key);
        return;
    }
    if (key == 'l')
    {
        if (m_LoadBlocked || m_Deaths >= 20000)
        {
            Notify("전승 기록을 저장할 수 없어 원정을 시작하지 못했습니다. 저장 파일 상태를 확인해 "
                   "주세요.");
            return;
        }
        // Persist the overworld before opening a session-only combat expedition.
        if (!Save())
        {
            return;
        }
        m_Dialogue = false;
        ClearInput();
        m_LevelOne.Start();
        return;
    }
    if (key == 'e')
    {
        if (m_Dialogue)
        {
            m_Dialogue = false;
        }
        else
        {
            Interact();
        }
    }
    if (key == 'c')
    {
        m_Grid = !m_Grid;
    }
    if (key == '+' || key == '=')
    {
        Zoom(1);
    }
    if (key == '-')
    {
        Zoom(-1);
    }
    if (key == '1' || key == '2' || key == '3')
    {
        m_Life.tone = key - '1';
        Notify(std::string("Expressed emotion: ") + Tone(m_Life.tone));
    }
    if (key == 'k')
    {
        Die();
    }
    if (key == 'p' && Save())
    {
        Notify("World saved beside the executable.");
    }
}

void Prototype::Interact()
{
    const Cell temple = NearestTemple(m_X, m_Y);
    if (Distance(m_X, m_Y, static_cast<double>(temple.first), static_cast<double>(temple.second)) <
        3.2f)
    {
        m_Speaker = "산중 사찰";
        if (m_Claimed.insert(temple).second)
        {
            ++m_Life.shrines;
            m_Line = "작은 불씨가 아직 꺼지지 않고 남아 있다. 기억의 방울 하나를 얻었다.";
            Save();
        }
        else
        {
            m_Line = "방울은 이미 그대의 것이오. 잠시 쉬어 가시오. 길은 그대를 기다려 줄 테니.";
        }
        m_Dialogue = true;
        return;
    }
    Heir* nearest = nullptr;
    float best = 2.0f;
    for (auto& heir : m_Heirs)
    {
        const float d = Distance(m_X, m_Y, heir.x, heir.y);
        if (d < best)
        {
            best = d;
            nearest = &heir;
        }
    }
    if (nearest)
    {
        ++nearest->meetings;
        ++m_Life.talks;
        m_Speaker = "전승자 #" + std::to_string(nearest->id) + " / " + Trait(nearest->life) +
                    " / " + Tone(nearest->life.tone);
        if (nearest->meetings > 1)
        {
            m_Line = "다시 오셨군요. 지난번 이 돌 곁에서 나누었던 이야기를 기억하고 있어요.";
        }
        else if (nearest->life.tone == 1)
        {
            m_Line = "이름 붙일 수 없는 슬픔이 마음에 남아 있어요. 잠시 곁에 앉아 주시겠어요?";
        }
        else if (nearest->life.tone == 2)
        {
            m_Line = "길이 끊겼다고 여기서 멈출 수는 없지요. 함께 다른 길을 찾아봅시다.";
        }
        else if (nearest->life.shrines > 0)
        {
            m_Line =
                "그 절에 가 본 적은 없어요. 그런데도 종소리를 들으면 고향에 온 듯 마음이 놓여요.";
        }
        else if (nearest->life.running > nearest->life.distance * 0.5 && nearest->life.distance > 3)
        {
            m_Line = "자꾸만 어디론가 걷고 싶어져요. 저 산 너머에는 무엇이 기다리고 있을까요?";
        }
        else
        {
            m_Line = "왜인지는 모르겠어요. 그래도 이곳에서 아직 좋은 일이 시작될 수 있다고 믿어요.";
        }
        m_Dialogue = true;
        Save();
        return;
    }
    if (Distance(m_X, m_Y, 2, 0) < 2.2f)
    {
        ++m_Life.talks;
        m_Speaker = "마을지기";
        m_Line = "숲에서 살아남으려면 먼저 수확하는 법을 배워야 하오. L로 파밍 원정에 들어가 "
                 "보시오. 사찰은 동쪽 등불 길 너머에 있소.";
        m_Dialogue = true;
        return;
    }
    Notify("사람이나 사찰 가까이에서 E를 눌러 주세요.");
}

void Prototype::Die()
{
    if (m_Deaths >= 20000)
    {
        Notify("Prototype lineage capacity reached. Death was not applied.");
        return;
    }
    if (m_LoadBlocked)
    {
        Notify("Save is unreadable. Preserve it before starting another lineage.");
        return;
    }
    // Prototype-only return to the starting village; the final death loop is undecided.
    const double oldX = m_X;
    const double oldY = m_Y;
    const Life previous = m_Life;
    const std::uint64_t id = m_Deaths + 1;
    const int slot = static_cast<int>((id - 1) % 9);
    const double spawnX = id <= 9 ? -1.5 + (slot % 3) * 1.15 : -6.0 - (id - 10) * 1.5;
    const double spawnY = id <= 9 ? -2.8 + (slot / 3) * 1.0 : -spawnX;
    m_Heirs.push_back({id, spawnX, spawnY, previous, 0});
    ++m_Deaths;
    m_X = 0;
    m_Y = 0;
    m_Life = Life{};
    // Commit the death and its one NPC together. Failed persistence rolls the event back.
    if (!Save())
    {
        --m_Deaths;
        m_Heirs.pop_back();
        m_X = oldX;
        m_Y = oldY;
        m_Life = previous;
        Notify("Death cancelled: the new life could not be saved.");
        return;
    }
    m_Dialogue = false;
    m_CameraX = 0;
    m_CameraY = 0;
    Stream();
    Notify("한 생이 끝나고 전승자 #" + std::to_string(id) +
           (id <= 9 ? "의 삶이 시작되었습니다. 가까이에서 E로 대화하세요."
                    : "의 삶이 서쪽 길에서 시작되었습니다."));
}

bool Prototype::Save()
{
    if (m_LoadBlocked)
    {
        return false;
    }
    const std::wstring path = Renderer::ExecutableDirectory() + L"prototype_world_v1.txt";
    const std::wstring temporary = path + L".tmp";
    std::ofstream out(temporary.c_str(), std::ios::trunc);
    const auto writeLife = [&out](const Life& l)
    {
        out << l.distance << ' ' << l.running << ' ' << l.talks << ' ' << l.shrines << ' ' << l.tone
            << '\n';
    };
    out << std::setprecision(17) << "GSE_WORLD 1 2026\n"
        << m_X << ' ' << m_Y << ' ' << m_Deaths << '\n';
    writeLife(m_Life);
    out << m_Claimed.size() << '\n';
    for (const auto& c : m_Claimed)
    {
        out << c.first << ' ' << c.second << '\n';
    }
    out << m_Heirs.size() << '\n';
    for (const auto& heir : m_Heirs)
    {
        out << heir.id << ' ' << heir.x << ' ' << heir.y << ' ' << heir.meetings << '\n';
        writeLife(heir.life);
    }
    out.flush();
    const bool ok = out.good();
    out.close();
    if (!ok || out.fail() ||
        !MoveFileExW(
            temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
    {
        Notify("SAVE FAILED. Check write permission next to the executable.");
        return false;
    }
    return true;
}

void Prototype::Load()
{
    const std::wstring path = Renderer::ExecutableDirectory() + L"prototype_world_v1.txt";
    if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES)
    {
        return;
    }
    // Parse into temporary values; never replace an unreadable save with an empty world.
    std::ifstream in(path.c_str());
    std::string magic;
    int version = 0;
    int seed = 0;
    double x = 0;
    double y = 0;
    std::uint64_t deaths = 0;
    Life life;
    std::set<Cell> claimed;
    std::vector<Heir> heirs;
    const auto readLife = [&in](Life& l)
    {
        in >> l.distance >> l.running >> l.talks >> l.shrines >> l.tone;
        return in.good() && std::isfinite(l.distance) && std::isfinite(l.running) &&
               l.distance >= 0 && l.running >= 0 && l.running <= l.distance + 0.01 &&
               l.talks >= 0 && l.shrines >= 0 && l.tone >= 0 && l.tone <= 2;
    };
    bool valid = static_cast<bool>(in >> magic >> version >> seed >> x >> y >> deaths);
    valid = valid && magic == "GSE_WORLD" && version == 1 && seed == 2026 && deaths <= 20000 &&
            std::isfinite(x) && std::isfinite(y) && std::abs(x) <= CoordinateLimit &&
            std::abs(y) <= CoordinateLimit;
    if (valid)
    {
        valid = readLife(life);
    }
    std::size_t count = 0;
    if (valid)
    {
        valid = static_cast<bool>(in >> count) && count <= 100000;
    }
    for (std::size_t i = 0; valid && i < count; ++i)
    {
        Cell c;
        valid = static_cast<bool>(in >> c.first >> c.second);
        valid = valid && c.first >= -1000000100LL && c.first <= 1000000100LL &&
                c.second >= -1000000100LL && c.second <= 1000000100LL;
        if (valid)
        {
            valid = claimed.insert(c).second &&
                    NearestTemple(static_cast<double>(c.first), static_cast<double>(c.second)) == c;
        }
    }
    if (valid)
    {
        valid = static_cast<bool>(in >> count) && count == deaths;
    }
    for (std::size_t i = 0; valid && i < count; ++i)
    {
        Heir h{};
        valid = static_cast<bool>(in >> h.id >> h.x >> h.y >> h.meetings);
        valid = valid && h.id == i + 1 && std::isfinite(h.x) && std::isfinite(h.y) &&
                std::abs(h.x) <= CoordinateLimit && std::abs(h.y) <= CoordinateLimit &&
                h.meetings >= 0;
        if (valid)
        {
            valid = readLife(h.life);
        }
        if (valid)
        {
            heirs.push_back(h);
        }
    }
    if (valid)
    {
        in >> std::ws;
        valid = in.eof();
    }
    if (!valid)
    {
        m_LoadBlocked = true;
        Notify("Save format error. File preserved; automatic saving disabled.");
        return;
    }
    m_X = x;
    m_Y = y;
    m_Deaths = deaths;
    m_Life = life;
    m_Claimed = std::move(claimed);
    m_Heirs = std::move(heirs);
    if (!Walkable(m_X, m_Y))
    {
        m_X = 0;
        m_Y = 0;
    }
    Notify("Your world and its inheritors have been restored.");
}

void Prototype::DrawTile(const Tile& t)
{
    auto& r = m_Renderer;
    const Point p = Project(static_cast<double>(t.x), static_cast<double>(t.y), t.height);
    const float w = 32 * m_Zoom;
    const float h = 16 * m_Zoom;
    const float depth = (t.height + 6) * m_Zoom;
    const Point top{p.x, p.y - h};
    const Point right{p.x + w, p.y};
    const Point bottom{p.x, p.y + h};
    const Point left{p.x - w, p.y};
    const float variation = 0.92f + (t.detail % 13) * 0.008f;
    Color color{0.22f, 0.30f, 0.25f, 1};
    if (t.ground == Ground::Road)
    {
        color = {0.39f, 0.36f, 0.27f, 1};
    }
    if (t.ground == Ground::Stone)
    {
        color = {0.32f, 0.36f, 0.34f, 1};
    }
    if (t.ground == Ground::Water)
    {
        color = {0.10f, 0.24f, 0.28f, 1};
    }
    color = Shade(color, variation);
    r.Quad(
        left, bottom, {bottom.x, bottom.y + depth}, {left.x, left.y + depth}, Shade(color, 0.55f));
    r.Quad(bottom,
           right,
           {right.x, right.y + depth},
           {bottom.x, bottom.y + depth},
           Shade(color, 0.72f));
    r.Quad(top, right, bottom, left, color);
    r.Line(top, right, Shade(color, 1.12f));
    r.Line(right, bottom, Shade(color, 0.84f));
    if (t.ground == Ground::Water)
    {
        const float wave = std::sin(m_Time * 1.3f + static_cast<float>(t.detail % 50)) * 3 * m_Zoom;
        r.Line({p.x - 10 * m_Zoom, p.y + wave},
               {p.x + 7 * m_Zoom, p.y + wave},
               {0.35f, 0.53f, 0.53f, 0.4f});
    }
    else if (t.ground == Ground::Road)
    {
        for (int i = -1; i <= 1; ++i)
        {
            r.Line({p.x - 14 * m_Zoom, p.y + i * 6 * m_Zoom},
                   {p.x + 14 * m_Zoom, p.y + i * 6 * m_Zoom},
                   {0.55f, 0.49f, 0.34f, 0.27f});
        }
    }
    else if (t.ground == Ground::Grass && t.detail % 3 == 0)
    {
        r.Line({p.x - 6 * m_Zoom, p.y + 2 * m_Zoom},
               {p.x - 9 * m_Zoom, p.y - 3 * m_Zoom},
               {0.41f, 0.44f, 0.29f, 0.6f});
        r.Line({p.x - 6 * m_Zoom, p.y + 2 * m_Zoom},
               {p.x - 3 * m_Zoom, p.y - 4 * m_Zoom},
               {0.41f, 0.44f, 0.29f, 0.6f});
    }
    if (m_Grid)
    {
        const Color boundary{0.36f, 0.85f, 0.83f, 0.8f};
        if (Mod(t.x, ChunkSize) == 0)
        {
            r.Line(top, left, boundary, 2);
        }
        if (Mod(t.y, ChunkSize) == 0)
        {
            r.Line(top, right, boundary, 2);
        }
    }
}

void Prototype::DrawTree(Point p, unsigned variation)
{
    auto& r = m_Renderer;
    const float z = m_Zoom;
    const float height = (48 + variation % 22) * z;
    r.Ellipse(p.x + 5 * z, p.y + 4 * z, 21 * z, 8 * z, {0.02f, 0.05f, 0.055f, 0.3f});
    r.Rect(p.x - 3 * z, p.y - height * 0.55f, 6 * z, height * 0.55f, {0.20f, 0.18f, 0.14f, 1});
    for (int i = 0; i < 3; ++i)
    {
        const float bottom = p.y - 12 * z - i * height * 0.2f;
        const float width = (25 - i * 5) * z;
        r.Triangle({p.x - width, bottom},
                   {p.x, bottom - height * 0.57f},
                   {p.x + width, bottom},
                   {0.09f + i * 0.012f, 0.19f + i * 0.018f, 0.17f + i * 0.013f, 1});
        r.Triangle({p.x, bottom - height * 0.57f},
                   {p.x + width, bottom},
                   {p.x + 2 * z, bottom},
                   {0.14f, 0.26f, 0.21f, 1});
    }
}

void Prototype::DrawHouse(Point p, bool shrine)
{
    auto& r = m_Renderer;
    const float z = m_Zoom;
    const float w = (shrine ? 67.0f : 40.0f) * z;
    const float h = (shrine ? 53.0f : 34.0f) * z;
    r.Ellipse(p.x, p.y + 8 * z, w * 1.2f, 18 * z, {0.025f, 0.035f, 0.035f, 0.4f});
    r.Quad({p.x - w * 0.8f, p.y - h},
           {p.x, p.y - h - 15 * z},
           {p.x + w * 0.8f, p.y - h},
           {p.x, p.y - h + 16 * z},
           {0.42f, 0.37f, 0.26f, 1});
    r.Quad({p.x - w * 0.8f, p.y - h},
           {p.x, p.y - h + 16 * z},
           {p.x, p.y + 12 * z},
           {p.x - w * 0.8f, p.y - 5 * z},
           {0.39f, 0.32f, 0.23f, 1});
    r.Quad({p.x, p.y - h + 16 * z},
           {p.x + w * 0.8f, p.y - h},
           {p.x + w * 0.8f, p.y - 5 * z},
           {p.x, p.y + 12 * z},
           {0.51f, 0.43f, 0.29f, 1});
    if (shrine)
    {
        for (int i = -1; i <= 1; ++i)
        {
            r.Rect(p.x + i * 32 * z - 3 * z,
                   p.y - h + 8 * z,
                   6 * z,
                   h - 3 * z,
                   {0.42f, 0.19f, 0.13f, 1});
        }
        r.Rect(p.x + 7 * z, p.y - 29 * z, 19 * z, 32 * z, {0.13f, 0.13f, 0.10f, 1});
        r.Rect(p.x + 12 * z, p.y - 24 * z, 9 * z, 21 * z, {0.94f, 0.62f, 0.27f, 1, 5.0f});
    }
    else
    {
        r.Rect(p.x + 5 * z, p.y - 22 * z, 12 * z, 24 * z, {0.17f, 0.17f, 0.13f, 1});
        r.Rect(p.x - 22 * z, p.y - 23 * z, 10 * z, 10 * z, {0.80f, 0.54f, 0.25f, 1, 2.8f});
    }
    const Color roof = shrine ? Color{0.14f, 0.23f, 0.25f, 1} : Color{0.32f, 0.29f, 0.20f, 1};
    r.Quad({p.x - w, p.y - h + 4 * z},
           {p.x - 8 * z, p.y - h - 33 * z},
           {p.x + w, p.y - h - 8 * z},
           {p.x + 7 * z, p.y - h + 21 * z},
           roof);
    r.Triangle({p.x - w, p.y - h + 4 * z},
               {p.x - w - 8 * z, p.y - h - 5 * z},
               {p.x - w + 19 * z, p.y - h - 2 * z},
               roof);
    r.Triangle({p.x + w, p.y - h - 8 * z},
               {p.x + w + 8 * z, p.y - h - 17 * z},
               {p.x + w - 18 * z, p.y - h - 13 * z},
               roof);
    r.Line({p.x - 8 * z, p.y - h - 33 * z},
           {p.x + w, p.y - h - 8 * z},
           {0.48f, 0.52f, 0.43f, 1},
           2 * z);
    for (int i = 1; i < 7; ++i)
    {
        const float t = i / 7.0f;
        r.Line({p.x - w + (w - 8 * z) * t, p.y - h + 4 * z - 37 * z * t},
               {p.x + 7 * z + (w - 7 * z) * t, p.y - h + 21 * z - 29 * z * t},
               Shade(roof, 1.28f),
               z);
    }
    if (shrine)
    {
        // Window radiance is spread by post-process bloom, not a translucent world-space halo.
        // Small stone pagoda silhouette beside the building; historical art is provisional.
        const float tx = p.x - w - 22 * z;
        r.Rect(tx - 5 * z, p.y - 44 * z, 10 * z, 48 * z, {0.46f, 0.49f, 0.43f, 1});
        for (int i = 0; i < 3; ++i)
        {
            const float py = p.y - i * 14 * z;
            r.Quad({tx - 15 * z, py},
                   {tx, py - 8 * z},
                   {tx + 15 * z, py},
                   {tx, py + 4 * z},
                   {0.57f, 0.57f, 0.48f, 1});
        }
    }
}

void Prototype::DrawPerson(Point p, Color cloak, bool player)
{
    auto& r = m_Renderer;
    const float z = m_Zoom;
    const float bob = player && (m_Keys['w'] || m_Keys['a'] || m_Keys['s'] || m_Keys['d'])
                          ? std::sin(m_Time * 11) * 1.4f * z
                          : 0;
    r.Ellipse(p.x, p.y + 3 * z, 11 * z, 5 * z, {0.02f, 0.04f, 0.04f, 0.45f});
    if (player)
    {
        r.Ellipse(p.x, p.y + 2 * z, 15 * z, 7 * z, {0.89f, 0.71f, 0.40f, 0.30f});
        r.Ellipse(p.x, p.y + 2 * z, 11 * z, 4 * z, {0.10f, 0.14f, 0.12f, 0.7f});
    }
    r.Rect(p.x - 5 * z, p.y - 9 * z, 4 * z, 10 * z, {0.08f, 0.10f, 0.11f, 1});
    r.Rect(p.x + 2 * z, p.y - 9 * z, 4 * z, 10 * z, {0.08f, 0.10f, 0.11f, 1});
    r.Quad({p.x - 6 * z, p.y - 28 * z + bob},
           {p.x + 6 * z, p.y - 28 * z + bob},
           {p.x + 10 * z, p.y - 6 * z},
           {p.x - 10 * z, p.y - 6 * z},
           cloak);
    r.Rect(p.x - 7 * z, p.y - 14 * z, 15 * z, 3 * z, {0.25f, 0.22f, 0.17f, 1});
    r.Ellipse(p.x, p.y - 33 * z + bob, 6 * z, 7 * z, {0.75f, 0.62f, 0.44f, 1});
    r.Rect(p.x - 6 * z, p.y - 40 * z + bob, 12 * z, 5 * z, {0.08f, 0.10f, 0.11f, 1});
    r.Rect(p.x - 2 * z, p.y - 44 * z + bob, 4 * z, 5 * z, {0.08f, 0.10f, 0.11f, 1});
    if (player)
    {
        r.Line({p.x - 8 * z, p.y - 28 * z},
               {p.x - 13 * z, p.y - 1 * z},
               {0.61f, 0.51f, 0.32f, 1},
               2 * z);
        r.Rect(p.x + 5 * z, p.y - 28 * z, 5 * z, 12 * z, Gold);
    }
}

void Prototype::Draw()
{
    if (m_LevelOne.Active())
    {
        m_LevelOne.Draw();
        return;
    }
    auto& r = m_Renderer;
    r.Begin();
    std::vector<const Tile*> tiles;
    for (const auto& entry : m_Chunks)
    {
        for (const auto& t : entry.second.tiles)
        {
            const Point p = Project(static_cast<double>(t.x), static_cast<double>(t.y), t.height);
            if (p.x > -140 * m_Zoom && p.x < r.Width() + 140 * m_Zoom && p.y > -60 &&
                p.y < r.Height() + 150 * m_Zoom)
            {
                tiles.push_back(&t);
            }
        }
    }
    std::sort(tiles.begin(),
              tiles.end(),
              [](const Tile* a, const Tile* b)
              {
                  return a->x + a->y == b->x + b->y ? a->x < b->x : a->x + a->y < b->x + b->y;
              });
    for (const Tile* tile : tiles)
    {
        DrawTile(*tile);
    }

    struct Object
    {
        double x;
        double y;
        int kind;
        unsigned detail;
        Color color;
    };

    std::vector<Object> objects;
    for (const Tile* t : tiles)
    {
        if (t->tree)
        {
            objects.push_back(
                {static_cast<double>(t->x), static_cast<double>(t->y), 0, t->detail, {}});
        }
        if (t->rock)
        {
            objects.push_back({static_cast<double>(t->x), static_cast<double>(t->y), 1, 0, {}});
        }
        if (t->temple)
        {
            objects.push_back({static_cast<double>(t->x), static_cast<double>(t->y), 2, 0, {}});
        }
        if (t->ground == Ground::Road && Mod(t->x + t->y, 48) == 1 && Mod(t->x, 5) == 0)
        {
            objects.push_back({static_cast<double>(t->x), static_cast<double>(t->y), 3, 0, {}});
        }
    }
    objects.push_back({-3, 0, 4, 0, {}});
    objects.push_back({0, 3, 4, 0, {}});
    objects.push_back({2, 0, 5, 0, {0.51f, 0.44f, 0.31f, 1}});
    for (const auto& heir : m_Heirs)
    {
        const Color color = heir.life.tone == 1   ? Color{0.38f, 0.40f, 0.58f, 1}
                            : heir.life.tone == 2 ? Color{0.56f, 0.29f, 0.22f, 1}
                                                  : Color{0.35f, 0.60f, 0.48f, 1};
        objects.push_back({heir.x, heir.y, 6, 0, color});
    }
    objects.push_back({m_X, m_Y, 7, 0, {0.72f, 0.62f, 0.43f, 1}});
    std::stable_sort(objects.begin(),
                     objects.end(),
                     [](const Object& a, const Object& b)
                     {
                         return a.x + a.y < b.x + b.y;
                     });
    for (const auto& object : objects)
    {
        const Point p = Project(object.x, object.y, Elevation(object.x, object.y));
        if (p.x < -160 * m_Zoom || p.x > r.Width() + 160 * m_Zoom || p.y < -100 ||
            p.y > r.Height() + 160 * m_Zoom)
        {
            continue;
        }
        switch (object.kind)
        {
            case 0:
                DrawTree(p, object.detail);
                break;
            case 1:
                r.Quad({p.x - 13 * m_Zoom, p.y},
                       {p.x - 5 * m_Zoom, p.y - 15 * m_Zoom},
                       {p.x + 10 * m_Zoom, p.y - 12 * m_Zoom},
                       {p.x + 16 * m_Zoom, p.y + 3 * m_Zoom},
                       {0.34f, 0.39f, 0.36f, 1});
                r.Triangle({p.x - 5 * m_Zoom, p.y - 15 * m_Zoom},
                           {p.x + 10 * m_Zoom, p.y - 12 * m_Zoom},
                           {p.x, p.y + 4 * m_Zoom},
                           {0.45f, 0.48f, 0.40f, 1});
                break;
            case 2:
                DrawHouse(p, true);
                break;
            case 3:
            {
                const float pulse =
                    0.75f + 0.25f * std::sin(m_Time * 2.0f + static_cast<float>(object.x));
                // Draw the light source only. Bloom follows its visible HDR pixels and flicker.
                r.Rect(p.x - 2 * m_Zoom,
                       p.y - 26 * m_Zoom,
                       4 * m_Zoom,
                       28 * m_Zoom,
                       {0.25f, 0.24f, 0.19f, 1});
                r.Rect(p.x - 5 * m_Zoom,
                       p.y - 29 * m_Zoom,
                       10 * m_Zoom,
                       9 * m_Zoom,
                       {Gold.r, Gold.g, Gold.b, 1, 5.0f * pulse});
                break;
            }
            case 4:
                DrawHouse(p, false);
                break;
            default:
                DrawPerson(p, object.color, object.kind == 7);
                if (object.kind == 6)
                {
                    const float markerY = p.y - 53 * m_Zoom;
                    r.Quad({p.x, markerY - 4 * m_Zoom},
                           {p.x + 3 * m_Zoom, markerY},
                           {p.x, markerY + 4 * m_Zoom},
                           {p.x - 3 * m_Zoom, markerY},
                           {0.57f, 0.85f, 0.77f, 1});
                }
                break;
        }
    }
    // Low-opacity mist bands add atmosphere without hiding the traversable ground.
    for (int i = 0; i < 4; ++i)
    {
        const float y = static_cast<float>(r.Height()) * 0.25f + i * 115;
        r.Ellipse(r.Width() * 0.5f + std::sin(m_Time * 0.06f + i) * 210,
                  y,
                  r.Width() * 0.7f,
                  26,
                  {0.53f, 0.62f, 0.59f, 0.025f});
    }
    r.FinishWorld();
    DrawHud();
    r.Flush();
}

void Prototype::DrawHud()
{
    auto& r = m_Renderer;
    const float width = static_cast<float>(r.Width());
    const float height = static_cast<float>(r.Height());
    r.Rect(0, 0, width, 85, {Ink.r, Ink.g, Ink.b, 0.96f});
    r.Rect(26, 23, 3, 38, Gold);
    r.Text(41, 37, "THE LIVES WE LEAVE", Pale, true);
    r.Text(41, 59, "한국 삼국시대 / 오픈 월드 프로토타입 / L : 레벨 1 파밍 원정", Muted);
    r.Rect(0, 84, width, 1, {Gold.r, Gold.g, Gold.b, 0.4f});
    r.Text(width - 266, 34, "ONE DEATH. ONE NEW LIFE.", Gold);
    r.Text(width - 266, 55, "AI DIALOGUE: NOT CONNECTED", Muted);

    r.Rect(22, 105, 225, 135, {Ink.r, Ink.g, Ink.b, 0.90f});
    r.Text(38, 129, "THIS LIFE", Gold);
    r.Text(38, 150, Trait(m_Life), Pale, true);
    r.Text(38, 171, std::string("Emotion: ") + Tone(m_Life.tone), Muted);
    r.Text(38, 192, "Memory bells: " + std::to_string(m_Claimed.size()), Pale);
    r.Text(38, 218, "Lives passed on: " + std::to_string(m_Deaths), Pale);

    const Cell temple = NearestTemple(m_X, m_Y);
    const double dx = temple.first - m_X;
    const double dy = temple.second - m_Y;
    const double screenX = dx - dy;
    const double screenY = dx + dy;
    std::string direction;
    if (screenY < -2)
    {
        direction += "N";
    }
    else if (screenY > 2)
    {
        direction += "S";
    }
    if (screenX > 2)
    {
        direction += "E";
    }
    else if (screenX < -2)
    {
        direction += "W";
    }
    if (direction.empty())
    {
        direction = "HERE";
    }
    r.Rect(width - 242, 105, 220, 91, {Ink.r, Ink.g, Ink.b, 0.90f});
    r.Text(width - 226, 130, "MOUNTAIN SANCTUARY", Gold);
    r.Text(width - 226,
           154,
           direction + " / " + std::to_string(static_cast<int>(std::hypot(dx, dy))) + " tiles",
           Pale,
           true);
    r.Text(width - 226,
           178,
           m_Claimed.count(temple) ? "Visited / quiet shelter" : "Unvisited / Memory Bell",
           Muted);

    // Resident-chunk diagram, independent of geography and orientation.
    if (m_Grid)
    {
        const float size = 7;
        const float left = width - 222;
        const float top = 214;
        for (int y = -m_Radius; y <= m_Radius; ++y)
        {
            for (int x = -m_Radius; x <= m_Radius; ++x)
            {
                r.Rect(left + (x + m_Radius) * size,
                       top + (y + m_Radius) * size,
                       size - 1,
                       size - 1,
                       x == 0 && y == 0 ? Gold : Color{0.20f, 0.45f, 0.44f, 0.85f});
            }
        }
        r.Text(left,
               top + (2 * m_Radius + 1) * size + 18,
               "Resident chunks: " + std::to_string(m_Chunks.size()),
               Pale);
        const Coord cx = FloorDiv(static_cast<Coord>(std::floor(m_X)), ChunkSize),
                    cy = FloorDiv(static_cast<Coord>(std::floor(m_Y)), ChunkSize);
        r.Text(left,
               top + (2 * m_Radius + 1) * size + 36,
               "Chunk " + std::to_string(cx) + ", " + std::to_string(cy),
               Muted);
    }
    r.Rect(0, height - 96, width, 96, {Ink.r, Ink.g, Ink.b, 0.96f});
    r.Text(26,
           height - 68,
           "WASD  Move     SPACE  Run     E  Talk / Receive     +/-  Zoom     C  Chunks",
           Pale);
    r.Text(26,
           height - 45,
           "1 Hopeful   2 Grieving   3 Resolute     K  Death demo     P  Save     ESC  Exit",
           Muted);
    const auto& effects = r.Effects().settings;
    std::ostringstream effectStatus;
    if (!r.Effects().Ready())
    {
        effectStatus << "후처리 사용 불가 · 콘솔 오류 확인";
    }
    else
    {
        effectStatus << "O 후처리 " << (effects.enabled ? "ON" : "OFF") << "   B 블룸 "
                     << (effects.bloom ? "ON" : "OFF") << "   V 비넷 "
                     << (effects.vignette ? "ON" : "OFF") << "   F 가장자리 흐림 "
                     << (effects.edgeBlur ? "ON" : "OFF") << "   [ / ] 노출 " << std::fixed
                     << std::setprecision(2) << effects.exposure << "   0 초기화";
    }
    r.Text(26, height - 22, effectStatus.str(), Gold);
    if (m_MessageTimer > 0 && !m_Dialogue)
    {
        const float panelWidth = std::min(width - 44, 880.0f);
        const float left = (width - panelWidth) * 0.5f;
        r.Rect(left, height - 144, panelWidth, 36, {Ink.r, Ink.g, Ink.b, 0.94f});
        r.Text(left + 14, height - 121, m_Message, Gold);
    }
    if (m_Dialogue)
    {
        const float panelWidth = std::min(width - 44, 890.0f);
        const float left = (width - panelWidth) * 0.5f;
        r.Rect(left, height - 249, panelWidth, 142, {0.045f, 0.07f, 0.08f, 0.98f});
        r.Rect(left, height - 249, 3, 142, Gold);
        r.Text(left + 20, height - 220, m_Speaker, Gold);
        r.TextWrapped(left + 20, height - 192, panelWidth - 48, 22, m_Line, Pale);
        r.Text(left + 20,
               height - 123,
               "임시 대사 · 성향과 이전 만남 반영                         E  대화 닫기",
               Muted);
    }
    if (m_LoadBlocked)
    {
        r.Text(26, 267, "SAVE UNREADABLE / WRITING DISABLED", {1, 0.48f, 0.3f, 1});
    }
}
