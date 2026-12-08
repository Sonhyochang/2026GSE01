#include "stdafx.h"
#include "FrameProfiler.h"
#include "Prototype.h"
#include "TempleArchitecture.h"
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
      m_LevelOne(renderer, m_FireArrowCooldown),
      m_LivingWorld(
          m_Scene,
          [this](double x, double y)
          {
              return Walkable(x, y);
          },
          [this](double x, double y)
          {
              return Elevation(x, y);
          })
{
    Load();
    m_LivingWorld.Initialize();
    if (!Walkable(m_X, m_Y))
    {
        m_X = 0;
        m_Y = 0;
    }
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
    const int courtyardRadius =
        TempleArchitecture::CourtyardRadiusForSite(temple.first, temple.second);
    const bool courtyard = dx <= courtyardRadius && dy <= courtyardRadius;
    const bool village = LivingWorld::VillageFloor(static_cast<double>(x), static_cast<double>(y));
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
    if (village)
    {
        t.ground = Ground::Stone;
        t.height = 6;
    }
    t.temple = x == temple.first && y == temple.second;
    t.tree = !courtyard && !village && !road && !river && t.detail % 11 == 0;
    t.rock = !courtyard && !village && !road && !river && !t.tree && t.detail % 23 == 0;
    // Keep the existing chunk scale; carve connected local activity regions and roads.
    const bool farm = LivingWorld::FarmFloor(static_cast<double>(x), static_cast<double>(y));
    if (farm || LivingWorld::SettlementFloor(static_cast<double>(x), static_cast<double>(y)))
    {
        t.ground = courtyard ? Ground::Stone
                   : LivingWorld::SettlementRoad(static_cast<double>(x), static_cast<double>(y))
                       ? Ground::Road
                   : village ? Ground::Stone
                   : farm    ? Ground::Farm
                             : Ground::Grass;
        t.height = courtyard ? 12 : 6;
        t.tree = t.rock = false;
    }
    // The whole precinct shares one elevation, including borders near another settlement.
    if (courtyard)
    {
        t.ground = Ground::Stone;
        t.height = 12;
        t.tree = t.rock = false;
    }
    if (courtyard && TempleArchitecture::IsCoastalSite(temple.first, temple.second))
    {
        const auto localX = x - temple.first;
        const auto localY = y - temple.second;
        const bool landing = localY == 8 && std::abs(localX) <= 1;
        const bool sea = localY > 2 && !landing;
        t.ground = sea ? Ground::Water : Ground::Stone;
        t.height = sea ? -3 : TempleArchitecture::CoastalDeckHeight(localY);
        t.tree = t.rock = false;
    }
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
    const Cell temple = NearestTemple(x, y);
    const double templeX = x - temple.first;
    const double templeY = y - temple.second;
    const bool coastal = TempleArchitecture::IsCoastalSite(temple.first, temple.second);
    // The walkable deck spans water tiles. Rail collision still applies below.
    for (double ox : {-0.16, 0.16})
    {
        for (double oy : {-0.16, 0.16})
        {
            if (coastal && TempleArchitecture::OnCoastalDeck(templeX + ox, templeY + oy))
            {
                continue;
            }
            const Tile t = Generate(static_cast<Coord>(std::floor(x + ox + 0.5)),
                                    static_cast<Coord>(std::floor(y + oy + 0.5)));
            if (t.ground == Ground::Water || t.tree || t.rock)
            {
                return false;
            }
        }
    }
    if (m_LivingWorld.HousingBlocked(x, y))
    {
        return false;
    }
    const int courtyardRadius =
        TempleArchitecture::CourtyardRadiusForSite(temple.first, temple.second);
    if (std::abs(templeX) <= courtyardRadius + 0.5 && std::abs(templeY) <= courtyardRadius + 0.5 &&
        TempleArchitecture::Blocked(
            TempleArchitecture::ForSite(temple.first, temple.second), templeX, templeY))
    {
        return false;
    }
    return true;
}

