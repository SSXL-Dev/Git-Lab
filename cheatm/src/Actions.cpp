#include "Actions.h"
#include "Clothes.h"
#include "Anims.h"

#include <cstdint>
#include <cmath>
#include <cstdio>
#include <array>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <map>
#include <set>
#include <string>
#include <utility>

#include <mod/amlmod.h>

#include "common/lib/log/Log.h"
#include "shared/game/Game.h"
#include "shared/game/Script.h"
#include "Coop.h"
#include "Data.h"
#include "Images.h"
#include "Test.h"

namespace coop::cheatm {

int Player();
void Count();
int Car(int ped);

namespace {

using game::Cmd;

struct Request {
    Act act;
    int value;
    float x, y, z;
    bool set;
};

Request g_asked = {};
bool g_on[(int)Toggle::COUNT] = {};
bool g_was[(int)Toggle::COUNT] = {};
int g_hour = 12, g_minute = 0;  // the frozen clock
int g_car = 0;                  // the car made tough
const char* g_result = "";
const char* g_why = nullptr;  // why the last action did nothing, null: not in a vehicle
// each car keeps its own neon, as in the PC menu; game thread only
struct NeonLook {
    int colour = 0x2060FF;  // 0xRRGGBB
    bool pulse = false, rainbow = false;
};
std::map<int, NeonLook> g_neons;  // by the car's handle
bool g_hudHidden = false, g_radarHidden = false;
std::set<int> g_flags;          // the game's cheats switched on by us
std::string g_dir;

// the phone's table of cheats has seven more before the PC's 3rd and one more before its 38th: by the PC's number
int Here(int pc) { return pc < 3 ? pc : pc < 38 ? pc + 7 : pc + 8; }
uint8_t* Flag(int pc) {
    static auto* flags = (uint8_t*)game::Addr("_ZN6CCheat15m_aCheatsActiveE");
    return flags ? flags + Here(pc) : nullptr;
}
// as the game applies a typed one: its own function where it has one, else its switch
void Press(int pc) {
    static auto** functions = (void (**)())game::Addr("_ZN6CCheat17m_aCheatFunctionsE");
    uint8_t* flag = Flag(pc);
    if (!flag) return;
    if (functions && functions[Here(pc)])
        functions[Here(pc)]();
    else
        *flag = !*flag;
}

void* Me() {
    static auto find = game::Fn<void* (*)(int)>("_Z13FindPlayerPedi");
    return find ? find(-1) : nullptr;
}

bool Outside() { void* me = Me(); return me && game::PlayerArea(me) == 0; }

bool LoadModel(int model) {
    Cmd(0x0247).I(model).Run();  // REQUEST_MODEL
    Cmd(0x038B).Run();           // LOAD_ALL_MODELS_NOW
    return Cmd(0x0248).I(model).Run();  // HAS_MODEL_LOADED
}

// As the PC menu spawns: the player is at the wheel of the new vehicle at once. One he was already in goes away,
// and the new one takes its place, its heading and its speed.
std::string g_plate;  // game thread

// ---- handling ----
// tHandlingData, laid out as on PC (checked against cHandlingDataMgr::ConvertDataToGameUnits of 2.11.311); the
// vehicle points to its model's entry at +0x4A8. What the model came with is kept, and every value is a part of it.
constexpr int kHandlingBytes = 0xCC;
std::map<uint8_t*, std::array<uint8_t, kHandlingBytes>> g_handling;  // as they were
HandlingView g_view;

struct Field4 {
    int at[3];  // offsets changed together, 0: no more
};
constexpr Field4 kTunes[(int)Tune::COUNT] = {
    {{0x7C}},              // engine acceleration
    {{0x84, 0x88, 0x8C}},  // the gears' velocities
    {{0x94}},              // brake deceleration
    {{0x28}},              // traction multiplier
    {{0xA4}},              // traction loss
    {{0xA0}},              // steering lock
    {{0x80}},              // engine inertia
};

float& Value(uint8_t* h, int at) { return *reinterpret_cast<float*>(h + at); }
float Original(uint8_t* h, int at) {
    auto it = g_handling.find(h);
    if (it == g_handling.end()) return Value(h, at);
    float v;
    memcpy(&v, it->second.data() + at, 4);
    return v;
}

void SetPercent(uint8_t* h, Tune tune, int percent) {
    percent = percent < 30 ? 30 : percent > 400 ? 400 : percent;
    for (int at : kTunes[(int)tune].at)
        if (at) Value(h, at) = Original(h, at) * (float)percent / 100.0f;
}
int Percent(uint8_t* h, Tune tune) {
    int at = kTunes[(int)tune].at[0];
    float was = Original(h, at);
    return was != 0.0f ? (int)std::lround(Value(h, at) / was * 100.0f) : 100;
}

// the gears are worked out from the velocities, and the car keeps its own copy of the air's drag
void Apply(uint8_t* v, uint8_t* h) {
    static auto gears = game::Fn<void (*)(void*)>("_ZN13cTransmission14InitGearRatiosEv");
    if (gears) gears(h + 0x2C);
    // a faster car needs less drag, or the air holds it at the old speed
    float top = (float)Percent(h, Tune::TOP_SPEED) / 100.0f;
    float drag = Original(h, 0x10) / (top > 1.0f ? top * top : 1.0f);
    Value(h, 0x10) = drag;
    game::Field<float>(v, 0xBC) = drag > 0.01f ? drag * 0.5f / 1000.0f : drag;
}

uint8_t* VehicleOf(int car) {
    static auto vehicle = game::Fn<uint8_t* (*)(int)>("_ZN6CPools10GetVehicleEi");
    return car && vehicle ? vehicle(car) : nullptr;
}

bool Handle(int ped, bool preset, int value) {
    uint8_t* v = VehicleOf(Car(ped));
    uint8_t* h = v ? game::Field<uint8_t*>(v, 0x4A8) : nullptr;
    if (!h) return false;
    if (!g_handling.count(h)) memcpy(g_handling[h].data(), h, kHandlingBytes);
    auto set = [h](Tune t, int percent) { SetPercent(h, t, percent); };
    auto own = [h] { memcpy(h, g_handling[h].data(), kHandlingBytes); };
    if (!preset) {
        int tune = value / 2;
        if (tune < 0 || tune >= (int)Tune::COUNT) return false;
        set((Tune)tune, Percent(h, (Tune)tune) + (value % 2 ? 10 : -10));
    } else {
        switch ((Preset)value) {
            case Preset::RESET: own(); break;
            case Preset::RACE:
                own(), set(Tune::POWER, 160), set(Tune::TOP_SPEED, 140), set(Tune::BRAKES, 160), set(Tune::GRIP, 130);
                break;
            case Preset::DRAG:
                own(), set(Tune::POWER, 300), set(Tune::TOP_SPEED, 170), set(Tune::GRIP, 140), set(Tune::INERTIA, 50);
                h[0x74] = 'R';
                break;
            case Preset::DRIFT:
                own(), set(Tune::POWER, 150), set(Tune::GRIP, 80), set(Tune::SLIDE, 75), set(Tune::STEERING, 130);
                h[0x74] = 'R';
                break;
            case Preset::OFFROAD:
                own(), set(Tune::POWER, 140), set(Tune::GRIP, 130), set(Tune::SLIDE, 110);
                h[0x74] = '4';
                break;
            case Preset::FWD: h[0x74] = 'F'; break;
            case Preset::RWD: h[0x74] = 'R'; break;
            case Preset::AWD: h[0x74] = '4'; break;
        }
    }
    Apply(v, h);
    return true;
}

void Look(int ped) {
    uint8_t* v = VehicleOf(Car(ped));
    uint8_t* h = v ? game::Field<uint8_t*>(v, 0x4A8) : nullptr;
    g_view.car = h != nullptr;
    if (!h) return;
    for (int i = 0; i < (int)Tune::COUNT; ++i) g_view.percent[i] = Percent(h, (Tune)i);
    g_view.drive = (char)h[0x74];
}

void GiveBackHandling() {
    for (auto& [h, was] : g_handling) memcpy(h, was.data(), kHandlingBytes);
    g_handling.clear();
}

// CJ's clothes, as the PC menu changes them: his clothes' description, then the player rebuilt from it
bool Dress(bool put, int value) {
    static auto byName = game::Fn<void (*)(void*, const char*, const char*, int)>(
        "_ZN15CPedClothesDesc18SetTextureAndModelEPKcS1_i");
    static auto byKey = game::Fn<void (*)(void*, uint32_t, uint32_t, int)>("_ZN15CPedClothesDesc18SetTextureAndModelEjji");
    static auto rebuild = game::Fn<void (*)(void*, bool)>("_ZN8CClothes13RebuildPlayerEP10CPlayerPedb");
    uint8_t* me = (uint8_t*)Me();
    uint8_t* data = me ? game::Field<uint8_t*>(me, 0x540) : nullptr;  // CPlayerPed::m_pPlayerData
    void* desc = data ? game::Field<void*>(data, 8) : nullptr;       // m_pPedClothesDesc
    if (!byName || !byKey || !rebuild || !desc) {
        g_why = "Clothes are not available";
        return false;
    }
    if (game::Field<int16_t>(me, 0x32) != 0) {
        g_why = "Change to CJ first (Ped skins)";
        return false;
    }
    if (Car(Player())) {
        g_why = "Get out of the vehicle first";
        return false;
    }
    if (!put) {
        if (value >= 18) return false;
        for (int part = value < 0 ? 0 : value; part <= (value < 0 ? 17 : value); ++part) byKey(desc, 0, 0, part);
    } else {
        if (value < 0 || value >= (int)std::size(kClothes)) return false;
        const Cloth& c = kClothes[value];
        std::string texture = c.texture;
        // three whose names in the pictures are not the game's, by their keys as in the PC menu
        if (texture == "cutoffchinosblue") byKey(desc, (uint32_t)-697413025, 744365350u, c.part);
        else if (texture == "sneakerbincblue") byKey(desc, (uint32_t)-915574819, 2099005073u, c.part);
        else if (texture == "12myfac") byKey(desc, (uint32_t)-1750049245, 1393983095u, c.part);
        else byName(desc, c.texture, c.model, c.part);
    }
    rebuild(me, false);
    return true;
}

bool IsModel(const char* symbol, int model) {
    auto is = game::Fn<bool (*)(int)>(symbol);
    return is && is(model);
}

int16_t CarModel(int car) {
    static auto vehicle = game::Fn<uint8_t* (*)(int)>("_ZN6CPools10GetVehicleEi");
    uint8_t* v = vehicle ? vehicle(car) : nullptr;
    return v ? game::Field<int16_t>(v, 0x32) : 0;
}

// a train goes onto the nearest track, as the PC menu puts it
int MakeTrain(int model, float x, float y, float z) {
    static auto nodeAt = game::Fn<int (*)(game::CVector, int*)>("_ZN6CTrain20FindClosestTrackNodeE7CVectorPi");
    static auto create = game::Fn<void (*)(game::CVector, bool, uint32_t, void**, void**, int, int, bool)>(
        "_ZN6CTrain18CreateMissionTrainE7CVectorbjPPS_S2_iib");
    static auto refOf = game::Fn<int (*)(void*)>("_ZN6CPools13GetVehicleRefEP8CVehicle");
    if (!nodeAt || !create || !refOf) return -1;
    static const int k449[] = {8, 9}, k537[] = {0, 3, 6, 10, 12, 13}, k538[] = {1, 5, 15};
    int type = model == 449 ? k449[std::rand() % 2] : model == 537 ? k537[std::rand() % 6] : k538[std::rand() % 3];
    for (int m : {449, 537, 538, 569, 570, 590})
        if (!LoadModel(m)) return -1;
    int track = std::rand() % 2;
    int node = nodeAt({x, y, z}, &track);
    void *train = nullptr, *carriage = nullptr;
    create({x, y, z}, std::rand() % 2 == 1, (uint32_t)type, &train, &carriage, node, track, false);
    for (int m : {449, 537, 538, 569, 570, 590}) Cmd(0x0249).I(m).Run();
    return train ? refOf(train) : -1;
}

bool Spawn(int ped, int model) {
    if (!Outside()) {
        g_why = "Go outside first";
        return false;
    }
    bool isTrain = IsModel("_ZN10CModelInfo12IsTrainModelEi", model);
    if (isTrain && model != 449 && model != 537 && model != 538) {
        g_why = "A carriage comes only with its train";
        return false;
    }
    if (!isTrain && !LoadModel(model)) {
        g_why = "The vehicle did not load";
        return false;
    }
    float x = 0, y = 0, z = 0, h = 0, speed = 0;
    int old = Car(ped);
    if (old) {
        Cmd(0x00AA).I(old).Out(&x).Out(&y).Out(&z).Run();  // GET_CAR_COORDINATES
        Cmd(0x0174).I(old).Out(&h).Run();                  // GET_CAR_HEADING
        Cmd(0x02E3).I(old).Out(&speed).Run();              // GET_CAR_SPEED
        bool wasTrain = IsModel("_ZN10CModelInfo12IsTrainModelEi", CarModel(old));
        Cmd(0x0362).I(ped).F(x).F(y).F(z).Run();           // WARP_CHAR_FROM_CAR_TO_COORD
        Cmd(wasTrain ? 0x07BD : 0x00A6).I(old).Run();      // DELETE_MISSION_TRAIN / DELETE_CAR
    } else {
        Cmd(0x00A0).I(ped).Out(&x).Out(&y).Out(&z).Run();  // GET_CHAR_COORDINATES
        Cmd(0x0172).I(ped).Out(&h).Run();                  // GET_CHAR_HEADING
    }
    bool plane = IsModel("_ZN10CModelInfo12IsPlaneModelEi", model);
    bool air = (plane || IsModel("_ZN10CModelInfo11IsHeliModelEi", model)) && !g_on[(int)Toggle::SPAWN_GROUNDED];
    if (air) {
        z = 400.0f;
        if (plane && speed < 50.0f) speed = 50.0f;  // or it falls before the pilot can do anything
    }
    int32_t car = -1;
    if (isTrain) {
        car = MakeTrain(model, x, y, z);
    } else {
        if (!g_plate.empty()) Cmd(0x0674).I(model).S(g_plate.c_str()).Run();  // CUSTOM_PLATE_FOR_NEXT_CAR
        Cmd(0x00A5).I(model).F(x).F(y).F(air ? z : z - 1.0f).Out(&car).Run();  // CREATE_CAR
        Cmd(0x0249).I(model).Run();
    }
    if (car < 0) {
        g_why = isTrain ? "The train could not be made" : "No room for another vehicle";
        return false;
    }
    if (isTrain) {
        int32_t driver = -1;
        Cmd(0x046C).I(car).Out(&driver).Run();  // GET_DRIVER_OF_CAR
        if (driver > 0) Cmd(0x009B).I(driver).Run();  // DELETE_CHAR
    } else {
        Cmd(0x0175).I(car).F(h).Run();  // SET_CAR_HEADING
    }
    Cmd(0x036A).I(ped).I(car).Run();  // WARP_CHAR_INTO_CAR
    if (speed > 0.0f) Cmd(0x04BA).I(car).F(speed).Run();  // SET_CAR_FORWARD_SPEED
    if (isTrain) Cmd(0x07BE).I(car).Run();                // MARK_MISSION_TRAIN_AS_NO_LONGER_NEEDED
    Cmd(0x01C3).I(car).Run();                             // MARK_CAR_AS_NO_LONGER_NEEDED
    return true;
}

bool Skin(int ped, int model) {
    if (Car(ped)) {
        g_why = "Leave the vehicle first";
        return false;
    }
    // a gun in the hands while the body is changed crashed the game (CTaskSimpleUseGun on the old body): the hands
    // empty and the tasks stopped first
    int32_t weapon = 0;
    Cmd(0x0470).I(ped).Out(&weapon).Run();  // GET_CURRENT_CHAR_WEAPON
    Cmd(0x01B9).I(ped).I(0).Run();          // SET_CURRENT_CHAR_WEAPON
    Cmd(0x0792).I(ped).Run();               // CLEAR_CHAR_TASKS_IMMEDIATELY
    // the story's own people have no model of their own: the game loads them by name into a special slot (290 on)
    if (const char* name = model == 269 ? "smoke" : model == 270 ? "sweet" : model == 271 ? "ryder" : nullptr) {
        Cmd(0x023C).I(9).S(name).Run();  // LOAD_SPECIAL_CHARACTER
        Cmd(0x038B).Run();
        if (!Cmd(0x023D).I(9).Run()) {  // HAS_SPECIAL_CHARACTER_LOADED
            g_why = "The skin did not load";
            return false;
        }
        model = 298;  // slot 9
    } else if (model && !LoadModel(model)) {
        g_why = "The skin did not load";
        return false;
    }
    Cmd(0x09C7).I(0).I(model).Run();  // SET_PLAYER_MODEL
    if (model)
        Cmd(0x0249).I(model).Run();
    else
        Cmd(0x070D).I(0).Run();  // BUILD_PLAYER_MODEL: CJ with his clothes
    Cmd(0x01B9).I(Player()).I(weapon).Run();
    return true;
}

// the map's target: PlaceRedMarker keeps its blip's handle at gMobileMenu + 0x68; CRadar::ms_RadarTrace is 250 of 0x30
bool Marker(float& x, float& y) {
    static auto* menu = (uint8_t*)game::Addr("gMobileMenu");
    static auto* traces = (uint8_t*)game::Addr("_ZN6CRadar13ms_RadarTraceE");
    if (!menu || !traces) return false;
    int handle = game::Field<int32_t>(menu, 0x68);
    if (handle == 0 || handle == -1 || (handle & 0xFFFF) >= 250) return false;
    const uint8_t* t = traces + (handle & 0xFFFF) * 0x30;
    if (!(t[0x29] & 2) || game::Field<uint16_t>(t, 0x14) != (uint16_t)((uint32_t)handle >> 16)) return false;
    x = game::Field<float>(t, 0x08), y = game::Field<float>(t, 0x0C);
    return true;
}

bool Teleport(int ped, float x, float y, float z);

bool ToMarker(int ped) {
    float x = 0, y = 0;
    if (!Marker(x, y)) {
        g_why = "Put a marker on the map first";
        return false;
    }
    static auto ground = game::Fn<float (*)(float, float)>("_ZN6CWorld19FindGroundZForCoordEff");
    Cmd(0x04E4).F(x).F(y).Run();          // REQUEST_COLLISION
    Cmd(0x03CB).F(x).F(y).F(20.0f).Run();  // LOAD_SCENE
    float z = ground ? ground(x, y) : 0.0f;
    return Teleport(ped, x, y, (z > 0.0f && z < 1500.0f ? z : 9.0f) + 1.5f);
}

// ten places (the tenth is the test's own), one line each: slot x y z
bool Place(int ped, int slot, bool save) {
    float at[10][3] = {};
    bool used[10] = {};
    std::string path = g_dir + "cheatmenu_places.txt";
    if (FILE* f = fopen(path.c_str(), "r")) {
        int i;
        float x, y, z;
        while (fscanf(f, "%d %f %f %f", &i, &x, &y, &z) == 4)
            if (i >= 0 && i < 10) at[i][0] = x, at[i][1] = y, at[i][2] = z, used[i] = true;
        fclose(f);
    }
    if (slot < 0 || slot >= 10) return false;
    if (!save) {
        if (!used[slot]) {
            g_why = "Nothing saved there yet";
            return false;
        }
        return Teleport(ped, at[slot][0], at[slot][1], at[slot][2]);
    }
    if (!Outside()) {
        g_why = "Go outside first";
        return false;
    }
    Cmd(0x00A0).I(ped).Out(&at[slot][0]).Out(&at[slot][1]).Out(&at[slot][2]).Run();  // GET_CHAR_COORDINATES
    used[slot] = true;
    FILE* f = fopen(path.c_str(), "w");
    if (!f) {
        g_why = "The place could not be written";
        return false;
    }
    for (int i = 0; i < 10; ++i)
        if (used[i]) fprintf(f, "%d %f %f %f\n", i, at[i][0], at[i][1], at[i][2]);
    fclose(f);
    return true;
}

int WeaponModel(int type) {
    for (const Weapon& w : kWeapons)
        if (w.type == type) return w.model;
    return 0;
}

// nitro x10 (model 1010), only on a vehicle the game's own mod shops would take it on
bool Nitro(int car) {
    static auto findPlayer = game::Fn<void* (*)(int)>("_Z13FindPlayerPedi");
    static auto valid = game::Fn<bool (*)(uint32_t, void*)>("_Z20IsValidModForVehiclejP8CVehicle");
    void* me = findPlayer ? findPlayer(-1) : nullptr;
    void* v = me ? game::Field<void*>(me, 0x708) : nullptr;
    if (!v || !valid || !valid(1010, v)) {
        g_why = "This vehicle takes no nitro";
        return false;
    }
    Cmd(0x0247).I(1010).Run();  // REQUEST_MODEL
    Cmd(0x038B).Run();          // LOAD_ALL_MODELS_NOW
    int32_t mod = -1;
    Cmd(0x06E7).I(car).I(1010).Out(&mod).Run();  // ADD_VEHICLE_MOD
    Cmd(0x0249).I(1010).Run();                   // MARK_MODEL_AS_NO_LONGER_NEEDED
    return true;
}

// back on its wheels: a little up, and its own heading set again, which levels it
void Flip(int car) {
    float x = 0, y = 0, z = 0, h = 0;
    Cmd(0x00AA).I(car).Out(&x).Out(&y).Out(&z).Run();    // GET_CAR_COORDINATES
    Cmd(0x0174).I(car).Out(&h).Run();                    // GET_CAR_HEADING
    Cmd(0x00AB).I(car).F(x).F(y).F(z + 0.5f).Run();      // SET_CAR_COORDINATES
    Cmd(0x0175).I(car).F(h).Run();                       // SET_CAR_HEADING
}

// The ground there is loaded first, so the player does not fall through a place not yet streamed in. Each step is
// logged before it runs, so a crash names it. False: a passenger or on a train.
bool Teleport(int ped, float x, float y, float z) {
    static auto findPlayer = game::Fn<void* (*)(int)>("_Z13FindPlayerPedi");
    void* me = findPlayer ? findPlayer(-1) : nullptr;
    if (!me) return false;
    // CPed: in a vehicle 0x585 bit 0, its vehicle 0x708; CVehicle: its driver 0x5A0, subclass 0x738 (6 a train)
    void* v = (game::Field<uint8_t>(me, 0x585) & 1) ? game::Field<void*>(me, 0x708) : nullptr;
    if (v && (game::Field<void*>(v, 0x5A0) != me || game::Field<int32_t>(v, 0x738) == 6)) return false;
    LOGI("Teleport to %.0f %.0f %.0f: area", x, y, z);
    Cmd(0x04BB).I(0).Run();                   // SET_AREA_VISIBLE
    Cmd(0x0860).I(ped).I(0).Run();            // SET_CHAR_AREA_VISIBLE
    Cmd(0x04E4).F(x).F(y).Run();        // REQUEST_COLLISION
    Cmd(0x03CB).F(x).F(y).F(z).Run();   // LOAD_SCENE
    LOGI("Teleport: coordinates");
    Cmd(0x00A1).I(ped).F(x).F(y).F(z).Run();  // SET_CHAR_COORDINATES
    LOGI("Teleport: camera");
    Cmd(0x0373).Run();                        // SET_CAMERA_BEHIND_PLAYER
    Cmd(0x02EB).Run();                        // RESTORE_CAMERA_JUMPCUT
    LOGI("Teleport: done");
    return true;
}

// TASK_PLAY_ANIM; the file and the name in it are both looked for first: the game does not check either
bool PlayAnim(int ped, int index, bool loop, bool upper) {
    static auto block = game::Fn<uint8_t* (*)(const char*)>("_ZN12CAnimManager17GetAnimationBlockEPKc");
    static auto anim = game::Fn<void* (*)(const char*, const void*)>("_ZN12CAnimManager12GetAnimationEPKcPK10CAnimBlock");
    if (index < 0 || index >= (int)std::size(kAnims) || !block || !anim) return false;
    if (Car(ped)) {
        g_why = "Leave the vehicle first";
        return false;
    }
    const Anim& a = kAnims[index];
    uint8_t* b = block(a.block);
    if (!b) {
        g_why = "The phone's game does not have this animation file";
        return false;
    }
    if (!b[0x10]) {  // CAnimBlock::bLoaded
        Cmd(0x04ED).S(a.block).Run();  // REQUEST_ANIMATION
        Cmd(0x038B).Run();             // LOAD_ALL_MODELS_NOW
    }
    if (!b[0x10] || !anim(a.name, b)) {
        g_why = "This animation is not in the phone's files";
        return false;
    }
    Cmd(upper ? 0x0A1A : 0x0605)  // TASK_PLAY_ANIM_SECONDARY, TASK_PLAY_ANIM
        .I(ped).S(a.name).S(a.block).F(4.0f).I(loop ? 1 : 0).I(0).I(0).I(0).I(-1).Run();
    return true;
}

bool Do(int ped, const Request& r) {
    switch (r.act) {
    case Act::HEAL: Cmd(0x0223).I(ped).I(200).Run(); return true;
    case Act::ARMOUR: Cmd(0x035F).I(ped).I(100).Run(); return true;
    case Act::MONEY: Cmd(0x0109).I(0).I(r.value).Run(); return true;
    case Act::CLEAR_WANTED: Cmd(0x0110).I(0).Run(); return true;
    case Act::SET_WANTED: {
        // the story holds the most stars below 6 for a while: raised for this one call, then as it was
        static auto* most = (const int32_t*)game::Addr("_ZN7CWanted18MaximumWantedLevelE");
        int was = most ? *most : 6;
        if (r.value > was) Cmd(0x01F0).I(r.value).Run();  // SET_MAX_WANTED_LEVEL
        Cmd(0x010D).I(0).I(r.value).Run();
        if (r.value > was) Cmd(0x01F0).I(was).Run();
        return true;
    }
    case Act::TELEPORT: return Teleport(ped, r.x, r.y, r.z);
    case Act::WEAPON: {
        int model = WeaponModel(r.value);
        if (!model) return false;
        Cmd(0x0247).I(model).Run();  // REQUEST_MODEL
        Cmd(0x038B).Run();           // LOAD_ALL_MODELS_NOW
        Cmd(0x01B2).I(ped).I(r.value).I(r.value == 46 ? 1 : 500).Run();
        Cmd(0x0249).I(model).Run();  // MARK_MODEL_AS_NO_LONGER_NEEDED
        return true;
    }
    case Act::REMOVE_WEAPONS: Cmd(0x048F).I(ped).Run(); return true;
    case Act::FIX_CAR:
    case Act::STOP_CAR:
    case Act::BOOST_CAR: {
        int car = Car(ped);
        if (!car) return false;
        if (r.act == Act::FIX_CAR) {
            Cmd(0x0A30).I(car).Run();
            Cmd(0x0224).I(car).I(1000).Run();  // SET_CAR_HEALTH
        } else {
            Cmd(0x04BA).I(car).F(r.act == Act::BOOST_CAR ? 60.0f : 0.0f).Run();  // SET_CAR_FORWARD_SPEED
        }
        return true;
    }
    case Act::SET_HOUR:
        g_hour = r.value, g_minute = 0;
        Cmd(0x00C0).I(g_hour).I(g_minute).Run();
        return true;
    case Act::WEATHER: Cmd(0x01B6).I(r.value).Run(); return true;  // FORCE_WEATHER_NOW
    case Act::WEATHER_FREE: Cmd(0x01B7).Run(); return true;
    case Act::GAME_SPEED: Cmd(0x015D).F(r.value / 100.0f).Run(); return true;  // SET_TIME_SCALE
    case Act::ANIM: return PlayAnim(ped, r.value, r.x != 0.0f, r.y != 0.0f);
    case Act::ANIM_STOP: Cmd(0x0687).I(ped).Run(); return true;  // CLEAR_CHAR_TASKS
    case Act::JETPACK:
        if (Car(ped)) {
            g_why = "Leave the vehicle first";
            return false;
        }
        Cmd(0x07A7).I(ped).Run();  // TASK_JETPACK
        return true;
    case Act::HUD:
        Cmd(0x0826).I(r.value).Run();  // DISPLAY_HUD
        g_hudHidden = !r.value;
        return true;
    case Act::RADAR:
        Cmd(0x0581).I(r.value).Run();  // DISPLAY_RADAR
        g_radarHidden = !r.value;
        return true;
    case Act::STATS: {
        static auto set = game::Fn<void (*)(uint16_t, float)>("_ZN6CStats12SetStatValueEtf");
        if (!set) {
            g_why = "Not in this version of the game";
            return false;
        }
        if (r.value == kStatsWeapons)
            for (int stat = 69; stat <= 79; ++stat) set((uint16_t)stat, 1000.0f);
        else if (r.value == kStatsDriving)
            for (int stat : {160, 223, 229, 230}) set((uint16_t)stat, 1000.0f);  // car, bike, plane, bicycle
        else
            set((uint16_t)r.value, 1000.0f);
        return true;
    }
    case Act::SPAWN: return Spawn(ped, r.value);
    case Act::KILL: Cmd(0x0223).I(ped).I(0).Run(); return true;  // SET_CHAR_HEALTH: the PC menu's button
    case Act::BLOW_ALL: {
        static auto blow = game::Fn<void (*)()>("_ZN6CCheat15BlowUpCarsCheatEv");
        if (!blow) return false;
        blow();
        return true;
    }
    case Act::COPY_COORDS: {
        if (!aml || !aml->HasModOfBiggerVersion("net.rusjj.aml", "1.4.99")) return false;  // the clipboard came with AML 1.5.0
        float x = 0, y = 0, z = 0;
        Cmd(0x00A0).I(ped).Out(&x).Out(&y).Out(&z).Run();  // GET_CHAR_COORDINATES
        char text[64];
        snprintf(text, sizeof text, "%.2f, %.2f, %.2f", x, y, z);
        aml->SetClipboardText(text);
        return true;
    }
    case Act::HANDLING:
    case Act::HANDLING_PRESET: return Handle(ped, r.act == Act::HANDLING_PRESET, r.value);
    case Act::CLOTHES:
    case Act::UNDRESS: return Dress(r.act == Act::CLOTHES, r.value);
    case Act::SKIN: return Skin(ped, r.value);
    case Act::TP_MARKER: return ToMarker(ped);
    case Act::SAVE_PLACE: return Place(ped, r.value, true);
    case Act::LOAD_PLACE: return Place(ped, r.value, false);
    case Act::CAR_DENSITY: Cmd(0x01EB).F(r.value / 100.0f).Run(); return true;  // SET_CAR_DENSITY_MULTIPLIER
    case Act::PED_DENSITY: Cmd(0x03DE).F(r.value / 100.0f).Run(); return true;  // SET_PED_DENSITY_MULTIPLIER
    case Act::PAINTJOB:
    case Act::HYDRAULICS:
    case Act::PAINT:
    case Act::PAINT_RANDOM:
    case Act::NITRO:
    case Act::DOORS_OPEN:
    case Act::DOORS_CLOSE:
    case Act::FLIP_CAR:
    case Act::LIGHTS:
    case Act::SIREN:
    case Act::DOOR_LOCK:
    case Act::BLOW_UP:
    case Act::NEON: {
        int car = Car(ped);
        if (!car) return false;
        if (r.act == Act::NITRO) return Nitro(car);
        if (r.act == Act::PAINTJOB) {
            // the game's cars with paintjobs: three each, the camper (483) one, the Broadway (575) and Tornado (576) fewer
            static auto vehicle = game::Fn<uint8_t* (*)(int)>("_ZN6CPools10GetVehicleEi");
            uint8_t* v = vehicle ? vehicle(car) : nullptr;
            int model = v ? game::Field<int16_t>(v, 0x32) : 0, jobs = 0;
            for (int m : {534, 535, 536, 558, 559, 560, 561, 562, 565, 567})
                if (model == m) jobs = 3;
            if (model == 575 || model == 576) jobs = 2;
            if (model == 483) jobs = 1;
            if (r.value >= jobs) {
                g_why = "This vehicle has no such paintjob";
                return false;
            }
            Cmd(0x06ED).I(car).I(r.value).Run();  // GIVE_VEHICLE_PAINTJOB
        }
        if (r.act == Act::HYDRAULICS) {
            static auto valid = game::Fn<bool (*)(uint32_t, void*)>("_Z20IsValidModForVehiclejP8CVehicle");
            void* v = Me() ? game::Field<void*>(Me(), 0x708) : nullptr;
            if (!v || !valid || !valid(1087, v) || !LoadModel(1087)) {
                g_why = "This vehicle takes no hydraulics";
                return false;
            }
            int32_t mod = -1;
            Cmd(0x06E7).I(car).I(1087).Out(&mod).Run();
            Cmd(0x0249).I(1087).Run();
        }
        if (r.act == Act::PAINT) Cmd(0x0229).I(car).I(r.value).I(r.value).Run();  // CHANGE_CAR_COLOUR
        if (r.act == Act::PAINT_RANDOM) Cmd(0x0229).I(car).I(std::rand() % 127).I(std::rand() % 127).Run();
        if (r.act == Act::DOORS_OPEN)
            for (int door = 0; door < 6; ++door) Cmd(0x08A6).I(car).I(door).F(1.0f).Run();  // OPEN_CAR_DOOR_A_BIT
        if (r.act == Act::DOORS_CLOSE) Cmd(0x0508).I(car).Run();  // CLOSE_ALL_CAR_DOORS
        if (r.act == Act::FLIP_CAR) Flip(car);
        if (r.act == Act::NEON) {
            if (!r.value) {
                g_neons.erase(car);
                return true;
            }
            NeonLook& look = g_neons[car];  // pulse or rainbow asked first: it starts blue
            if (r.value == kNeonPulse) look.pulse = !look.pulse;
            else if (r.value == kNeonRainbow) look.rainbow = !look.rainbow;
            else look.colour = r.value, look.rainbow = false;
        }
        if (r.act == Act::LIGHTS) Cmd(0x067F).I(car).I(r.value).Run();   // FORCE_CAR_LIGHTS: 0 as the game, 2 on
        if (r.act == Act::SIREN) Cmd(0x0397).I(car).I(r.value).Run();    // SWITCH_CAR_SIREN
        if (r.act == Act::DOOR_LOCK) Cmd(0x020A).I(car).I(r.value).Run();  // LOCK_CAR_DOORS: 1 open, 2 locked
        if (r.act == Act::BLOW_UP) Cmd(0x020B).I(car).Run();             // EXPLODE_CAR
        return true;
    }
    }
    return false;
}

void Proofs(uint16_t opcode, int handle, int v) { Cmd(opcode).I(handle).I(v).I(v).I(v).I(v).I(v).Run(); }

void Hold(int ped) {
    bool* on = g_on;
    bool god = on[(int)Toggle::GOD];
    if (god || g_was[(int)Toggle::GOD]) Proofs(0x02AB, ped, god);  // SET_CHAR_PROOFS
    // the most stars the game may give held at none, so none shows even for a frame; what it was comes back after
    static auto* most = (const int32_t*)game::Addr("_ZN7CWanted18MaximumWantedLevelE");
    static int was = 6;
    if (on[(int)Toggle::NEVER_WANTED]) {
        if (!g_was[(int)Toggle::NEVER_WANTED]) was = most && *most > 0 && *most <= 6 ? *most : 6;
        Cmd(0x01F0).I(0).Run();  // SET_MAX_WANTED_LEVEL
        Cmd(0x0110).I(0).Run();  // CLEAR_WANTED_LEVEL
    } else if (g_was[(int)Toggle::NEVER_WANTED]) {
        Cmd(0x01F0).I(was).Run();
    }
    if (on[(int)Toggle::FREEZE_CLOCK]) {
        if (!g_was[(int)Toggle::FREEZE_CLOCK]) {
            int32_t h = 12, m = 0;
            Cmd(0x00BF).Out(&h).Out(&m).Run();  // GET_TIME_OF_DAY
            g_hour = h, g_minute = m;
        }
        Cmd(0x00C0).I(g_hour).I(g_minute).Run();
    }
    bool tough = on[(int)Toggle::TOUGH_CAR];
    if (tough || g_was[(int)Toggle::TOUGH_CAR]) {
        int car = Car(ped);
        if (g_car && g_car != car && Cmd(0x056E).I(g_car).Run()) Proofs(0x02AC, g_car, 0);  // DOES_VEHICLE_EXIST
        g_car = tough ? car : 0;
        if (car) Proofs(0x02AC, car, tough);  // SET_CAR_PROOFS
    }
    auto change = [&](Toggle t) { return on[(int)t] || g_was[(int)t]; };
    if (change(Toggle::NO_TIRED)) Cmd(0x0330).I(0).I(on[(int)Toggle::NO_TIRED]).Run();          // SET_PLAYER_NEVER_GETS_TIRED
    if (change(Toggle::FAST_RELOAD)) Cmd(0x0331).I(0).I(on[(int)Toggle::FAST_RELOAD]).Run();    // SET_PLAYER_FAST_RELOAD
    if (change(Toggle::INVISIBLE)) Cmd(0x0337).I(ped).I(!on[(int)Toggle::INVISIBLE]).Run();     // SET_CHAR_VISIBLE
    if (change(Toggle::POLICE_IGNORE)) Cmd(0x01F7).I(0).I(on[(int)Toggle::POLICE_IGNORE]).Run();  // SET_POLICE_IGNORE_PLAYER
    if (change(Toggle::ALL_IGNORE)) Cmd(0x03BF).I(0).I(on[(int)Toggle::ALL_IGNORE]).Run();      // SET_EVERYONE_IGNORE_PLAYER
    // The screen effects are the renderer's own switches: forced on every frame, put back when let go. Only those the
    // phone's CPostEffects::MobileRender reads: it has no grain, fog or heat haze, and its CCTV crashes the game.
    static const char* const kEffects[] = {
        "_ZN12CPostEffects17m_bDarknessFilterE", "_ZN12CPostEffects14m_bNightVisionE",
        "_ZN12CPostEffects17m_bInfraredVisionE"};
    static uint8_t before[std::size(kEffects)];
    for (int i = 0; i < (int)std::size(kEffects); ++i) {
        const int t = (int)Toggle::DARKNESS + i;
        if (!change((Toggle)t)) continue;
        auto* flag = (uint8_t*)game::Addr(kEffects[i]);
        if (!flag) continue;
        if (on[t] && !g_was[t]) before[i] = *flag;
        *flag = on[t] ? 1 : before[i];
    }
    if (change(Toggle::KEEP_STUFF)) {  // the game's own switches, which some missions turn off too: put back as found
        static auto* death = (uint8_t*)game::Addr("_ZN10CGameLogic23bPenaltyForDeathAppliesE");
        static auto* arrest = (uint8_t*)game::Addr("_ZN10CGameLogic24bPenaltyForArrestAppliesE");
        static uint8_t wasDeath = 1, wasArrest = 1;
        const bool keep = on[(int)Toggle::KEEP_STUFF];
        if (death && arrest) {
            if (keep && !g_was[(int)Toggle::KEEP_STUFF]) wasDeath = *death, wasArrest = *arrest;
            *death = keep ? 0 : wasDeath;
            *arrest = keep ? 0 : wasArrest;
        }
    }
    for (int i = 0; i < (int)Toggle::COUNT; ++i) g_was[i] = g_on[i];
}

}  // namespace

int Player() {
    static auto find = game::Fn<void* (*)(int)>("_Z13FindPlayerPedi");
    static auto ref = game::Fn<int (*)(void*)>("_ZN6CPools9GetPedRefEP4CPed");
    void* me = find && ref ? find(-1) : nullptr;
    return me ? ref(me) : 0;
}

int Car(int ped) {
    if (!Cmd(0x00DF).I(ped).Run()) return 0;  // IS_CHAR_IN_ANY_CAR
    int32_t car = 0;
    Cmd(0x03C0).I(ped).Out(&car).Run();  // STORE_CAR_CHAR_IS_IN_NO_SAVE
    return car;
}

void SetDir(const std::string& dir) { g_dir = dir; }
const std::string& Dir() { return g_dir; }
const char* Why() { return g_why ? g_why : ""; }

void SetPlate(const std::string& text) { g_plate = text.substr(0, 8); }

bool RunNow(int ped, Act act, int value, float x, float y, float z) {
    g_why = nullptr;
    return Do(ped, {act, value, x, y, z, true});
}

std::string Blocked() {
    return coop_link::CheatsAllowed() ? std::string() : std::string("The host has turned off cheat codes.");
}

// as a typed cheat is counted: stat 137 and the game's own mark
void Count() {
    static auto increment = game::Fn<void (*)(uint16_t, float)>("_ZN6CStats13IncrementStatEtf");
    static auto* cheated = (uint8_t*)game::Addr("_ZN6CCheat19m_bHasPlayerCheatedE");
    if (increment) increment(137, 1.0f);
    if (cheated) *cheated = 1;
}

void Ask(Act act, int value, float x, float y, float z) { g_asked = {act, value, x, y, z, true}; }

bool On(int id) {
    if (id >= kFlag) return Flag(id - kFlag) && *Flag(id - kFlag);
    return g_on[id];
}

void Flip(int id) {
    if (id < kFlag) {
        g_on[id] = !g_on[id];
        return;
    }
    if (!Flag(id - kFlag)) return;
    Press(id - kFlag);
    if (*Flag(id - kFlag)) {
        g_flags.insert(id - kFlag);
        Count();
    } else {
        g_flags.erase(id - kFlag);
    }
}

const char* Result() { return g_result; }
const HandlingView& Handling() { return g_view; }

namespace {

// The PC menu's neon (its neon_sa.cpp): one soft glow laid on the ground as a shadow, as wide and long as the car
void (*o_shadows)(bool) = nullptr;

void StoreNeon() {
    if (g_neons.empty()) return;
    static auto vehicle = game::Fn<uint8_t* (*)(int)>("_ZN6CPools10GetVehicleEi");
    static auto colModel = game::Fn<const float* (*)(void*)>("_ZN7CEntity11GetColModelEv");
    static auto store = game::Fn<void (*)(uint8_t, void*, game::CVector*, float, float, float, float, int16_t, uint8_t, uint8_t,
                                          uint8_t, float, bool, float, void*, bool)>(
        "_ZN8CShadows23StoreShadowToBeRenderedEhP9RwTextureP7CVectorffffshhhfbfP15CRealTimeShadowb");
    static auto millis = (const uint32_t*)game::Addr("_ZN6CTimer22m_snTimeInMillisecondsE");
    void* texture = images::NeonTexture();
    if (!vehicle || !colModel || !store || !millis || !texture) return;
    uint32_t t = *millis;
    for (auto it = g_neons.begin(); it != g_neons.end();) {
        uint8_t* car = vehicle(it->first);
        if (!car) {  // gone from the world
            it = g_neons.erase(it);
            continue;
        }
        const NeonLook& look = it->second;
        ++it;
        const float* box = colModel(car);  // the bounding box first: min x, y, z
        const float* m = game::Field<const float*>(car, 0x18);  // right at 0, forward at 4, up at 8, position at 12
        if (!box || !m || m[10] < 0.0f) continue;               // on its roof: no glow
        float grow = look.pulse ? 0.3f * std::fabs((float)(t % 2000) / 1000.0f - 1.0f) : 0.0f;
        int r = (look.colour >> 16) & 255, g = (look.colour >> 8) & 255, b = look.colour & 255;
        if (look.rainbow) {
            float h = (float)(t % 6000) / 1000.0f;  // the colour wheel, once in six seconds
            auto part = [](float x) { return (int)(255.0f * std::fmin(1.0f, std::fmax(0.0f, std::fabs(x - 3.0f) - 1.0f))); };
            r = part(h), g = part(std::fmod(h + 4.0f, 6.0f)), b = part(std::fmod(h + 2.0f, 6.0f));
        }
        game::CVector at{m[12], m[13], m[14]};
        float length = -box[1] - grow, width = box[0] + grow;
        store(5, texture, &at, m[4] * length, m[5] * length, m[0] * width, m[1] * width, 180, (uint8_t)r, (uint8_t)g,
              (uint8_t)b, 2.0f, false, 1.0f, nullptr, true);
    }
}

// The game draws its stored shadows in two passes. The first (false) goes to the shadow mask at the higher shadow
// settings, where a colour only darkens, and is skipped altogether at the lowest one: a neon stored there never
// shows. The second (true) lays lights on the screen, but takes only a few textures, the explosion's among them. So
// the neons get a second pass of their own: alone in the list, with their texture standing in for the explosion's.
void RenderShadows(bool lights) {
    static auto* count = (uint16_t*)game::Addr("_ZN8CShadows25ShadowsStoredToBeRenderedE");
    static auto* list = (uint8_t*)game::Addr("_ZN8CShadows15asShadowsStoredE");
    static auto** explosion = (void**)game::Addr("gpShadowExplosionTex");
    void* texture = lights && !g_neons.empty() ? images::NeonTexture() : nullptr;
    if (texture && count && list && explosion && *count <= 48) {
        static uint8_t kept[48 * 64];
        uint16_t others = *count;
        memcpy(kept, list, (size_t)others * 64);
        void* real = *explosion;
        *count = 0;
        StoreNeon();
        *explosion = texture;
        o_shadows(true);  // also empties the list
        *explosion = real;
        memcpy(list, kept, (size_t)others * 64);
        *count = others;
    }
    o_shadows(lights);
}

void BigHead(uint8_t* ped) {
    static auto hierarchyOf = game::Fn<void* (*)(void*)>("_Z29GetAnimHierarchyFromSkinClumpP7RpClump");
    static auto matrices = game::Fn<uint8_t* (*)(void*)>("_Z30RpHAnimHierarchyGetMatrixArrayP16RpHAnimHierarchy");
    static auto indexOf = game::Fn<int (*)(void*, int)>("_Z17RpHAnimIDGetIndexP16RpHAnimHierarchyi");
    static auto scale = game::Fn<void* (*)(void*, const float*, int)>("_Z13RwMatrixScaleP11RwMatrixTagPK5RwV3d15RwOpCombineType");
    static auto* frame = (const uint32_t*)game::Addr("_ZN6CTimer14m_FrameCounterE");
    if (!hierarchyOf || !matrices || !indexOf || !scale || !frame) return;
    // once a frame for each ped: drawn twice (a reflection), the head would grow ninefold
    static std::map<const uint8_t*, uint32_t> done;
    if (done.size() > 512) done.clear();
    uint32_t& last = done[ped];
    if (last == *frame + 1) return;
    last = *frame + 1;
    uint8_t* clump = game::Field<uint8_t*>(ped, 0x20);  // CEntity::m_pRwObject
    if (!clump || *clump != 2) return;                   // rpCLUMP
    void* hierarchy = hierarchyOf(clump);
    uint8_t* array = hierarchy ? matrices(hierarchy) : nullptr;
    if (!array) return;
    static const float kBig[3] = {3.0f, 3.0f, 3.0f}, kThin[3] = {0.7f, 0.7f, 0.7f};
    if (g_on[(int)Toggle::THIN_BODY])  // the PC menu's: every bone of the body at seven tenths
        for (int bone = 1; bone <= 54; ++bone)
            if (int i = indexOf(hierarchy, bone); i >= 0) scale(array + i * 64, kThin, 1);
    if (g_on[(int)Toggle::BIG_HEAD])
        for (int bone = 5; bone <= 8; ++bone)
            if (int i = indexOf(hierarchy, bone); i >= 0) scale(array + i * 64, kBig, 1);  // rwCOMBINEPRECONCAT
}

// Big head, as the PC menu does it: the head's bones three times as large, right before a ped is drawn. The next
// animation update puts them back.
void (*o_pedRender)(uint8_t*) = nullptr;

void PedRender(uint8_t* ped) {
    if (g_on[(int)Toggle::BIG_HEAD] || g_on[(int)Toggle::THIN_BODY]) BigHead(ped);
    o_pedRender(ped);
}

}  // namespace

uint8_t* (*o_animBlock)(const char*) = nullptr;
// HAS_ANIMATION_LOADED reads the answer's loaded flag without a look: a name the game lacks crashed it (30.12 02:02)
uint8_t* AnimBlock(const char* name) {
    uint8_t* found = o_animBlock(name);
    if (found) return found;
    static const uintptr_t from = (uintptr_t)game::Addr("_ZN14CRunningScript25ProcessCommands1200To1299Ei");
    uintptr_t caller = (uintptr_t)__builtin_return_address(0);
    if (!from || caller < from || caller >= from + 0x18fc) return nullptr;  // everyone else checks for none
    static uint8_t none[64] = {};  // not loaded
    LOGI("Cheat-M: a script asked for the missing animation file '%s'", name ? name : "");
    return none;
}

void InstallBigHead() {
    if (!game::Hook("_ZN4CPed6RenderEv", (void*)PedRender, (void**)&o_pedRender)) LOGI("Cheat-M: big head hook failed");
}

void InstallAnimGuard() {
    if (!game::Hook("_ZN12CAnimManager17GetAnimationBlockEPKc", (void*)AnimBlock, (void**)&o_animBlock))
        LOGI("Cheat-M: the animation guard's hook failed");
}

void InstallNeon() {
    if (!game::Hook("_ZN8CShadows19RenderStoredShadowsEb", (void*)RenderShadows, (void**)&o_shadows))
        LOGI("Cheat-M: neon hook failed");
}

void Update() {
    Request r = std::exchange(g_asked, Request{});
    if (!Blocked().empty())
        for (bool& on : g_on) on = false;  // the switches let go below
    if (!Blocked().empty()) {
        g_neons.clear();
        GiveBackHandling();
        if (g_hudHidden) Cmd(0x0826).I(1).Run();
        if (g_radarHidden) Cmd(0x0581).I(1).Run();
        g_hudHidden = g_radarHidden = false;
        for (int flag : g_flags)
            if (Flag(flag) && *Flag(flag)) Press(flag);
        g_flags.clear();
    }
    bool held = false;
    for (int i = 0; i < (int)Toggle::COUNT; ++i) held = held || g_on[i] || g_was[i];
    cheattest::Update();
    int ped = Player();
    if (ped) Look(ped);
    if (!r.set && !held) return;
    if (!ped) return;
    if (held) Hold(ped);
    if (r.set && Blocked().empty()) Count();
    if (!r.set || !Blocked().empty()) return;
    LOGI("Cheat-M: action %d (%d)", (int)r.act, r.value);
    g_why = nullptr;
    bool done = Do(ped, r);
    g_result = done                     ? "Done"
               : r.act == Act::TELEPORT ? "You cannot teleport now"
                                        : g_why                    ? g_why
                                        : "You are not in a vehicle";
    LOGI("Cheat-M: action %d (%d), done %d", (int)r.act, r.value, done);
}

}  // namespace coop::cheatm
