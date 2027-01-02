#include "Test.h"
#include "Anims.h"
#include <cstring>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <set>
#include <sys/stat.h>
#include <memory>
#include <vector>

#include "Actions.h"
#include "Data.h"
#include "common/lib/util/Util.h"
#include "shared/game/Game.h"
#include "shared/game/Script.h"

namespace coop::cheattest {

namespace {

using cheatm::Act;
using cheatm::Toggle;
using game::Cmd;

// UNCHECKED: it ran and the game went on, but only the eye can tell whether it did its work
enum Verdict { OK, FAIL, UNCHECKED, SKIPPED };
const char* const kVerdicts[] = {"OK", "FAIL", "UNCHECKED (ran, look yourself)", "SKIPPED"};

struct Step {
    std::string name;
    int wait;  // ms between the run and the look
    std::function<void(int)> run;
    std::function<Verdict(int)> look;
    bool full = false;  // never hurried: there is something to see, or time itself is tested
};

std::vector<Step> g_steps;
size_t g_at = 0;
bool g_running = false, g_ran = false;
bool g_again = false;  // the step failed its first look
uint64_t g_since = 0, g_doneMs = 0;
int g_count[4] = {};
std::string g_done;
FILE* g_log = nullptr;
std::set<std::string> g_passed;  // seen to work once: not run again

std::string PassedPath() { return cheatm::Dir() + "cheatmenu_passed.txt"; }

// the names of the lines that start with `mark` (all of them when empty)
void Read(const std::string& path, const std::string& mark) {
    FILE* f = fopen(path.c_str(), "r");
    if (!f) return;
    char buf[256];
    while (fgets(buf, sizeof buf, f)) {
        std::string line = buf;
        while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) line.pop_back();
        if (!line.empty() && line.compare(0, mark.size(), mark) == 0) g_passed.insert(line.substr(mark.size()));
    }
    fclose(f);
}

// the list of the passed, from its file and from the last run's log (an older build's, which kept no list)
void LoadPassed() {
    g_passed.clear();
    Read(PassedPath(), "");
    Read(cheatm::Dir() + "cheatmenu_test.log", "    OK: ");
    if (FILE* f = fopen(PassedPath().c_str(), "w")) {
        for (const std::string& name : g_passed) fprintf(f, "%s\n", name.c_str());
        fclose(f);
        chmod(PassedPath().c_str(), 0664);
    }
}

// drops the passed steps; those that only set the scene for others stay
size_t DropPassed();

// what was, put back at the end
struct {
    float x, y, z, heading;
    int money, wanted, hour, minute, model;
    bool on[(int)Toggle::COUNT];
} g_was;

int g_car = -1, g_money = 0;
bool g_done_ok = false;

void Write(const std::string& line) {
    if (!g_log) return;
    fputs((line + "\n").c_str(), g_log);
    fflush(g_log);  // a crash leaves the step's name in the file
}

void* Me() {
    static auto find = game::Fn<void* (*)(int)>("_Z13FindPlayerPedi");
    return find ? find(-1) : nullptr;
}
int Model() { return Me() ? game::Field<int16_t>(Me(), 0x32) : -1; }
int Money() {
    int32_t v = 0;
    Cmd(0x010B).I(0).Out(&v).Run();  // STORE_SCORE
    return v;
}
int Wanted() {
    int32_t v = 0;
    Cmd(0x01C0).I(0).Out(&v).Run();  // STORE_WANTED_LEVEL
    return v;
}
int Hour() {
    int32_t h = -1, m = 0;
    Cmd(0x00BF).Out(&h).Out(&m).Run();
    return h;
}
int Clock() {
    int32_t h = 0, m = 0;
    Cmd(0x00BF).Out(&h).Out(&m).Run();
    return h * 60 + m;
}
int Health(int ped) {
    int32_t v = 0;
    Cmd(0x0226).I(ped).Out(&v).Run();  // GET_CHAR_HEALTH
    return v;
}
float Speed(int car) {
    float v = -1;
    Cmd(0x02E3).I(car).Out(&v).Run();  // GET_CAR_SPEED
    return v;
}
void At(int ped, float& x, float& y, float& z) { Cmd(0x00A0).I(ped).Out(&x).Out(&y).Out(&z).Run(); }
bool Near(int ped, float x, float y) {
    float px = 0, py = 0, pz = 0;
    At(ped, px, py, pz);
    return std::hypot(px - x, py - y) < 40.0f;
}
void Set(Toggle t, bool on) {
    if (cheatm::On((int)t) != on) cheatm::Flip((int)t);
}
// out of the test's vehicle and the vehicle gone
void Clear(int ped) {
    if (g_car < 0) return;
    if (cheatm::Car(ped)) {
        float x = 0, y = 0, z = 0;
        At(ped, x, y, z);
        Cmd(0x0362).I(ped).F(x + 3.0f).F(y).F(z).Run();  // WARP_CHAR_FROM_CAR_TO_COORD
    }
    static auto vehicle = game::Fn<uint8_t* (*)(int)>("_ZN6CPools10GetVehicleEi");
    uint8_t* v = vehicle ? vehicle(g_car) : nullptr;
    int model = v ? game::Field<int16_t>(v, 0x32) : 0;
    bool train = model == 449 || model == 537 || model == 538;
    if (Cmd(0x056E).I(g_car).Run()) Cmd(train ? 0x07BD : 0x00A6).I(g_car).Run();  // DELETE_MISSION_TRAIN / DELETE_CAR
    g_car = -1;
}
void Back(int ped) { cheatm::RunNow(ped, Act::TELEPORT, 0, g_was.x, g_was.y, g_was.z); }

void Add(std::string name, int wait, std::function<void(int)> run, std::function<Verdict(int)> look) {
    g_steps.push_back({std::move(name), wait, std::move(run), std::move(look)});
}
// an action whose own answer and a look at the game tell
void Action(std::string name, Act act, int value, int wait, std::function<bool(int)> good) {
    Add(std::move(name), wait, [=](int ped) { g_done_ok = cheatm::RunNow(ped, act, value); },
        [=](int ped) { return !g_done_ok ? FAIL : !good ? UNCHECKED : good(ped) ? OK : FAIL; });
}

void Build() {
    g_steps.clear();
    Add("Full health", 300, [](int ped) { Cmd(0x0223).I(ped).I(50).Run(); cheatm::RunNow(ped, Act::HEAL); },
        [](int ped) { return Health(ped) > 50 ? OK : FAIL; });
    Action("Full armour", Act::ARMOUR, 0, 300, [](int ped) {
        int32_t v = 0;
        Cmd(0x04DD).I(ped).Out(&v).Run();  // GET_CHAR_ARMOUR
        return v > 0;
    });
    for (int sum : {10000, 1000000})
        Add("+ $" + std::to_string(sum), 300, [sum](int ped) { g_money = Money(); cheatm::RunNow(ped, Act::MONEY, sum); },
            [sum](int ped) {
                bool good = Money() - g_money == sum;
                if (good) cheatm::RunNow(ped, Act::MONEY, -sum);
                return good ? OK : FAIL;
            });
    for (int stars : {1, 3, 6})
        Action(std::to_string(stars) + " star", Act::SET_WANTED, stars, 300, [stars](int) { return Wanted() == stars; });
    Action("Clear wanted", Act::CLEAR_WANTED, 0, 300, [](int) { return Wanted() == 0; });
    Add("Never wanted", 600, [](int) { Set(Toggle::NEVER_WANTED, true); }, [](int) {
        Cmd(0x010D).I(0).I(3).Run();
        bool good = Wanted() == 0;
        Set(Toggle::NEVER_WANTED, false);
        return good ? OK : FAIL;
    });
    g_steps.back().full = true;

    const struct { const char* name; Toggle t; } switches[] = {
        {"Never tired", Toggle::NO_TIRED},        {"Fast reload", Toggle::FAST_RELOAD},
        {"Invisible", Toggle::INVISIBLE},         {"Police ignore me", Toggle::POLICE_IGNORE},
        {"Everyone ignores me", Toggle::ALL_IGNORE},
        {"Darkness filter", Toggle::DARKNESS},    {"Night vision", Toggle::NIGHT_VISION},
        {"Thermal vision", Toggle::THERMAL},      {"Keep stuff", Toggle::KEEP_STUFF}};
    for (auto& s : switches) {
        Toggle t = s.t;
        Add(s.name, 700, [t](int) { Set(t, true); }, [t](int) { Set(t, false); return UNCHECKED; });
    }
    const struct { const char* name; int flag; } flags[] = {
        {"Infinite ammo", 72},       {"Infinite oxygen", 62},   {"Mega jump", 60},          {"Mega punch", 67},
        {"BMX mega jump", 49},       {"Never hungry", 68},      {"Bounty on me", 15},       {"Cars fly", 48},
        {"Boats fly", 35},           {"Drive on water", 34},    {"Aim while driving", 73},  {"All cars have nitro", 53},
        {"Taxis have nitro", 91},    {"Aggressive drivers", 31}, {"Cars float away", 54},   {"Green lights", 30},
        {"Perfect handling", 28},    {"Tank mode", 52},         {"Only wheels visible", 27}, {"Faster clock", 11},
        {"Less traffic", 74},        {"Riot", 69},              {"Peds mayhem", 14},        {"Everyone armed", 16},
        {"Peds have rockets", 40},   {"Gangs everywhere", 42},  {"Gangs control", 43},      {"Elvis everywhere", 39},
        {"Max sex appeal", 80},      {"Slut magnet", 45}};
    for (auto& f : flags) {
        int id = cheatm::kFlag + f.flag;
        auto before = std::make_shared<bool>(false);
        Add(f.name, 400, [id, before](int) { *before = cheatm::On(id); if (!*before) cheatm::Flip(id); },
            [id, before](int) {
                bool stayed = cheatm::On(id);
                if (stayed && !*before) cheatm::Flip(id);
                return stayed ? UNCHECKED : FAIL;
            });
    }

    for (const auto& w : cheatm::kWeapons) {
        int type = w.type;
        Action(w.name, Act::WEAPON, type, 300, [type](int ped) { return Cmd(0x0491).I(ped).I(type).Run(); });
    }
    Add("Remove all weapons", 0, [](int) {}, [](int) { return SKIPPED; });

    const struct { const char* name; float x, y, z; } places[] = {
        {"Grove Street", 2495.0f, -1685.0f, 13.5f},      {"Los Santos Airport", 1685.0f, -2240.0f, 13.6f},
        {"Santa Maria Beach", 370.0f, -1800.0f, 7.0f},   {"Pershing Square", 1480.0f, -1740.0f, 13.6f},
        {"Mount Chiliad", -2321.0f, -1636.0f, 484.0f},   {"San Fierro Garage", -2026.0f, 156.0f, 29.0f},
        {"San Fierro Airport", -1420.0f, -290.0f, 14.2f}, {"Las Venturas Strip", 2027.0f, 1545.0f, 10.8f},
        {"Las Venturas Airport", 1680.0f, 1448.0f, 10.8f}, {"Area 69", 215.0f, 1903.0f, 17.7f}};
    // Area 69 and the airports give stars
    Add("Teleport tests (never wanted on)", 300, [](int) { Set(Toggle::NEVER_WANTED, true); }, [](int) { return SKIPPED; });
    for (auto& p : places) {
        float x = p.x, y = p.y, z = p.z;
        Add(std::string("Teleport: ") + p.name, 2500, [x, y, z](int ped) { cheatm::RunNow(ped, Act::TELEPORT, 0, x, y, z); },
            [x, y](int ped) {
                if (Near(ped, x, y)) return OK;
                float px = 0, py = 0, pz = 0;
                At(ped, px, py, pz);  // where the player is instead, for the report
                Write("    at " + std::to_string((int)px) + " " + std::to_string((int)py) + " " + std::to_string((int)pz));
                return FAIL;
            });
    }
    Add("To map marker", 3000, [](int ped) { g_done_ok = cheatm::RunNow(ped, Act::TP_MARKER); },
        [](int) { return g_done_ok ? UNCHECKED : SKIPPED; });
    Add("Back to the start", 2500, Back, [](int ped) { return Near(ped, g_was.x, g_was.y) ? OK : FAIL; });
    Add("Teleport tests done", 300, [](int) { Set(Toggle::NEVER_WANTED, false); }, [](int) { return SKIPPED; });
    Action("Save place", Act::SAVE_PLACE, 9, 300, [](int) { return true; });
    Action("Go to saved place", Act::LOAD_PLACE, 9, 1500, [](int ped) { return Near(ped, g_was.x, g_was.y); });

    for (int hour : {8, 12, 19, 0})
        Action("Time " + std::to_string(hour), Act::SET_HOUR, hour, 300, [hour](int) { return Hour() == hour; });
    Add("Freeze clock", 2500, [](int) {
        Set(Toggle::FREEZE_CLOCK, true);
        g_money = Clock();
    }, [](int) {
        bool good = Clock() == g_money;
        Set(Toggle::FREEZE_CLOCK, false);
        return good ? OK : FAIL;
    });
    g_steps.back().full = true;
    for (int w : {1, 4, 8, 9, 19}) Action("Weather " + std::to_string(w), Act::WEATHER, w, 800, nullptr);
    Action("Release weather", Act::WEATHER_FREE, 0, 300, nullptr);
    for (int speed : {50, 150, 100})
        Action("Game speed " + std::to_string(speed) + "%", Act::GAME_SPEED, speed, 500, [speed](int) {
            static auto* scale = (const float*)game::Addr("_ZN6CTimer13ms_fTimeScaleE");
            return scale && std::fabs(*scale - speed / 100.0f) < 0.01f;
        });
    for (int d : {0, 100}) {
        Action("Traffic " + std::to_string(d) + "%", Act::CAR_DENSITY, d, 300, nullptr);
        Action("Pedestrians " + std::to_string(d) + "%", Act::PED_DENSITY, d, 300, nullptr);
    }

    for (const auto& group : cheatm::kGroups)
        for (int i = 0; i < group.count; ++i) {
            int model = group.list[i].id;
            if (model == 569 || model == 570 || model == 590) continue;  // carriages come with their train
            Add(std::string("Spawn ") + group.list[i].name + " (" + std::to_string(model) + ")", 500,
                [model](int ped) {
                    bool grounded = cheatm::On((int)Toggle::SPAWN_GROUNDED);  // nobody left in the air
                    Set(Toggle::SPAWN_GROUNDED, true);
                    cheatm::RunNow(ped, Act::SPAWN, model);
                    Set(Toggle::SPAWN_GROUNDED, grounded);
                }, [](int ped) {
                    g_car = cheatm::Car(ped);
                    bool good = g_car != 0;
                    if (!good) g_car = -1;
                    Clear(ped);
                    return good ? OK : FAIL;
                });
        }

    // the vehicle's features, on an Elegy: it takes nitro, hydraulics and paintjobs
    Add("Spawn for the vehicle tests", 1000, [](int ped) { cheatm::RunNow(ped, Act::SPAWN, 562); }, [](int ped) {
        g_car = cheatm::Car(ped);
        if (!g_car) g_car = -1;
        return g_car >= 0 ? OK : FAIL;
    });
    auto car = [](std::string name, int wait, std::function<void(int)> run, std::function<Verdict(int)> look) {
        Add(std::move(name), wait, [run](int ped) { if (g_car >= 0) run(ped); },
            [look](int ped) { return g_car >= 0 ? look(ped) : SKIPPED; });
    };
    car("Repair vehicle", 300, [](int ped) { Cmd(0x0224).I(g_car).I(500).Run(); cheatm::RunNow(ped, Act::FIX_CAR); },
        [](int) {
            int32_t v = 0;
            Cmd(0x0227).I(g_car).Out(&v).Run();  // GET_CAR_HEALTH
            return v >= 990 ? OK : FAIL;
        });
    car("Speed boost", 100, [](int ped) { cheatm::RunNow(ped, Act::BOOST_CAR); }, [](int) { return Speed(g_car) > 10 ? OK : FAIL; });
    car("Instant stop", 200, [](int ped) { cheatm::RunNow(ped, Act::STOP_CAR); }, [](int) { return Speed(g_car) < 5 ? OK : FAIL; });
    for (int colour : {0, 1, 3, 6, 7})
        car("Paint " + std::to_string(colour), 300, [colour](int ped) { cheatm::RunNow(ped, Act::PAINT, colour); }, [colour](int) {
            int32_t a = -1, b = -1;
            Cmd(0x03F3).I(g_car).Out(&a).Out(&b).Run();  // GET_CAR_COLOURS
            return a == colour ? OK : FAIL;
        });
    auto plain = [&](const char* name, Act act, int value) {
        car(name, 800, [act, value](int ped) { g_done_ok = cheatm::RunNow(ped, act, value); },
            [](int) { return g_done_ok ? UNCHECKED : FAIL; });
        g_steps.back().full = true;
    };
    plain("Random paint", Act::PAINT_RANDOM, 0);
    car("Nitro x10", 800, [](int ped) { cheatm::RunNow(ped, Act::NITRO); }, [](int) {
        static auto vehicle = game::Fn<uint8_t* (*)(int)>("_ZN6CPools10GetVehicleEi");
        uint8_t* v = vehicle ? vehicle(g_car) : nullptr;
        if (!v) return UNCHECKED;
        for (int i = 0; i < 15; ++i)  // CVehicle's upgrades, as the co-op mod reads them
            if (game::Field<int16_t>(v, 0x57A + 2 * i) == 1010) return OK;
        return FAIL;
    });
    car("Hydraulics", 800, [](int ped) { cheatm::RunNow(ped, Act::HYDRAULICS); },
        [](int) { return Cmd(0x0803).I(g_car).Run() ? OK : FAIL; });
    for (int job : {0, 1, 2})
        car("Paintjob " + std::to_string(job + 1), 1200, [job](int ped) { cheatm::RunNow(ped, Act::PAINTJOB, job); }, [job](int) {
            int32_t now = -1;
            Cmd(0x0988).I(g_car).Out(&now).Run();  // GET_CURRENT_VEHICLE_PAINTJOB
            return now == job ? OK : FAIL;
        });
    plain("Open doors", Act::DOORS_OPEN, 0);
    plain("Close doors", Act::DOORS_CLOSE, 0);
    plain("Flip upright", Act::FLIP_CAR, 0);
    plain("Neon", Act::NEON, 0x2060FF);
    plain("Neon pulsing", Act::NEON, cheatm::kNeonPulse);
    plain("Neon rainbow", Act::NEON, cheatm::kNeonRainbow);
    plain("Neon off", Act::NEON, 0);
    plain("Lights on", Act::LIGHTS, 2);
    plain("Lights normal", Act::LIGHTS, 0);
    plain("Siren on", Act::SIREN, 1);
    plain("Siren off", Act::SIREN, 0);
    plain("Unlock doors", Act::DOOR_LOCK, 1);
    car("Handling: drag setting", 700, [](int ped) { cheatm::RunNow(ped, Act::HANDLING_PRESET, (int)cheatm::Preset::DRAG); },
        [](int ped) { cheatm::RunNow(ped, Act::HANDLING_PRESET, (int)cheatm::Preset::RESET); return UNCHECKED; });
    car("Indestructible vehicle", 700, [](int) { Set(Toggle::TOUGH_CAR, true); },
        [](int) { Set(Toggle::TOUGH_CAR, false); return UNCHECKED; });
    Add("Remove the test vehicle", 500, Clear, [](int ped) { return cheatm::Car(ped) ? FAIL : OK; });

    for (const auto& k : cheatm::kSkins) {
        int skin = k.id;
        if (skin)
            Action(std::string("Skin ") + k.name, Act::SKIN, skin, 700, [skin](int) { return Model() == (skin >= 269 && skin <= 271 ? 298 : skin); });
    }
    Action("Skin CJ", Act::SKIN, 0, 1000, [](int) { return Model() == 0; });
    for (const char* wanted : {"dnce_M_a", "dnk_stndM_loop"})
        for (int i = 0; i < (int)std::size(cheatm::kAnims); ++i)
            if (!strcmp(cheatm::kAnims[i].name, wanted)) {
                Action(std::string("Animation ") + wanted, Act::ANIM, i, 1500, nullptr);
                g_steps.back().full = true;
                break;
            }
    Action("Stop animation", Act::ANIM_STOP, 0, 500, nullptr);
    Add("Jetpack", 1500, [](int ped) { g_done_ok = cheatm::RunNow(ped, Act::JETPACK); },
        [](int) { return g_done_ok ? UNCHECKED : FAIL; });
    Add("Take the jetpack off", 500, [](int ped) {
        float x = 0, y = 0, z = 0;
        At(ped, x, y, z);
        Cmd(0x00A1).I(ped).F(x).F(y).F(z).Run();  // SET_CHAR_COORDINATES: ends the task
    }, [](int) { return UNCHECKED; });
    Add("Invincible", 500, [](int) {}, [](int) { return UNCHECKED; });  // on all through the test
}

size_t DropPassed() {
    const std::set<std::string> needed = {"Spawn for the vehicle tests", "Remove the test vehicle", "Back to the start"};
    size_t before = g_steps.size();
    std::vector<Step> left;
    for (Step& s : g_steps)
        if (needed.count(s.name) || !g_passed.count(s.name)) left.push_back(std::move(s));
    g_steps = std::move(left);
    return before - g_steps.size();
}

void Finish(int ped, const char* how) {
    if (ped) {
        Clear(ped);
        Back(ped);
        if (Model() != g_was.model) cheatm::RunNow(ped, Act::SKIN, g_was.model);
        Cmd(0x00C0).I(g_was.hour).I(g_was.minute).Run();
        cheatm::RunNow(ped, Act::WEATHER_FREE);
        cheatm::RunNow(ped, Act::GAME_SPEED, 100);
        cheatm::RunNow(ped, Act::CAR_DENSITY, 100);
        cheatm::RunNow(ped, Act::PED_DENSITY, 100);
        cheatm::RunNow(ped, Act::NEON, 0);
        Cmd(0x010D).I(0).I(g_was.wanted).Run();
        for (int i = 0; i < (int)Toggle::COUNT; ++i) Set((Toggle)i, g_was.on[i]);
    }
    g_done = std::string(how) + ": " + std::to_string(g_count[OK]) + " OK, " + std::to_string(g_count[FAIL]) + " FAIL, " +
             std::to_string(g_count[UNCHECKED]) + " unchecked, " + std::to_string(g_count[SKIPPED]) + " skipped";
    g_doneMs = NowMs();
    Write("== " + g_done);
    if (g_log) fclose(g_log), g_log = nullptr;
    g_running = false;
}

}  // namespace

