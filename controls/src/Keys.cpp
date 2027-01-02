// Each hook answers for the first pad while its key is held and leaves the question to the game otherwise, so the touch
// buttons keep working. A pad whose controls a script holds (CPad::DisablePlayerControls, 0x110) is not answered.
#include "Keys.h"

#include <atomic>
#include <cstdio>
#include <mutex>

namespace keys {
namespace {

enum Act : int {
    FWD, BACK, LEFT, RIGHT, SPRINT, JUMP, WALK, CROUCH, ENTER, FIRE, AIM, PREVW, NEXTW, BEHIND, YES, NO, CAMERA, ACTION,
    ZOOMIN, ZOOMOUT, GROUPF, GROUPB,
    V_FIRE, V_FIRE2, ACCEL, BRAKE, STEERL, STEERR, STEERF, STEERB, HANDBRAKE, HORN, LOOKL, LOOKR, TRIPSKIP, RADIONEXT,
    RADIOPREV, TRACKSKIP, SUBMISSION, MOUSELOOK, SPECL, SPECR, SPECU, SPECD, ACTS
};
static_assert(ACTS <= 64, "one bit each");
constexpr uint64_t Bit(int a) { return 1ull << a; }

struct Row {
    const char* title;
    Act act;
    int def[kSlots];
};

// Android key codes: A-Z 29-54, 0-9 7-16, numpad 0-9 144-153
const Row kFoot[] = {
    {"FIRE", FIRE, {144, 113, LMB}},
    {"NEXT WEAPON/TARGET", NEXTW, {33, 160, WHEEL_DOWN}},
    {"PREVIOUS WEAPON/TARGET", PREVW, {45, 158, WHEEL_UP}},
    {"GROUP CTRL FORWARD", GROUPF, {35}},
    {"GROUP CTRL BACK", GROUPB, {36}},
    {"CONVERSATION - NO", NO, {42}},
    {"CONVERSATION - YES", YES, {53}},
    {"FORWARD", FWD, {19, 51}},
    {"BACKWARDS", BACK, {20, 47}},
    {"LEFT", LEFT, {21, 29}},
    {"RIGHT", RIGHT, {22, 32}},
    {"ZOOM IN", ZOOMIN, {52, 92, WHEEL_UP}},
    {"ZOOM OUT", ZOOMOUT, {54, 93, WHEEL_DOWN}},
    {"ENTER+EXIT", ENTER, {34, 66}},
    {"CHANGE CAMERA", CAMERA, {50, 122}},
    {"JUMP", JUMP, {59, 114}},
    {"SPRINT", SPRINT, {62}},
    {"AIM WEAPON", AIM, {112, 115, RMB}},
    {"CROUCH", CROUCH, {31}},
    {"ACTION", ACTION, {61}},
    {"WALK", WALK, {57}},
    {"LOOK BEHIND", BEHIND, {145, MMB}},
};
const Row kCar[] = {
    {"FIRE", V_FIRE, {114, 57, LMB}},
    {"SECONDARY FIRE", V_FIRE2, {113, 144}},
    {"ACCELERATE", ACCEL, {51}},
    {"BRAKE/REVERSE", BRAKE, {47}},
    {"LEFT", STEERL, {29, 21}},
    {"RIGHT", STEERR, {32, 22}},
    {"STEER FORWARD/DOWN", STEERF, {19}},
    {"STEER BACK/UP", STEERB, {20}},
    {"ENTER+EXIT", ENTER, {34, 66}},
    {"TRIP SKIP", TRIPSKIP, {53}},
    {"NEXT RADIO STATION", RADIONEXT, {124, 11, WHEEL_UP}},
    {"PREVIOUS RADIO STATION", RADIOPREV, {112, 46, WHEEL_DOWN}},
    {"USER TRACK SKIP", TRACKSKIP, {135}},
    {"HORN", HORN, {115, 36}},
    {"SUB-MISSION", SUBMISSION, {9, 157}},
    {"CHANGE CAMERA", CAMERA, {50, 122}},
    {"HANDBRAKE", HANDBRAKE, {62, 114}},
    {"LOOK BEHIND", BEHIND, {MMB}},
    {"MOUSE LOOK", MOUSELOOK, {RMB}},
    {"LOOK LEFT", LOOKL, {45}},
    {"LOOK RIGHT", LOOKR, {33}},
    {"SPECIAL CTRL LEFT", SPECL, {148}},
    {"SPECIAL CTRL RIGHT", SPECR, {150}},
    {"SPECIAL CTRL UP", SPECU, {152, 112}},
    {"SPECIAL CTRL DOWN", SPECD, {146, 123}},
};
constexpr int kFootRows = sizeof kFoot / sizeof kFoot[0], kCarRows = sizeof kCar / sizeof kCar[0];
constexpr int kMaxRows = kCarRows > kFootRows ? kCarRows : kFootRows;
const Row* Rows(int page) { return page ? kCar : kFoot; }

std::mutex g_mutex;
int g_bind[2][kMaxRows][kSlots];
std::string g_file;
bool g_down[256] = {};
bool g_tappedKey[256] = {};  // pressed since the last frame, if only for a moment
int g_buttons = 0, g_tappedButtons = 0, g_wheelUp = 0, g_wheelDown = 0;

std::atomic<uint64_t> g_now{0}, g_just{0};  // this frame's
std::atomic<bool> g_skip{false};
std::atomic<int> g_radio{0};
std::atomic<int> g_stickX{0}, g_stickY{0};
std::atomic<int> g_walkAsked{0}, g_driveAsked{0}, g_aimAsked{0};
void* (*g_getPad)(int) = nullptr;

bool Mine(void* pad) { return pad && g_getPad && pad == g_getPad(0) && *(uint16_t*)((uint8_t*)pad + 0x110) == 0; }
bool Free() { return g_getPad && Mine(g_getPad(0)); }
bool Held(void* pad, Act a) { return (g_now & Bit(a)) && Mine(pad); }
bool Just(void* pad, Act a) { return (g_just & Bit(a)) && Mine(pad); }
int Axis(void* pad, bool minus, bool plus) {
    int v = (plus ? 128 : 0) - (minus ? 128 : 0);
    return Held(pad, WALK) ? v * 2 / 5 : v;
}

#define ORIG(name, ret, ...) ret (*o_##name)(__VA_ARGS__) = nullptr

ORIG(walkLR, int16_t, void*);
int16_t H_walkLR(void* p) {
    ++g_walkAsked;
    int v = Axis(p, Held(p, LEFT), Held(p, RIGHT));
    return v ? v : o_walkLR(p);
}
ORIG(walkUD, int16_t, void*);
int16_t H_walkUD(void* p) {
    int v = Axis(p, Held(p, FWD), Held(p, BACK));  // forward is negative
    return v ? v : o_walkUD(p);
}
ORIG(steerLR, int16_t, void*);
int16_t H_steerLR(void* p) {
    ++g_driveAsked;
    int v = (Held(p, STEERR) ? 128 : 0) - (Held(p, STEERL) ? 128 : 0);
    if (!v && Mine(p)) v = g_stickX;
    return v ? v : o_steerLR(p);
}
ORIG(steerUD, int16_t, void*);
int16_t H_steerUD(void* p) {
    int v = (Held(p, STEERB) ? 128 : 0) - (Held(p, STEERF) ? 128 : 0);
    if (!v && Mine(p)) v = g_stickY;
    return v ? v : o_steerUD(p);
}
ORIG(accelerate, int, void*);
int H_accelerate(void* p) { return Held(p, ACCEL) ? 255 : o_accelerate(p); }
ORIG(brake, int, void*);
int H_brake(void* p) { return Held(p, BRAKE) ? 255 : o_brake(p); }
ORIG(carFire, int, void*, bool, bool);
int H_carFire(void* p, bool a, bool b) { return Held(p, V_FIRE) ? 1 : o_carFire(p, a, b); }
ORIG(gunUD, int16_t, void*, bool, void*, float, bool);
int16_t H_gunUD(void* p, bool a, void* car, float f, bool b) {
    int v = (Held(p, SPECD) ? 128 : 0) - (Held(p, SPECU) ? 128 : 0);
    return v ? v : o_gunUD(p, a, car, f, b);
}
ORIG(gunLR, int16_t, void*, bool, bool);
int16_t H_gunLR(void* p, bool a, bool b) {
    int v = (Held(p, SPECR) ? 128 : 0) - (Held(p, SPECL) ? 128 : 0);
    return v ? v : o_gunLR(p, a, b);
}

ORIG(sprint, bool, void*, int);
bool H_sprint(void* p, int t) { return Held(p, SPRINT) || o_sprint(p, t); }
ORIG(duckDown, bool, void*, void*);
bool H_duckDown(void* p, void* ped) { return Just(p, CROUCH) || o_duckDown(p, ped); }
ORIG(target, bool, void*, bool);
bool H_target(void* p, bool b) {
    ++g_aimAsked;
    return Held(p, AIM) || o_target(p, b);
}
ORIG(weapon, bool, void*, void*, bool);
bool H_weapon(void* p, void* ped, bool b) { return Held(p, FIRE) || o_weapon(p, ped, b); }
ORIG(weaponDown, bool, void*, void*, bool, bool);
bool H_weaponDown(void* p, void* ped, bool a, bool b) { return Just(p, FIRE) || o_weaponDown(p, ped, a, b); }
ORIG(meleeDown, uint32_t, void*);
uint32_t H_meleeDown(void* p) {
    if (Held(p, AIM) && Just(p, ENTER)) return 2;
    return Just(p, FIRE) ? 1 : o_meleeDown(p);
}
ORIG(lookLeft, bool, void*, bool);
bool H_lookLeft(void* p, bool b) { return Held(p, LOOKL) || o_lookLeft(p, b); }
ORIG(lookRight, bool, void*, bool);
bool H_lookRight(void* p, bool b) { return Held(p, LOOKR) || o_lookRight(p, b); }
ORIG(horn, bool, void*, bool);
bool H_horn(void* p, bool b) { return Held(p, HORN) || o_horn(p, b); }
ORIG(hornDown, bool, void*);
bool H_hornDown(void* p) { return Just(p, HORN) || o_hornDown(p); }
ORIG(exitDown, bool, void*, bool, void*, bool, const void*);
bool H_exitDown(void* p, bool a, void* car, bool b, const void* at) { return Just(p, ENTER) || o_exitDown(p, a, car, b, at); }

std::atomic<bool> g_stationsAsked{false};
ORIG(nextStation, bool, void*);
bool H_nextStation(void* p) {
    g_stationsAsked = true;
    return Just(p, RADIONEXT) || o_nextStation(p);
}
ORIG(lastStation, bool, void*);
bool H_lastStation(void* p) {
    g_stationsAsked = true;
    return Just(p, RADIOPREV) || o_lastStation(p);
}
ORIG(vitalStats, bool, void*, void*);
bool H_vitalStats(void* p, void* ped) { return Held(p, ACTION) || o_vitalStats(p, ped); }

// the same with arguments the key does not care about
template <int N, Act A, bool Once, typename... Args>
struct AskWith {
    static inline bool (*orig)(void*, Args...) = nullptr;
    static bool Hook(void* p, Args... args) { return (Once ? Just(p, A) : Held(p, A)) || orig(p, args...); }
};

// the questions with nothing but the pad
template <int N, Act A, bool Once>
struct Ask {
    static inline bool (*orig)(void*) = nullptr;
    static bool Hook(void* p) { return (Once ? Just(p, A) : Held(p, A)) || orig(p); }
};

// which actions a widget stands for
uint64_t OfWidget(int id) {
    switch (id) {
        case 18: return Bit(CAMERA);
        case 24: case 25: return Bit(V_FIRE2);
        case 30: return Bit(V_FIRE);                       // nitro: the PC's fire
        case 50: return Bit(ZOOMIN);
        case 51: return Bit(ZOOMOUT);
        case 69: case 70: case 71: case 72: return Bit(SUBMISSION);
        case 160: return Bit(ACTION);                      // the stats, while held
        default: return 0;
    }
}

void DefaultsLocked() {
    for (int page = 0; page < 2; ++page)
        for (int i = 0; i < Count(page); ++i)
            for (int s = 0; s < kSlots; ++s) g_bind[page][i][s] = Rows(page)[i].def[s];
}

void SaveLocked() {
    if (FILE* f = fopen(g_file.c_str(), "w")) {
        for (int page = 0; page < 2; ++page)
            for (int i = 0; i < Count(page); ++i)
                fprintf(f, "%d %d %d %d %d\n", page, i, g_bind[page][i][0], g_bind[page][i][1], g_bind[page][i][2]);
        fclose(f);
    }
}

bool CodeDown(int code, bool (&key)[256], int buttons) {
    if (code > 0 && code < 256) return key[code];
    if (code == LMB) return buttons & 1;
    if (code == RMB) return buttons & 2;
    if (code == MMB) return buttons & 4;
    return false;
}

}  // namespace

int Count(int page) { return page ? kCarRows : kFootRows; }
const char* Title(int page, int action) {
    return action >= 0 && action < Count(page) ? Rows(page)[action].title : "";
}
int Bound(int page, int action, int slot) {
    if (page < 0 || page > 1 || action < 0 || action >= Count(page) || slot < 0 || slot >= kSlots) return 0;
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_bind[page][action][slot];
}

void Bind(int page, int action, int code) {
    if (page < 0 || page > 1 || action < 0 || action >= Count(page)) return;
    std::lock_guard<std::mutex> lock(g_mutex);
    int* row = g_bind[page][action];
    if (!code) {
        row[0] = row[1] = row[2] = 0;
    } else {
        for (int i = 0; i < Count(page); ++i)  // a key does one thing on a page
            for (int s = 0; s < kSlots; ++s)
                if (g_bind[page][i][s] == code) g_bind[page][i][s] = 0;
        int slot = 0;
        while (slot < kSlots - 1 && row[slot]) ++slot;
        row[slot] = code;
    }
    SaveLocked();
}

void Defaults() {
    std::lock_guard<std::mutex> lock(g_mutex);
    DefaultsLocked();
    SaveLocked();
}

void Load(const std::string& path) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_file = path;
    DefaultsLocked();
    FILE* f = fopen(path.c_str(), "r");
    if (!f) return SaveLocked();
    int page, i, a, b, c;
    while (fscanf(f, "%d %d %d %d %d", &page, &i, &a, &b, &c) == 5)
        if (page >= 0 && page < 2 && i >= 0 && i < Count(page)) {
            g_bind[page][i][0] = a, g_bind[page][i][1] = b, g_bind[page][i][2] = c;
        }
    fclose(f);
}

