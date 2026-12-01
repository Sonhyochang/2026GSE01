#include "stdafx.h"
#include "LivingWorld.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iterator>
#include <locale>
#include <sstream>
#include <type_traits>

namespace
{
    const char* Items[] = {"meat", "hide", "herb", "weapon"};
    const char* Jobs[] = {
        "hunter", "raider", "merchant", "monk", "guard", "citizen", "courier", "farmer"};
    static_assert(std::size(Jobs) == static_cast<int>(NpcJob::Count));
    const char* Actions[] = {"idle",
                             "hunt",
                             "trade",
                             "attack",
                             "plunder",
                             "escape",
                             "rest",
                             "meditate",
                             "patrol",
                             "explore",
                             "heal",
                             "deliver",
                             "migrate",
                             "farm",
                             "steal"};
    static_assert(std::size(Actions) == static_cast<int>(NpcAction::Count));
    const char* Weights[] = {"survival",
                             "wealth",
                             "aggression",
                             "plunder",
                             "trade",
                             "hunt",
                             "exploration",
                             "enlightenment",
                             "faith",
                             "loyalty",
                             "fear",
                             "greed",
                             "mercy",
                             "social",
                             "crime"};

    class Json
    {
    public:
        Json()
        {
            out.imbue(std::locale::classic());
            out << std::setprecision(10);
        }

        void Object()
        {
            Prefix();
            out << '{';
            first.push_back(true);
        }

        void Array()
        {
            Prefix();
            out << '[';
            first.push_back(true);
        }

        void EndObject()
        {
            out << '}';
            first.pop_back();
        }

        void EndArray()
        {
            out << ']';
            first.pop_back();
        }

        void Key(const std::string& key)
        {
            Separator();
            Quote(key);
            out << ':';
            pending = true;
        }

        void String(const std::string& value)
        {
            Prefix();
            Quote(value);
        }

        void Field(const std::string& key, const std::string& value)
        {
            Key(key);
            String(value);
        }

        void Field(const std::string& key, const char* value)
        {
            Field(key, std::string(value));
        }

        void Field(const std::string& key, bool value)
        {
            Key(key);
            Prefix();
            out << (value ? "true" : "false");
        }

        template <class T, std::enable_if_t<std::is_arithmetic_v<T>, int> = 0>
        void Field(const std::string& key, T value)
        {
            Key(key);
            Prefix();
            if constexpr (std::is_floating_point_v<T>)
            {
                if (!std::isfinite(value))
                {
                    out << "null";
                    return;
                }
            }
            out << value;
        }

        std::string Finish() const
        {
            return out.str();
        }

    private:
        void Separator()
        {
            if (!first.empty())
            {
                if (!first.back())
                {
                    out << ',';
                }
                first.back() = false;
            }
        }

        void Prefix()
        {
            if (pending)
            {
                pending = false;
            }
            else
            {
                Separator();
            }
        }

        void Quote(const std::string& text)
        {
            out << '"';
            for (const unsigned char c : text)
            {
                if (c == '"' || c == '\\')
                {
                    out << '\\' << char(c);
                }
                else if (c < 32)
                {
                    const char* digits = "0123456789abcdef";
                    out << "\\u00" << digits[c >> 4] << digits[c & 15];
                }
                else
                {
                    out << char(c);
                }
            }
            out << '"';
        }

        std::ostringstream out;
        std::vector<bool> first;
        bool pending = false;
    };

    void WriteJsonPosition(Json& json, ActorPosition p)
    {
        json.Object();
        json.Field("x", p.x);
        json.Field("y", p.y);
        json.EndObject();
    }

    void News(Json& json, const VillageNews& news, float now)
    {
        json.Object();
        json.Field("id", std::to_string(news.id));
        json.Field("village_id", news.villageId);
        json.Field("village_name", LivingWorld::VillageById(news.villageId).name);
        json.Field("age_s", now - news.createdAt);
        json.Field("received_at_s", news.receivedAt);
        json.Field("via", news.via);
        json.Field("fresh", now - news.createdAt <= 180);
        json.Field("security", news.security);
        json.Field("commerce", news.commerce);
        json.Field("hunting", news.hunting);
        json.Field("spirituality", news.spirituality);
        json.Field("residents", news.residents);
        json.Field("vacant_homes", news.vacantHomes);
        json.EndObject();
    }