void Start() {
    int ped = cheatm::Player();
    g_doneMs = NowMs();
    if (!ped || cheatm::Car(ped) || game::PlayerArea(Me()) != 0) {
        g_done = "Test: stand outside, on foot, then try again";
        return;
    }
    LoadPassed();  // before the last run's log is written over
    g_log = fopen((cheatm::Dir() + "cheatmenu_test.log").c_str(), "w");
    if (!g_log) {
        g_done = "Test: the log could not be written";
        return;
    }
    chmod((cheatm::Dir() + "cheatmenu_test.log").c_str(), 0664);
    At(ped, g_was.x, g_was.y, g_was.z);
    int32_t h = 12, m = 0;
    Cmd(0x00BF).Out(&h).Out(&m).Run();
    g_was.hour = h, g_was.minute = m;
    g_was.wanted = Wanted();
    g_was.model = Model();
    for (int i = 0; i < (int)Toggle::COUNT; ++i) g_was.on[i] = cheatm::On(i);
    Set(Toggle::GOD, true);  // a fall or a riot does not end the test
    for (int& c : g_count) c = 0;
    Build();
    size_t passed = DropPassed();
    g_at = 0, g_ran = false, g_again = false, g_car = -1, g_running = true;
    Write("Cheat-M 0.3.6.1, test of " + std::to_string(g_steps.size()) + " steps, " + std::to_string(passed) +
          " passed before and left out (delete cheatmenu_passed.txt to run all)");
    Write("OK: seen to work. UNCHECKED: ran, only the eye can tell. A RUN line with no result: the game stopped there.");
}