std::string Name(int code) {
    if (code >= 29 && code <= 54) return std::string(1, (char)('A' + code - 29));
    if (code >= 7 && code <= 16) return std::string(1, (char)('0' + code - 7));
    if (code >= 131 && code <= 142) return "F" + std::to_string(code - 130);
    if (code >= 144 && code <= 153) return "NUM" + std::to_string(code - 144);
    switch (code) {
        case 0: return "";
        case 19: return "UP";
        case 20: return "DOWN";
        case 21: return "LEFT";
        case 22: return "RIGHT";
        case 55: return ",";
        case 56: return ".";
        case 57: return "LALT";
        case 58: return "RALT";
        case 59: return "LSHIFT";
        case 60: return "RSHIFT";
        case 61: return "TAB";
        case 62: return "SPACE";
        case 66: return "RETURN";
        case 67: return "BACKSPACE";
        case 92: return "PGUP";
        case 93: return "PGDN";
        case 112: return "DEL";
        case 113: return "LCTRL";
        case 114: return "RCTRL";
        case 115: return "CAPSLOCK";
        case 122: return "HOME";
        case 123: return "END";
        case 124: return "INS";
        case 157: return "NUM +";
        case 158: return "NUM .";
        case 160: return "ENT";
        case LMB: return "LMB";
        case RMB: return "RMB";
        case MMB: return "MMB";
        case WHEEL_UP: return "MS WHEEL UP";
        case WHEEL_DOWN: return "MS WHEEL DN";
        default: return "KEY " + std::to_string(code);
    }
}