    void Inventory(Json& json, const WorldInventory& inventory)
    {
        json.Object();
        for (int i = 0; i < 4; ++i)
        {
            json.Field(Items[i], inventory.items[i]);
        }
        json.EndObject();
    }
} // namespace

void LivingWorld::PublishMonitoring()
{
    if (!m_Monitor.Running())
    {
        return;
    }
    const auto now = std::chrono::steady_clock::now();
    if (m_MonitorSequence && now - m_LastMonitorPublish < std::chrono::seconds(1))
    {
        return;
    }
    m_LastMonitorPublish = now;
    ++m_MonitorSequence;
    m_Monitor.Publish(MonitoringJson());
}

std::string LivingWorld::MonitoringJson()
{
    // Called only on the simulation thread, after actor updates and garbage collection.
    std::vector<const WorldNpcActor*> npcs;
    std::vector<const WorldAnimalActor*> mobs;
    int aliveNpcs = 0, aliveMobs = 0, loot = 0;
    for (const auto id : m_Npcs)
    {
        if (const auto* npc = Npc(id))
        {
            npcs.push_back(npc);
            aliveNpcs += npc->state.alive ? 1 : 0;
        }
    }
    for (const auto id : m_Animals)
    {
        if (const auto* mob = Animal(id))
        {
            mobs.push_back(mob);
            aliveMobs += mob->hp > 0 ? 1 : 0;
        }
    }
    for (const auto id : m_Loot)
    {
        loot += m_Scene.Find(id) ? 1 : 0;
    }
    Json j;
    j.Object();
    j.Field("schema_version", 1);
    j.Field("type", "world_state");
    j.Field("scope", "overworld");
    j.Field("session_id", m_MonitorSession);
    j.Field("sequence", m_MonitorSequence);
    j.Field("generated_unix_ms",
            std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::system_clock::now().time_since_epoch())
                .count());
    j.Field("world_time_s", m_Time);
    j.Field("update_interval_ms", 1000);
    j.Field("navigation_radius", NavRadius);
    j.Key("navigation");
    j.Object();
    j.Field("queries", m_PathQueries);
    j.Field("expanded_nodes", m_PathExpanded);
    j.Field("fallback_paths", m_PathFallbacks);
    j.Field("total_ms", m_PathMilliseconds);
    j.EndObject();
    j.Field("player_walk_speed", PlayerWalkSpeed);
    j.Key("roads");
    j.Array();
    for (const auto& road : Roads())
    {
        j.Object();
        j.Key("from");
        WriteJsonPosition(j, road.first);
        j.Key("to");
        WriteJsonPosition(j, road.second);
        j.EndObject();
    }
    j.EndArray();
    j.Key("totals");
    j.Object();
    j.Field("villages", Villages().size());
    j.Field("npcs", npcs.size());
    j.Field("npcs_alive", aliveNpcs);
    j.Field("mobs", mobs.size());
    j.Field("mobs_alive", aliveMobs);
    j.Field("mobs_respawning", mobs.size() - aliveMobs);
    j.Field("loot", loot);
    j.Field("trades", m_Trades);
    j.Field("npc_deaths", m_Kills);
    j.Field("world_stability", m_Stability);
    j.Field("houses", m_Houses.size());
    j.Field("homes_occupied",
            std::count_if(m_Houses.begin(),
                          m_Houses.end(),
                          [](const auto& h)
                          {
                              return h.resident != 0;
                          }));
    j.Field("homes_reserved",
            std::count_if(m_Houses.begin(),
                          m_Houses.end(),
                          [](const auto& h)
                          {
                              return h.reservedBy != 0;
                          }));
    j.Field("letters_pending",
            std::count_if(m_Letters.begin(),
                          m_Letters.end(),
                          [](const auto& l)
                          {
                              return l.state != LetterState::Delivered;
                          }));
    j.Field("letters_delivered", m_DeliveredLetters);
    j.Field("migrations", m_Migrations);
    j.EndObject();
    j.Key("villages");
    j.Array();
    for (const auto& village : Villages())
    {
        int residents = 0, living = 0, present = 0, guards = 0, wanted = 0;
        std::int64_t money = 0, assets = 0;
        double hp = 0, stamina = 0, enlightenment = 0;
        std::array<int, static_cast<int>(NpcJob::Count)> jobs{};
        std::array<int, static_cast<int>(NpcAction::Count)> actions{};
        std::array<int, 4> stock{};
        for (const auto* npc : npcs)
        {
            const auto& s = npc->state;
            const auto p = npc->WorldPosition();
            const bool inside = std::abs(p.x - village.center.x) <= village.radius &&
                                std::abs(p.y - village.center.y) <= village.radius;
            if (inside && s.alive)
            {
                ++present;
                guards += s.job == NpcJob::Guard ? 1 : 0;
                wanted += s.wanted >= 20 ? 1 : 0;
            }
            if (s.villageId != village.id)
            {
                continue;
            }
            ++residents;
            living += s.alive ? 1 : 0;
            money += s.inventory.money;
            assets += Assets(s.inventory, s.villageId);
            hp += s.hp / std::max(1.0f, s.maxHp) * 100;
            stamina += s.stamina;
            enlightenment += s.enlightenment;
            ++jobs[static_cast<int>(s.job)];
            ++actions[static_cast<int>(s.action)];
            if (s.job == NpcJob::Merchant)
            {
                for (int i = 0; i < 4; ++i)
                {
                    stock[i] += s.inventory.items[i];
                }
            }
        }
        int areaMobs = 0, areaAlive = 0;
        for (const auto* mob : mobs)
        {
            if (std::string(NearestVillage(mob->home).id) == village.id)
            {
                ++areaMobs;
                areaAlive += mob->hp > 0 ? 1 : 0;
            }
        }
        const auto& economy = m_VillageEconomies.at(village.id);
        j.Object();
        j.Field("id", village.id);
        j.Field("name", village.name);
        j.Key("position");
        WriteJsonPosition(j, village.center);
        j.Field("radius", village.radius);
        j.Field("residents", residents);
        j.Field("houses",
                std::count_if(m_Houses.begin(),
                              m_Houses.end(),
                              [&](const auto& h)
                              {
                                  return h.villageId == village.id;
                              }));
        j.Field("vacant_homes", Vacancies(village.id));
        j.Field("incoming",
                std::count_if(npcs.begin(),
                              npcs.end(),
                              [&](const auto* n)
                              {
                                  return n->state.migrationTarget == village.id;
                              }));
        j.Field("outgoing",
                std::count_if(npcs.begin(),
                              npcs.end(),
                              [&](const auto* n)
                              {
                                  return n->state.villageId == village.id &&
                                         !n->state.migrationTarget.empty();
                              }));
        j.Key("known_news");
        j.Array();
        const auto board = m_VillageNews.find(village.id);
        if (board != m_VillageNews.end())
        {
            for (const auto& entry : board->second)
            {
                News(j, entry.second, m_Time);
            }
        }
        j.EndArray();
        j.Field("alive", living);
        j.Field("present_npcs", present);
        j.Field("guards_present", guards);
        j.Field("wanted_present", wanted);
        j.Field("security_index", std::clamp(100 - wanted * 18 - (residents - living) * 4, 0, 100));
        j.Field("money", money);
        j.Field("assets", assets);
        j.Field("avg_hp_pct", residents ? hp / residents : 0);
        j.Field("avg_stamina", residents ? stamina / residents : 0);
        j.Field("avg_enlightenment", residents ? enlightenment / residents : 0);
        j.Field("mobs", areaMobs);
        j.Field("mobs_alive", areaAlive);
        j.Field("trades", economy.trades);
        j.Key("jobs");
        j.Object();
        for (int i = 0; i < static_cast<int>(NpcJob::Count); ++i)
        {
            j.Field(Jobs[i], jobs[i]);
        }
        j.EndObject();
        j.Key("actions");
        j.Object();
        for (int i = 0; i < static_cast<int>(NpcAction::Count); ++i)
        {
            j.Field(Actions[i], actions[i]);
        }
        j.EndObject();
        j.Key("prices");
        j.Object();
        for (int i = 0; i < 4; ++i)
        {
            j.Field(Items[i], economy.prices[i]);
        }
        j.EndObject();
        j.Key("market_stock");
        j.Object();
        for (int i = 0; i < 4; ++i)
        {
            j.Field(Items[i], stock[i]);
        }
        j.EndObject();
        j.EndObject();
    }
    j.EndArray();
    j.Key("npcs");
    j.Array();
    for (const auto* npc : npcs)
    {
        const auto& s = npc->state;
        j.Object();
        j.Field("id", std::to_string(npc->Id()));
        j.Field("name", npc->Name());
        j.Field("village_id", s.villageId);
        j.Field("village_name", VillageById(s.villageId).name);
        j.Field("visual_clip", s.visualClip);
        j.Field("animation_time_s", s.animationTime);
        j.Field("appearance_key", s.appearanceKey);
        j.Field("appearance_source_name", s.appearanceSourceName);
        j.Field("home_id", std::to_string(s.homeId));
        j.Field("reserved_home_id", s.reservedHome ? std::to_string(s.reservedHome) : "");
        j.Field("migration_target", s.migrationTarget);
        j.Field("migration_target_name",
                s.migrationTarget.empty() ? "" : VillageById(s.migrationTarget).name);
        j.Field("migration_reason", s.migrationReason);
        j.Field("letter_id", s.letterId ? std::to_string(s.letterId) : "");
        j.Key("known_news");
        j.Array();
        for (const auto& entry : s.knownNews)
        {
            News(j, entry.second, m_Time);
        }
        j.EndArray();
        j.Field("job", JobName(s.job));
        j.Field("job_key", Jobs[static_cast<int>(s.job)]);
        j.Field("faction", s.faction);
        j.Field("alive", s.alive);
        j.Field("hp", s.hp);
        j.Field("max_hp", s.maxHp);
        j.Field("stamina", s.stamina);
        j.Field("money", s.inventory.money);
        j.Field("assets", Assets(s.inventory, s.villageId));
        j.Field("equipment", s.equipment);
        j.Field("skill", s.skill);
        j.Field("enlightenment", s.enlightenment);
        j.Field("faith", s.faith);
        j.Field("relationship", s.relationship);
        j.Field("crime", s.crime);
        j.Field("wanted", s.wanted);
        j.Field("guard_risk", s.guardRisk);
        j.Field("respawn_protection_s", s.respawnGrace);
        j.Field("action", ActionName(s.action));
        j.Field("action_key", Actions[static_cast<int>(s.action)]);
        j.Key("position");
        WriteJsonPosition(j, npc->WorldPosition());
        j.Key("home");
        WriteJsonPosition(j, s.home);
        j.Key("inventory");
        Inventory(j, s.inventory);
        j.Key("target");
        j.Object();
        const auto* target = m_Scene.Find(s.target);
        j.Field("id", s.target ? std::to_string(s.target) : "");
        j.Field("name", s.target == PlayerTarget ? "플레이어" : target ? target->Name() : "");
        j.Field("kind",
                s.target == PlayerTarget ? "player"
                : Npc(s.target)          ? "npc"
                : Animal(s.target)       ? "mob"
                : target                 ? "loot"
                                         : "none");
        j.EndObject();
        j.Key("weights");
        j.Object();
        for (int i = 0; i < 15; ++i)
        {
            j.Field(Weights[i], s.weights[i]);
        }
        j.EndObject();
        j.Key("scores");
        j.Object();
        for (int i = 0; i < static_cast<int>(NpcAction::Count); ++i)
        {
            j.Field(Actions[i], s.scores[i]);
        }
        j.EndObject();
        j.EndObject();
    }
    j.EndArray();
    j.Key("houses");
    j.Array();
    for (const auto& house : m_Houses)
    {
        j.Object();
        j.Field("id", std::to_string(house.id));
        j.Field("village_id", house.villageId);
        j.Field("resident_id", house.resident ? std::to_string(house.resident) : "");
        j.Field("reserved_by", house.reservedBy ? std::to_string(house.reservedBy) : "");
        const auto* owner = Npc(house.resident ? house.resident : house.reservedBy);
        j.Field("owner_name", owner ? owner->Name() : "");
        j.Key("position");
        WriteJsonPosition(j, house.position);
        j.Key("entrance");
        WriteJsonPosition(j, house.entrance);
        j.EndObject();
    }
    j.EndArray();
    j.Key("letters");
    j.Array();
    for (const auto& letter : m_Letters)
    {
        j.Object();
        j.Field("id", std::to_string(letter.id));
        j.Field("from", letter.from);
        j.Field("to", letter.to);
        j.Field("carrier_id", letter.carrier ? std::to_string(letter.carrier) : "");
        const auto* courier = Npc(letter.carrier);
        j.Field("carrier_name", courier ? courier->Name() : "");
        j.Field("state",
                letter.state == LetterState::Queued    ? "queued"
                : letter.state == LetterState::Carried ? "carried"
                                                       : "delivered");
        j.Field("elapsed_s",
                (letter.state == LetterState::Delivered ? letter.deliveredAt : m_Time) -
                    letter.createdAt);
        j.Key("news");
        News(j, letter.news, m_Time);
        j.EndObject();
    }
    j.EndArray();
    j.Key("mobs");
    j.Array();
    for (const auto* mob : mobs)
    {
        j.Object();
        j.Field("id", std::to_string(mob->Id()));
        j.Field("name", mob->Name());
        j.Field("kind", mob->species);
        j.Field("model_role", mob->species);
        j.Field("visual_clip", mob->visualClip);
        j.Field("animation_time_s", mob->animationTime);
        j.Field("village_id", NearestVillage(mob->home).id);
        j.Field("hp", mob->hp);
        j.Field("max_hp", mob->spirit ? 75 : 45);
        j.Field("alive", mob->hp > 0);
        j.Field("respawn_s", mob->hp > 0 ? 0.0f : std::max(0.0f, mob->respawnTimer));
        j.Key("position");
        WriteJsonPosition(j, mob->WorldPosition());
        j.Key("home");
        WriteJsonPosition(j, mob->home);
        j.EndObject();
    }
    j.EndArray();
    j.Key("player");
    j.Object();
    j.Field("present", m_PlayerPresent);
    j.Field("auto_attack", m_AutoAttack);
    j.Field("attack_active", m_AutoAttack && m_PlayerCanAttack && m_PlayerPresent && !PlayerDead());
    j.Field("bow_range", BowRange());
    j.Field("bow_cooldown_s", BowCooldown());
    j.Field("bow_target_id", m_BowTarget ? std::to_string(m_BowTarget) : "");
    j.Field("arrows", m_Scene.Actors<WorldArrowActor>().size());
    j.Field("hp", m_PlayerHp);
    j.Field("max_hp", m_PlayerMaxHp);
    j.Field("money", m_PlayerInventory.money);
    j.Field("wanted", m_PlayerWanted);
    j.Field("nearest_village_id", NearestVillage(m_Player).id);
    j.Key("position");
    WriteJsonPosition(j, m_Player);
    j.EndObject();
    j.Key("events");
    j.Array();
    for (const auto& event : m_Events)
    {
        j.String(event);
    }
    j.EndArray();
    j.EndObject();
    return j.Finish();
}
