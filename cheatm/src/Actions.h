#pragma once
// Cheat-M: the player, vehicle, weapon, teleport and world actions, run as script commands on the game's thread.
// Inspired by user-grinch/Cheat-Menu, written for the phone.
#include <string>

namespace coop::cheatm {

enum class Act {
    HEAL, ARMOUR, MONEY, CLEAR_WANTED, SET_WANTED, TELEPORT, WEAPON, REMOVE_WEAPONS,
    FIX_CAR, STOP_CAR, BOOST_CAR, SET_HOUR, WEATHER, WEATHER_FREE, GAME_SPEED,
    PAINT, PAINT_RANDOM, NITRO, DOORS_OPEN, DOORS_CLOSE, FLIP_CAR, NEON,
    PAINTJOB, HYDRAULICS, SPAWN, SKIN, TP_MARKER, SAVE_PLACE, LOAD_PLACE, CAR_DENSITY, PED_DENSITY, JETPACK,
    LIGHTS, SIREN, DOOR_LOCK, BLOW_UP, HUD, RADAR, STATS, BLOW_ALL, KILL, COPY_COORDS,
    HANDLING, HANDLING_PRESET,  // HANDLING: a Tune * 2 (+1: more); HANDLING_PRESET: a Preset
    CLOTHES, UNDRESS,  // CLOTHES: kClothes' index; UNDRESS: a body part, -1 all of them
    ANIM, ANIM_STOP  // ANIM: the value is kAnims' index, x != 0 loops, y != 0 over the upper body only
};
enum class Toggle { GOD, NEVER_WANTED, FREEZE_CLOCK, TOUGH_CAR, NO_TIRED, FAST_RELOAD, INVISIBLE, POLICE_IGNORE, ALL_IGNORE, BIG_HEAD, SPAWN_GROUNDED, THIN_BODY,
    DARKNESS, NIGHT_VISION, THERMAL,  // the screen effects, in Hold()'s order
    KEEP_STUFF,  // weapons and money stay after being wasted or busted
    COUNT };
// a switch of the menu: a Toggle, or kFlag + the index of one of the game's own cheats (CCheat::m_aCheatsActive)
constexpr int kFlag = 100;
constexpr int kNeonPulse = -1, kNeonRainbow = -2;     // Act::NEON's values that are no colour
constexpr int kStatsWeapons = -1, kStatsDriving = -2;  // Act::STATS: a group, else one stat's number

void SetPlate(const std::string& text);  // of the vehicles spawned from now on, empty: the game's own
void InstallBigHead();  // the hook that draws Toggle::BIG_HEAD and THIN_BODY
std::string Blocked();  // the host has turned cheats off
void Ask(Act act, int value = 0, float x = 0, float y = 0, float z = 0);  // done at the next Update
bool On(int id);
void Flip(int id);
void InstallNeon();
void InstallAnimGuard();  // a script that asks about an animation file the game does not have no longer crashes it
void Update();  // game thread; counts each action as a cheat
// the handling of the vehicle the player is in, as the PC menu's editor changes it: every vehicle of its model shares it
enum class Tune { POWER, TOP_SPEED, BRAKES, GRIP, SLIDE, STEERING, INERTIA, COUNT };
enum class Preset { RESET, RACE, DRAG, DRIFT, OFFROAD, FWD, RWD, AWD };
struct HandlingView {
    bool car = false;
    int percent[(int)Tune::COUNT] = {};  // of the model's own value
    char drive = 0;                      // 'F', 'R' or '4'
};
const HandlingView& Handling();
const char* Result();  // what came of the last action, "" before the first
void SetDir(const std::string& dir);  // where the saved places and the test's log go
const std::string& Dir();
// for the test of every feature (Test.cpp), game thread
int Player();
int Car(int ped);
bool RunNow(int ped, Act act, int value = 0, float x = 0, float y = 0, float z = 0);
const char* Why();

}  // namespace coop::cheatm