std::string TipKey(const std::string& widget, bool inVehicle) {
    struct Tip {
        const char* widget;
        Act foot, car;
    };
    static const Tip kTips[] = {
        {"enter_car", ENTER, ENTER},       {"attack", FIRE, V_FIRE},           {"accelerate", ACCEL, ACCEL},
        {"brake", BRAKE, BRAKE},           {"handbrake", HANDBRAKE, HANDBRAKE}, {"horn", HORN, HORN},
        {"camera", CAMERA, CAMERA},        {"sprint", SPRINT, SPRINT},         {"swap_weapons", ACTION, ACTION},
        {"enter_targeting", AIM, AIM},     {"player_info", ACTION, ACTION},    {"reply_yes", YES, YES},
        {"reply_no", NO, NO},              {"mission_start", SUBMISSION, SUBMISSION},
        {"mission_cancel", SUBMISSION, SUBMISSION},
        {"mission_start_vigilante", SUBMISSION, SUBMISSION},
        {"zoom_in", ZOOMIN, ZOOMIN},       {"zoom_out", ZOOMOUT, ZOOMOUT},     {"gang_recruit", GROUPF, GROUPF},
        {"gang_follow", GROUPF, GROUPF},   {"gang_hold", GROUPB, GROUPB},      {"look_left", LOOKL, LOOKL},
        {"look_right", LOOKR, LOOKR},      {"vehicle_shoot_left", V_FIRE, V_FIRE},
        {"vehicle_shoot_right", V_FIRE, V_FIRE}, {"vc_shoot", FIRE, V_FIRE},   {"rocket", V_FIRE, V_FIRE},
        {"vehicle_bomb", V_FIRE2, V_FIRE2}, {"nitro", V_FIRE, V_FIRE},         {"button_swim", SPRINT, SPRINT},
        {"button_dive", FIRE, FIRE},       {"skip_cutscene", SPRINT, SPRINT},
        {"explicit_bicycle", ACCEL, ACCEL}, {"explicit_jump", JUMP, JUMP},     {"explicit_punch", FIRE, FIRE},
        {"explicit_crouch", CROUCH, CROUCH}, {"explicit_next_weapon", NEXTW, NEXTW},
        {"explicit_prev_weapon", PREVW, PREVW}, {"explicit_flight_ascend", ACCEL, ACCEL},
        {"explicit_flight_descend", BRAKE, BRAKE},
    };
    for (const Tip& t : kTips) {
        if (widget != t.widget) continue;
        // the page we are on first, then the other: a tip about a car is often read on foot
        for (int n = 0; n < 2; ++n) {
            int page = n == 0 ? (inVehicle ? 1 : 0) : (inVehicle ? 0 : 1);
            Act act = page ? t.car : t.foot;
            for (int i = 0; i < Count(page); ++i) {
                if (Rows(page)[i].act != act) continue;
                int letter = 0, any = 0;
                for (int s = 0; s < kSlots; ++s) {
                    int code = Bound(page, i, s);
                    if (!code) continue;
                    if (!any) any = code;
                    if (!letter && (code < 144 || code > 160) && (code < 19 || code > 22)) letter = code;
                }
                if (letter || any) return Name(letter ? letter : any);
            }
        }
    }
    return "";
}