float Prototype::Elevation(double x, double y) const
{
    const auto temple = NearestTemple(x, y);
    const double localY = y - temple.second;
    if (TempleArchitecture::IsCoastalSite(temple.first, temple.second) &&
        TempleArchitecture::OnCoastalDeck(x - temple.first, localY))
    {
        return TempleArchitecture::CoastalDeckHeight(localY);
    }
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
    m_FireArrowCooldown = std::max(0.0f, m_FireArrowCooldown - std::clamp(dt, 0.0f, 1.0f));
    if (m_TempleInterior)
    {
        m_LivingWorld.Update(dt, {m_X, m_Y}, false, false);
        UpdateTempleInterior(std::clamp(dt, 0.0f, 1.0f));
        return;
    }
    if (!m_LevelOne.Active())
    {
        SyncScene();
    }
    // Off-screen NPCs keep simulating, including during the separate farming expedition.
    m_LivingWorld.Update(dt,
                         {m_X, m_Y},
                         !m_LevelOne.Active(),
                         !m_Dialogue && !m_LivingWorld.VillageMenuOpen(),
                         m_PlayerActor);
    if (!m_LevelOne.Active() && m_LivingWorld.PlayerDead())
    {
        Die();
        // Keep the prototype playable even if lineage persistence is unavailable.
        if (m_LivingWorld.PlayerDead())
        {
            m_LivingWorld.RespawnPlayer();
        }
    }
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
    dt = std::clamp(dt, 0.0f, 1.0f);
    m_Time += dt;
    m_SaveTimer += dt;
    m_MessageTimer = std::max(0.0f, m_MessageTimer - dt);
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

void Prototype::VisitCoastalTemple()
{
    if (m_TempleInterior)
    {
        return;
    }
    if (m_LevelOne.Active())
    {
        Notify("원정에서 돌아온 뒤 F7을 누르면 해암사로 이동합니다.");
        return;
    }
    if (!m_LivingWorld.CanRecall())
    {
        Notify("전투나 수배가 끝난 뒤 F7으로 해암사에 이동할 수 있습니다.");
        return;
    }
    constexpr ActorPosition entrance{12, 44};
    if (!Walkable(entrance.x, entrance.y))
    {
        Notify("해암사 입구의 통행 상태를 확인할 수 없어 이동을 취소했습니다.");
        return;
    }
    ClearInput();
    m_LivingWorld.CloseVillageMenu();
    m_Dialogue = false;
    m_X = m_CameraX = entrance.x;
    m_Y = m_CameraY = entrance.y;
    m_Zoom = 1.0f;
    m_PlayerClip = "idle";
    m_PlayerAnimationTime = 0;
    m_PlayerYaw = 3.14159265f;
    if (auto* player = m_Scene.Find(m_PlayerActor))
    {
        player->SetWorldPosition(entrance);
    }
    m_LivingWorld.Update(0, entrance, true);
    Stream();
    SyncScene();
    Notify("해암사 다리 입구에 도착했습니다. 석교를 건너 본당 문 앞에서 E를 누르면 법당에 들어갑니다.");
}

void Prototype::Zoom(int direction)
{
    if (m_TempleInterior)
    {
        return;
    }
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
    if (key == '4')
    {
        if (m_FireArrowCooldown <= 0 && !m_Dialogue && !m_TempleInterior &&
            !m_LivingWorld.VillageMenuOpen())
        {
            const bool cast = m_LevelOne.Active()
                                  ? m_LevelOne.CombatActive() && m_LevelOne.Player().CastFireArrow()
                                  : m_LivingWorld.CastFireArrow(m_PlayerYaw);
            if (cast)
            {
                m_FireArrowCooldown = FireArrow::Cooldown;
            }
        }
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
    if (m_TempleInterior)
    {
        if (key == 'e')
        {
            LeaveTemple();
        }
        if (key == 'p')
        {
            Save();
        }
        return;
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
    if (m_LivingWorld.VillageMenuKey(key) || m_LivingWorld.Key(key))
    {
        return;
    }
    if (key == 't')
    {
        if (!m_LivingWorld.CanRecall())
        {
            Notify("전투 중이거나 수배 중에는 마을로 귀환할 수 없습니다.");
            return;
        }
        m_X = m_Y = m_CameraX = m_CameraY = 0;
        if (auto* player = m_Scene.Find(m_PlayerActor))
        {
            player->SetWorldPosition({0, 0});
        }
        m_Dialogue = false;
        m_LivingWorld.Update(0, {0, 0}, true);
        Stream();
        Notify("솔내마을로 돌아왔습니다.");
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
        else if (!TryEnterTemple() && !m_LivingWorld.OpenVillageMenu())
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
        Notify(std::string("표현한 감정: ") + Tone(m_Life.tone));
    }
    if (key == 'k')
    {
        Die();
    }
    if (key == 'p' && Save())
    {
        Notify("전승 기록 저장 완료. NPC 사회는 현재 실행 동안 유지됩니다.");
    }
}

void Prototype::Interact()
{
    if (m_LivingWorld.Talk(m_Speaker, m_Line))
    {
        ++m_Life.talks;
        for (auto& heir : m_Heirs)
        {
            const auto found = m_HeirActors.find(heir.id);
            if (found != m_HeirActors.end() && found->second == m_LivingWorld.Selected())
            {
                if (++heir.meetings > 1)
                {
                    m_Line += " 지난번 나눈 이야기도 기억하고 있어요.";
                }
                Save();
                break;
            }
        }
        m_Dialogue = true;
        return;
    }
    const Cell temple = NearestTemple(m_X, m_Y);
    const int interactionRadius =
        TempleArchitecture::CourtyardRadiusForSite(temple.first, temple.second) + 1;
    if (Distance(m_X, m_Y, static_cast<double>(temple.first), static_cast<double>(temple.second)) <
        interactionRadius)
    {
        const auto design = TempleArchitecture::ForSite(temple.first, temple.second);
        m_Speaker = design.name;
        if (m_Claimed.insert(temple).second)
        {
            ++m_Life.shrines;
            m_Line = std::string(design.character) +
                     ". 긴 길 끝에도 불씨는 남아 있다. 기억의 방울 하나를 얻었다.";
            Save();
        }
        else
        {
            m_Line = "방울은 이미 그대의 것이오. 잠시 쉬어 가시오. 길은 그대를 기다려 줄 테니.";
        }
        m_Dialogue = true;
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
    m_LivingWorld.RespawnPlayer();
    m_Dialogue = false;
    m_CameraX = 0;
    m_CameraY = 0;
    if (auto* player = m_Scene.Find(m_PlayerActor))
    {
        player->SetWorldPosition({m_X, m_Y});
    }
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
    Notify("월드와 전승 기록을 불러왔습니다. T로 솔내마을에 귀환할 수 있습니다.");
}

void Prototype::DrawTile(const Tile& t, const SceneView& view, const Actor& actor)
{
    if (!view.Visible(actor.WorldPosition()))
    {
        return;
    }
    auto& r = view.renderer;
    const float zoom = view.zoom * actor.WorldScale();
    const Point p = view.Project(actor.WorldPosition(), t.height * actor.WorldScale());
    const float w = 32 * zoom;
    const float h = 16 * zoom;
    const float depth = (t.height + 6) * zoom;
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
    if (t.ground == Ground::Farm)
    {
        color = {0.4f, 0.26f, 0.14f, 1};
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
        const float wave =
            std::sin(view.time * 1.3f + static_cast<float>(t.detail % 50)) * 3 * zoom;
        r.Line({p.x - 10 * zoom, p.y + wave},
               {p.x + 7 * zoom, p.y + wave},
               {0.35f, 0.53f, 0.53f, 0.4f});
    }
    else if (t.ground == Ground::Road)
    {
        for (int i = -1; i <= 1; ++i)
        {
            r.Line({p.x - 14 * zoom, p.y + i * 6 * zoom},
                   {p.x + 14 * zoom, p.y + i * 6 * zoom},
                   {0.55f, 0.49f, 0.34f, 0.27f});
        }
    }
    else if (t.ground == Ground::Farm)
    {
        r.Line({p.x - 22 * zoom, p.y - 1 * zoom},
               {p.x + 22 * zoom, p.y - 1 * zoom},
               {0.49f, 0.33f, 0.19f, 1},
               3 * zoom);
        if (Mod(t.y, 2) == 0)
        {
            const Color leaves =
                Mod(t.x, 4) < 2 ? Color{0.47f, 0.68f, 0.32f, 1} : Color{0.68f, 0.65f, 0.28f, 1};
            for (int offset : {-12, 0, 12})
            {
                r.Ellipse(p.x + offset * zoom, p.y - 3 * zoom, 4 * zoom, 2.5f * zoom, leaves);
            }
        }
    }
    else if (t.ground == Ground::Grass && t.detail % 3 == 0)
    {
        r.Line({p.x - 6 * zoom, p.y + 2 * zoom},
               {p.x - 9 * zoom, p.y - 3 * zoom},
               {0.41f, 0.44f, 0.29f, 0.6f});
        r.Line({p.x - 6 * zoom, p.y + 2 * zoom},
               {p.x - 3 * zoom, p.y - 4 * zoom},
               {0.41f, 0.44f, 0.29f, 0.6f});
    }
    if (view.grid)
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

void Prototype::DrawTree(Point p, unsigned variation, float zoom)
{
    auto& r = m_Renderer;
    const float z = zoom;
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

void Prototype::DrawPerson(Point p, Color cloak, bool player, float zoom)
{
    auto& r = m_Renderer;
    const float z = zoom;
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
    if (m_TempleInterior)
    {
        DrawTempleInterior();
        return;
    }
    if (m_LevelOne.Active())
    {
        m_LevelOne.Draw();
        return;
    }
    SyncScene();
    const SceneView view{m_Renderer, {m_CameraX, m_CameraY}, m_Zoom, m_Time, m_Grid};
    FrameProfiler::SetScene(1, 0, m_Zoom, m_CameraX, m_CameraY);
    m_Renderer.Begin();
    m_Scene.Draw(view, ActorLayer::Ground, ActorLayer::Atmosphere);
    m_Renderer.FinishWorld();
    m_Scene.Draw(view, ActorLayer::Overlay, ActorLayer::Hud);
    m_Renderer.Flush();
}

void Prototype::DrawHud()
{
    auto& r = m_Renderer;
    m_LivingWorld.DrawHud(r, m_FireArrowCooldown);
    const float width = static_cast<float>(r.Width()), height = static_cast<float>(r.Height());
    if (m_Grid)
    {
        r.Rect(284, 119, 300, 56, Ink);
        r.Text(
            296, 142, "상주 청크 " + std::to_string(m_Chunks.size()) + " / 청크당 8×8타일", Pale);
        r.Text(296,
               164,
               "전승 " + std::to_string(m_Deaths) + "명 / 기억의 방울 " +
                   std::to_string(m_Claimed.size()),
               Gold);
    }
    if (m_MessageTimer > 0 && !m_Dialogue)
    {
        const float panelWidth = std::min(width - 44, 900.0f);
        const float left = (width - panelWidth) * 0.5f;
        r.Rect(left, height - 249, panelWidth, 42, Ink);
        r.TextWrapped(left + 12, height - 228, panelWidth - 24, 18, m_Message, Gold);
    }
    if (m_Dialogue)
    {
        const float panelWidth = std::min(width - 44, 890.0f);
        const float left = (width - panelWidth) * 0.5f;
        r.Rect(left, height - 276, panelWidth, 167, {0.035f, 0.055f, 0.065f, 0.99f});
        r.Text(left + 20, height - 249, m_Speaker, Gold, true);
        r.TextWrapped(left + 20, height - 222, panelWidth - 40, 23, m_Line, Pale);
        r.Text(left + 20, height - 126, "E 닫기 · 대화 중에도 마을의 시간은 흐릅니다.", Muted);
    }
    if (m_LoadBlocked)
    {
        r.Text(280, 193, "전승 파일 읽기 실패 · 기존 파일 보존 / 저장 중단", {1, 0.48f, 0.3f, 1});
    }
    m_LivingWorld.DrawVillageMenu(r);
}