void Stop() {
    if (g_running) Finish(cheatm::Player(), "Test stopped");
}

bool Running() { return g_running; }

std::string Status() {
    if (g_running && g_at < g_steps.size())
        return "Testing " + std::to_string(g_at + 1) + "/" + std::to_string(g_steps.size()) + ": " + g_steps[g_at].name;
    return NowMs() - g_doneMs < 8000 ? g_done : std::string();
}

void Update() {
    if (!g_running) return;
    int ped = cheatm::Player();
    if (!ped || !cheatm::Blocked().empty()) {
        Finish(ped, "Test ended early");
        return;
    }
    if (g_at >= g_steps.size()) {
        Finish(ped, "Test finished");
        return;
    }
    Step& step = g_steps[g_at];
    if (!g_ran) {
        Write("RUN " + step.name);
        g_done_ok = false;
        step.run(ped);
        g_since = NowMs();
        g_ran = true;
        return;
    }
    // a short wait first; one that fails is looked at again after its whole wait before it is called a fail
    uint64_t waited = NowMs() - g_since;
    int quick = step.full ? step.wait : step.wait * 2 / 5;
    if (waited < (uint64_t)(g_again ? quick + step.wait : quick)) return;
    Verdict v = step.look(ped);
    if (v == FAIL && !g_again) {
        g_again = true;
        return;
    }
    g_again = false;
    ++g_count[v];
    std::string why = v == FAIL && *cheatm::Why() ? std::string(" - ") + cheatm::Why() : std::string();
    Write("    " + std::string(kVerdicts[v]) + ": " + step.name + why);
    if (v == OK && g_passed.insert(step.name).second)
        if (FILE* f = fopen(PassedPath().c_str(), "a")) {
            fprintf(f, "%s\n", step.name.c_str());
            fclose(f);
        }
    ++g_at, g_ran = false;
}

}  // namespace coop::cheattest