void Install(const Hooker& hook, void* (*getPad)(int)) {
    g_getPad = getPad;
    if (!getPad) return;
#define HOOK(symbol, name) hook(symbol, (void*)H_##name, (void**)&o_##name)
#define ASK(symbol, n, act, once) hook(symbol, (void*)Ask<n, act, once>::Hook, (void**)&Ask<n, act, once>::orig)
    HOOK("_ZN4CPad19GetPedWalkLeftRightEv", walkLR);
    HOOK("_ZN4CPad16GetPedWalkUpDownEv", walkUD);
    HOOK("_ZN4CPad20GetSteeringLeftRightEv", steerLR);
    HOOK("_ZN4CPad17GetSteeringUpDownEv", steerUD);
    HOOK("_ZN4CPad13GetAccelerateEv", accelerate);
    HOOK("_ZN4CPad8GetBrakeEv", brake);
    HOOK("_ZN4CPad14GetCarGunFiredEbb", carFire);
    HOOK("_ZN4CPad15GetCarGunUpDownEbP11CAutomobilefb", gunUD);
    HOOK("_ZN4CPad18GetCarGunLeftRightEbb", gunLR);
    HOOK("_ZN4CPad9GetSprintEi", sprint);
    HOOK("_ZN4CPad12DuckJustDownEP4CPed", duckDown);
    HOOK("_ZN4CPad9GetTargetEb", target);
    HOOK("_ZN4CPad9GetWeaponEP4CPedb", weapon);
    HOOK("_ZN4CPad14WeaponJustDownEP4CPedbb", weaponDown);
    HOOK("_ZN4CPad19MeleeAttackJustDownEv", meleeDown);
    HOOK("_ZN4CPad11GetLookLeftEb", lookLeft);
    HOOK("_ZN4CPad12GetLookRightEb", lookRight);
    HOOK("_ZN4CPad7GetHornEb", horn);
    HOOK("_ZN4CPad12HornJustDownEv", hornDown);
    HOOK("_ZN4CPad19ExitVehicleJustDownEbP8CVehiclebRK7CVector", exitDown);
    ASK("_ZN4CPad12GetHandBrakeEv", 0, HANDBRAKE, false);
    ASK("_ZN4CPad14GetExitVehicleEv", 1, ENTER, false);
    ASK("_ZN4CPad7GetJumpEv", 2, JUMP, false);
    ASK("_ZN4CPad12JumpJustDownEv", 3, JUMP, true);
    ASK("_ZN4CPad16SwimJumpJustDownEv", 4, JUMP, true);
    ASK("_ZN4CPad14SprintJustDownEv", 5, SPRINT, true);
    ASK("_ZN4CPad7GetDuckEv", 6, CROUCH, false);
    ASK("_ZN4CPad14GetMeleeAttackEv", 7, FIRE, false);
    ASK("_ZN4CPad12DiveJustDownEv", 8, FIRE, true);
    ASK("_ZN4CPad23CycleWeaponLeftJustDownEv", 9, PREVW, true);
    ASK("_ZN4CPad24CycleWeaponRightJustDownEv", 10, NEXTW, true);
    ASK("_ZN4CPad19GetLookBehindForPedEv", 11, BEHIND, false);
    ASK("_ZN4CPad19GetLookBehindForCarEv", 12, BEHIND, false);
    ASK("_ZN4CPad23ConversationYesJustDownEv", 13, YES, true);
    ASK("_ZN4CPad22ConversationNoJustDownEv", 14, NO, true);
    ASK("_ZN4CPad21CollectPickupJustDownEv", 15, ACTION, true);
    ASK("_ZN4CPad27CycleCameraModeDownJustDownEv", 16, CAMERA, true);
    ASK("_ZN4CPad12SniperZoomInEv", 17, ZOOMIN, false);
    ASK("_ZN4CPad13SniperZoomOutEv", 18, ZOOMOUT, false);
    ASK("_ZN4CPad13GetNitroFiredEv", 19, V_FIRE, false);
    ASK("_ZN4CPad14CarGunJustDownEv", 20, V_FIRE, true);
    ASK("_ZN4CPad13FlareJustDownEv", 21, V_FIRE2, true);
    ASK("_ZN4CPad20CraneReleaseJustDownEv", 22, V_FIRE, true);
    ASK("_ZN4CPad23ShiftTargetLeftJustDownEv", 23, PREVW, true);
    ASK("_ZN4CPad24ShiftTargetRightJustDownEv", 24, NEXTW, true);
    ASK("_ZN4CPad11GetBunnyHopEv", 25, JUMP, false);
    ASK("_ZN4CPad13GetTurretLeftEv", 30, SPECL, false);
    ASK("_ZN4CPad14GetTurretRightEv", 31, SPECR, false);
#define ASKW(symbol, ...) hook(symbol, (void*)AskWith<__VA_ARGS__>::Hook, (void**)&AskWith<__VA_ARGS__>::orig)
    ASKW("_ZN4CPad27GroupControlForwardJustDownEb", 26, GROUPF, true, bool);
    ASKW("_ZN4CPad24GroupControlBackJustDownEb", 27, GROUPB, true, bool);
    ASKW("_ZN4CPad22GetGroupControlForwardEbb", 28, GROUPF, false, bool, bool);
    ASKW("_ZN4CPad19GetGroupControlBackEbb", 29, GROUPB, false, bool, bool);
    HOOK("_ZN4CPad17NextStationJustUpEv", nextStation);
    HOOK("_ZN4CPad17LastStationJustUpEv", lastStation);
    HOOK("_ZN4CPad20GetDisplayVitalStatsEP4CPed", vitalStats);
#undef ASKW
#undef HOOK
#undef ASK
}

// The buttons the game reads on their first frame, by the numbers its own callers pass to IsJustPressed (read from
// libGame.so of 2.11.311)
uint64_t OfPress(int id) {
    switch (id) {
        case 2: case 158: return Bit(ACCEL);                 // GetAccelerateJustDown
        case 14: case 15: return Bit(V_FIRE);                // crane release, drop item
        case 18: return Bit(CAMERA);                         // camera, cinematic camera
        case 21: case 22: return Bit(FIRE);                  // drive-by / weapon
        case 24: return Bit(V_FIRE) | Bit(V_FIRE2);          // UseRocket
        case 25: return Bit(V_FIRE) | Bit(V_FIRE2);          // UseBomb
        case 28: case 29: return Bit(ACTION);                // buying a pickup, taking a weapon
        case 32: return Bit(CROUCH);
        case 33: return Bit(FIRE);                           // dive
        case 108: return Bit(GROUPF);
        case 109: return Bit(GROUPB);
        case 110: return Bit(YES);
        case 111: return Bit(NO);
        default: return 0;
    }
}
bool WidgetPressed(int id) {
    uint64_t a = OfPress(id);
    return a && (g_just & a) && Free();
}

bool WidgetTouched(int id) {
    uint64_t a = OfWidget(id);
    return a && (g_now & a) && Free();
}
bool WidgetReleased(int id) {
    uint64_t a = OfWidget(id);
    return a && id != 160 && (g_just & a) && Free();
}

void Set(int code, bool down) {
    if (code <= 0 || code > 255) return;
    std::lock_guard<std::mutex> lock(g_mutex);
    g_down[code] = down;
    if (down) g_tappedKey[code] = true;
}

void Buttons(int state) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_tappedButtons |= state & ~g_buttons;
    g_buttons = state;
}

void Wheel(float notches) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (notches > 0) g_wheelUp = 1;
    else g_wheelDown = 1;
}

void Clear() {
    std::lock_guard<std::mutex> lock(g_mutex);
    for (bool& d : g_down) d = false;
    g_buttons = 0;
}

void Stick(int x, int y) { g_stickX = x, g_stickY = y; }

void Frame(bool inVehicle) {
    uint64_t now = 0;
    bool skip = false;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        bool key[256];
        for (int c = 0; c < 256; ++c) key[c] = g_down[c] || g_tappedKey[c];
        int buttons = g_buttons | g_tappedButtons;
        auto page = [&](int p) {
            for (int i = 0; i < Count(p); ++i) {
                Act act = Rows(p)[i].act;
                // on foot the car's page is silent and the other way round; yes and no are asked in both
                if (p != (inVehicle ? 1 : 0) && act != YES && act != NO) continue;
                for (int s = 0; s < kSlots; ++s) {
                    int code = g_bind[p][i][s];
                    if (CodeDown(code, key, buttons) || (code == WHEEL_UP && g_wheelUp) ||
                        (code == WHEEL_DOWN && g_wheelDown))
                        now |= Bit(act);
                }
            }
        };
        page(0);
        page(1);
        skip = g_tappedKey[62] || g_tappedKey[66];
        for (bool& t : g_tappedKey) t = false;
        g_tappedButtons = g_wheelUp = g_wheelDown = 0;
    }
    uint64_t just = now & ~g_now.load();
    g_just = just;
    g_now = now;
    g_skip = skip;
    if (just & Bit(RADIONEXT)) g_radio = 1;
    if (just & Bit(RADIOPREV)) g_radio = -1;
}

bool StationsAsked() { return g_stationsAsked; }
bool Aiming() { return g_now & Bit(AIM); }
bool SkipPressed() { return g_skip; }
int TakeRadio() { return g_radio.exchange(0); }

void Asked(int& walk, int& drive, int& aim) {
    walk = g_walkAsked.exchange(0);
    drive = g_driveAsked.exchange(0);
    aim = g_aimAsked.exchange(0);
}

}  // namespace keys
