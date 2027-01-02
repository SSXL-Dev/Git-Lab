// libControls.so: keyboard and mouse for GTA SA on the phone. The mouse is held while the game is played and turns the
// camera; the keys and buttons answer the game's own pad questions, laid out as on the PC.
#include <jni.h>
#include <mod/amlmod.h>
#include <sys/stat.h>
#include <time.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>

#include <dlfcn.h>
#include <elf.h>
#include <link.h>
#include <set>
#include <utility>

#include "Keys.h"

static ModInfo modinfoLocal("net.ssxl.controls", "Controls", "0.3.6.1", "SSXL-Dev");
ModInfo* modinfo = &modinfoLocal;
extern "C" JNIEXPORT ModInfo* __GetModInfo() { return modinfo; }
IAML* aml = nullptr;
struct AMLInitStub {
    AMLInitStub() { aml = (IAML*)GetInterface("AMLInterface"); }
};
AMLInitStub amlStub __attribute__((init_priority(101)));
NEEDGAME(com.rockstargames.gtasa)

// the Java side, made into classes.dex by build.py
asm(".pushsection .rodata\n.global hid_dex\n.hidden hid_dex\nhid_dex:\n.incbin \"" HID_DEX
    "\"\n.global hid_dex_end\n.hidden hid_dex_end\nhid_dex_end:\n.popsection\n");
extern "C" const uint8_t hid_dex[], hid_dex_end[];

// the PC game's fonts, taken at build time from the SA:COOP sources
#define EMBED(name, file) \
    asm(".pushsection .rodata\n.global " #name "\n.hidden " #name "\n" #name ":\n.incbin \"" file \
        "\"\n.global " #name "_end\n.hidden " #name "_end\n" #name "_end:\n.popsection\n"); \
    extern "C" const uint8_t name[], name##_end[]
EMBED(font_gothic, FONT_DIR "/sa-gothic.ttf");
EMBED(font_menu, FONT_DIR "/sa-menu.ttf");
EMBED(font_text, FONT_DIR "/sa-text.ttf");

namespace {

FILE* g_log = nullptr;
std::mutex g_logMutex;
std::string g_dir;

void Log(const char* format, ...) {
    std::lock_guard<std::mutex> lock(g_logMutex);
    if (!g_log) return;
    time_t now = time(nullptr);
    tm t{};
    localtime_r(&now, &t);
    fprintf(g_log, "[%02d:%02d:%02d] ", t.tm_hour, t.tm_min, t.tm_sec);
    va_list args;
    va_start(args, format);
    vfprintf(g_log, format, args);
    va_end(args);
    fputc('\n', g_log);
    fflush(g_log);
}

int64_t NowMs() {
    timespec t{};
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

// controls.ini, and the Ctrl+Home menu; the order is the menu's numbers
float g_settingsValue[] = {1.0f, 0, 1, 1, 25.0f, 1, 0, 1};
constexpr const char* kSettingName[] = {"sensitivity", "invert_y", "hide_buttons", "free_camera", "max_low", "block_touch", "steer_mouse", "fly_mouse"};
constexpr int kSettingCount = 8;
float& g_sensitivity = g_settingsValue[0];
float& g_invertY = g_settingsValue[1];
float& g_hideButtons = g_settingsValue[2];
float& g_freeCamera = g_settingsValue[3];
float& g_maxLow = g_settingsValue[4];  // degrees the follow camera may go under the player, looking up
float& g_steerMouse = g_settingsValue[6];
float& g_flyMouse = g_settingsValue[7];

std::atomic<int64_t> g_mouseMovedMs{0};  // the car's camera goes back behind it once the mouse rests
float g_stickX = 0, g_stickY = 0;        // the mouse as a stick, when it steers or flies (-128..128)
bool g_mouseIsStick = false;

void SaveSettings() {
    if (FILE* out = fopen((g_dir + "controls.ini").c_str(), "w")) {
        for (int i = 0; i < kSettingCount; ++i) fprintf(out, "%s=%.2f\n", kSettingName[i], g_settingsValue[i]);
        fclose(out);
    }
}
std::atomic<bool> g_held{false};  // the mouse is ours: it is being played with a mouse, not with the screen
std::atomic<bool> g_present{false};  // a keyboard or a mouse is attached (and F1 has not set it aside)
uint8_t* g_menu = nullptr;           // gMobileMenu

std::atomic<int64_t> g_hudMs{0};  // when the HUD was last drawn: the game is being played
std::mutex g_mouseMutex;
float g_dx = 0, g_dy = 0;  // gathered since the last frame
int g_events = 0;          // for the log

bool (*o_tick)(float) = nullptr;
void (*o_hud)() = nullptr;
uint8_t* g_camera = nullptr;  // TheCamera

// With the mouse held the touch buttons are not drawn, as with a gamepad. The two widgets that show rather than press
// stay: the weapon, health and money (160) and the radar (161). The others are out of CTouchInterface::m_pWidgets (190
// of them) for the length of the draw only.
void (*o_drawButtons)(bool) = nullptr;
void** g_widgets = nullptr;

void DrawButtons(bool arg) {
    if (!g_hideButtons || !g_present || !g_widgets) return o_drawButtons(arg);
    constexpr int kCount = 190, kPlayerInfo = 160, kRadar = 161;
    void* kept[kCount];
    memcpy(kept, g_widgets, sizeof kept);
    for (int i = 0; i < kCount; ++i)
        if (i != kPlayerInfo && i != kRadar) g_widgets[i] = nullptr;
    o_drawButtons(arg);
    memcpy(g_widgets, kept, sizeof kept);
}

// The follow cameras swing back behind the player by themselves. These are the words of Process_FollowPed_SA and then
// Process_FollowCar_SA that the PCCamera mod writes over while a finger is on the screen, at this build's places (the
// pairs as the SA:COOP mod lists them for 2.11.311). At load the game holds one word of each pair: the other one keeps
// the camera where it was left. A mouse is not a finger, so they are written here while the mouse is held.
struct LookWord {
    uint32_t at, one, two;
};
constexpr LookWord kLook[] = {
    {0x457448, 0xBD40970A, 0x1E20294A}, {0x457D94, 0xBD408A81, 0xBD408A80}, {0x457D98, 0xBC5803A0, 0xBC5803A1},
    {0x457E0C, 0xBD40032D, 0xBD400320}, {0x45772C, 0x1E2C100E, 0x1E21CC0E}, {0x457E10, 0x1F0E3528, 0x1E2029C8},
    {0x4549DC, 0x1E20418E, 0x1E2129CE}, {0x4550D0, 0x14000009, 0x5400012D}, {0x45552C, 0x1F01080F, 0x1F013C0F},
    {0x455588, 0x1E204121, 0x1F012441}, {0x455530, 0x1E210800, 0xBD4023E0},
};
constexpr int kLookCount = sizeof kLook / sizeof kLook[0];
uintptr_t g_base = 0;
uint32_t g_gameWord[kLookCount];
bool g_lookKnown = false, g_lookOurs = false;

// before any other mod has run: what the game has at those places
void ReadLook() {
    for (int i = 0; i < kLookCount; ++i) {
        uint32_t word = *(uint32_t*)(g_base + kLook[i].at);
        if (word != kLook[i].one && word != kLook[i].two) {
            Log("free camera: not this build (0x%X holds %08X)", kLook[i].at, word);
            return;
        }
        g_gameWord[i] = word;
    }
    g_lookKnown = true;
}

void SetLook(bool stay) {
    if (!g_lookKnown || (!stay && !g_lookOurs)) return;  // another mod's words are left alone
    for (int i = 0; i < kLookCount; ++i) {
        uint32_t* place = (uint32_t*)(g_base + kLook[i].at);
        uint32_t word = stay ? kLook[i].one ^ kLook[i].two ^ g_gameWord[i] : g_gameWord[i];
        if (*place == word) continue;
        aml->Write((uintptr_t)place, (uintptr_t)&word, sizeof word);
        __builtin___clear_cache((char*)place, (char*)(place + 1));
    }
    g_lookOurs = stay;
}

void LimitCamera(uint8_t* cam);
using Follow = void (*)(void*, const void*, float, float, float, bool);
Follow o_followPed = nullptr, o_followCar = nullptr;
void FollowPed(void* cam, const void* target, float a, float b, float c, bool d) {
    SetLook(g_held && g_freeCamera != 0);
    if (g_held) LimitCamera((uint8_t*)cam);
    o_followPed(cam, target, a, b, c, d);
}
void FollowCar(void* cam, const void* target, float a, float b, float c, bool d) {
    // as on the PC: the camera stays where the mouse left it, and goes back behind the car when the mouse rests
    SetLook(g_held && g_freeCamera != 0 && NowMs() - g_mouseMovedMs < 1500);
    if (g_held) LimitCamera((uint8_t*)cam);
    o_followCar(cam, target, a, b, c, d);
}

// Each kind of widget the game makes, once, by its class: to find the ones a keyboard player has no use for
void NoteWidgets() {
    if (!g_widgets) return;
    static std::set<std::pair<int, void*>> seen;
    for (int i = 0; i < 190; ++i) {
        void* widget = g_widgets[i];
        if (!widget || !seen.insert({i, *(void**)widget}).second) continue;
        Dl_info info{};
        dladdr(*(void**)widget, &info);
        Log("widget %d: %s", i, info.dli_sname ? info.dli_sname : "?");
    }
}

// The follow cameras (on foot 4, behind a car 18) go under the ground when they look up far: the legs are then seen
// from below. Their pitch (positive looks up) is held under max_low; aiming keeps the whole range.
void LimitCamera(uint8_t* cam) {
    uint16_t mode = *(uint16_t*)(cam + 0x0E);
    float& pitch = *(float*)(cam + 0x84);
    float high = g_maxLow * 0.0174533f;
    if ((mode == 4 || mode == 18) && pitch > high) pitch = high;
}

// The PC's aim button. The touch game aims freely while the player's free-aim bit is up (CPlayerPed + 0x540, its data's
// 0x48, bit 3) and its targeting option is free aim (MobileSettings::settings + 0x100 = 1; with lock-on it takes the bit
// down again): both are so while the button is held, as the SA:COOP mod does for its copies.
void* (*g_findPlayer)(int) = nullptr;
void* (*g_findVehicle)(int, bool) = nullptr;
void* (*g_getPad)(int) = nullptr;
uint8_t* g_mobileSettings = nullptr;

void Aim() {
    static bool aiming = false;
    static int32_t targetingWas = 0;
    void* ped = g_findPlayer ? g_findPlayer(-1) : nullptr;
    void* pad = g_getPad ? g_getPad(0) : nullptr;
    bool want = keys::Aiming() && g_held && ped && pad && g_mobileSettings && *(uint16_t*)((uint8_t*)pad + 0x110) == 0 &&
                !(g_findVehicle && g_findVehicle(-1, false));
    if (!want && !aiming) return;
    uint8_t* data = ped ? *(uint8_t**)((uint8_t*)ped + 0x540) : nullptr;
    int32_t* targeting = (int32_t*)(g_mobileSettings + 0x100);
    if (want && !aiming) targetingWas = *targeting;
    *targeting = want ? 1 : targetingWas;
    if (data) {
        uint16_t& flags = *(uint16_t*)(data + 0x48);
        flags = (uint16_t)(want ? flags | 8 : flags & ~8);
    }
    aiming = want;
}

// Cutscenes: the mouse stays held, so the Skip button is not drawn, and Space or Enter skips as on the PC
const bool* g_cutscene = nullptr;
bool InCutscene() { return g_cutscene && *g_cutscene; }

// The game's one question "was Skip pressed": cutscenes and the scripts' skippable scenes and trips all ask it
bool (*o_skip)() = nullptr;
bool SkipAsked() {
    bool was = o_skip();
    if (!g_present || !keys::SkipPressed()) return was;
    static int said = 0;
    if (said < 20) ++said, Log("skip answered by a key");
    return true;
}

// The Skip button is not among the ones DrawAll draws: CHud::DrawAfterFade draws widget 41 by itself
void (*o_drawButton)(void*) = nullptr;
void DrawButton(void* widget) {
    if (g_hideButtons && g_present && g_widgets && widget == g_widgets[41]) return;
    o_drawButton(widget);
}

bool (*o_pressed)(int, void*, int) = nullptr;
bool Pressed(int id, void* at, int frames) {
    bool was = o_pressed(id, at, frames);
    if (was || !g_present || !keys::WidgetPressed(id)) return was;
    static int said = 0;
    if (said < 30) ++said, Log("button %d pressed by a key", id);
    return true;
}

void HudDraw() {
    o_hud();
    g_hudMs = NowMs();
}

// The camera is turned by writing its angles. TheCamera of 2.11.311: the active CCam's number at 0x5F, the CCams from
// 0x178, 0x228 each; in a CCam the mode is at 0x0E, the pitch at 0x84, the field of view at 0x8C, the heading at 0x94
// (read off the SA:COOP mod's source). The game keeps its own limits on the angles.
void TurnCamera(float dx, float dy) {
    if (!g_camera || (dx == 0.0f && dy == 0.0f) || NowMs() - g_hudMs > 300) return;
    uint8_t* cam = g_camera + 0x178 + (g_camera[0x5F] % 3) * 0x228;
    float fov = *(float*)(cam + 0x8C);
    float perCount = 0.0025f * g_sensitivity * (fov > 1.0f && fov < 140.0f ? fov / 70.0f : 1.0f);  // slower zoomed in
    float& heading = *(float*)(cam + 0x94);
    float& pitch = *(float*)(cam + 0x84);
    heading = std::remainder(heading - dx * perCount, 6.2831853f);
    pitch = std::clamp(pitch - (g_invertY != 0 ? -dy : dy) * perCount, -1.3f, 1.3f);
    LimitCamera(cam);
}

// 0x738 of a CVehicle: 3 a helicopter, 4 a plane
bool Flies(void* car) {
    int32_t type = *(int32_t*)((uint8_t*)car + 0x738);
    return type == 3 || type == 4;
}

// The radio's own buttons leave their presses in the track manager (0x6C up, 0x70 down) for CheckForStationRetune
void (*o_retune)(void*) = nullptr;
void Retune(void* radio) {
    int way = keys::TakeRadio();
    if (way && g_held && !keys::StationsAsked()) {
        ++*(int32_t*)((uint8_t*)radio + (way > 0 ? 0x6C : 0x70));
        Log("radio %s", way > 0 ? "next" : "previous");
    }
    o_retune(radio);
}

// The buttons with no pad question of their own (camera, zoom, sub-mission...) are asked by number
bool (*o_released)(int, void*, int) = nullptr;
bool Released(int id, void* at, int frames) {
    bool was = o_released(id, at, frames);
    if (!g_present || !keys::WidgetReleased(id)) return was;
    static int said = 0;
    if (said < 30) ++said, Log("button %d answered by a key", id);
    return true;
}
bool (*o_touched)(int, void*, int) = nullptr;
bool Touched(int id, void* at, int frames) {
    bool was = o_touched(id, at, frames);
    return was || (g_present && keys::WidgetTouched(id));
}

// The phone's tips draw a touch button where the text says ~widget_name~: with the mouse held the key is written there.
// The game keeps the pointer it is given, so the new text lives in a ring of buffers.
uint16_t* WithKeys(uint16_t* text) {
    if (!text || !g_present) return text;
    static uint16_t ring[24][800];
    static int next = 0;
    uint16_t* out = ring[next];
    size_t n = 0, i = 0;
    bool changed = false;
    bool inVehicle = g_findVehicle && g_findVehicle(-1, false);
    while (text[i] && n < 780) {
        if (text[i] == '~') {
            // "~m~~widget_x~" or "~widget_x~"
            size_t at = i;
            if (text[at + 1] == 'm' && text[at + 2] == '~' && text[at + 3] == '~') at += 3;
            std::string name;
            size_t j = at + 1;
            while (text[j] && text[j] != '~' && text[j] < 128 && name.size() < 48) name += (char)text[j++];
            if (text[j] == '~' && name.compare(0, 7, "widget_") == 0) {
                std::string key = keys::TipKey(name.substr(7), inVehicle);
                if (!key.empty()) {
                    for (char c : "~h~" + key + "~s~") out[n++] = (uint8_t)c;
                    i = j + 1;
                    changed = true;
                    continue;
                }
                Log("tip: no key for %s", name.c_str());
            }
        }
        out[n++] = text[i++];
    }
    if (!changed || text[i]) return text;
    out[n] = 0;
    next = (next + 1) % 24;
    return out;
}

void (*o_help)(const char*, uint16_t*, bool, bool, bool, uint32_t) = nullptr;
void Help(const char* key, uint16_t* text, bool a, bool b, bool c, uint32_t d) { o_help(key, WithKeys(text), a, b, c, d); }
void (*o_message)(const char*, uint16_t*, uint32_t, uint16_t, bool) = nullptr;
void Message(const char* key, uint16_t* text, uint32_t time, uint16_t flag, bool brief) {
    o_message(key, WithKeys(text), time, flag, brief);
}
void (*o_messageQ)(const char*, uint16_t*, uint32_t, uint16_t, bool) = nullptr;
void MessageQ(const char* key, uint16_t* text, uint32_t time, uint16_t flag, bool brief) {
    o_messageQ(key, WithKeys(text), time, flag, brief);
}

// The names of the game's functions that the parts still missing would need, into symbols.txt
int ListSymbols(dl_phdr_info* info, size_t, void* out) {
    if (!info->dlpi_name || !strstr(info->dlpi_name, "libGame.so")) return 0;
    const Elf64_Sym* symbols = nullptr;
    const char* strings = nullptr;
    const uint32_t* gnu = nullptr;
    for (int i = 0; i < info->dlpi_phnum; ++i) {
        if (info->dlpi_phdr[i].p_type != PT_DYNAMIC) continue;
        for (auto* d = (const Elf64_Dyn*)(info->dlpi_addr + info->dlpi_phdr[i].p_vaddr); d->d_tag != DT_NULL; ++d) {
            uintptr_t p = d->d_un.d_ptr;
            if (p < info->dlpi_addr) p += info->dlpi_addr;
            if (d->d_tag == DT_SYMTAB) symbols = (const Elf64_Sym*)p;
            if (d->d_tag == DT_STRTAB) strings = (const char*)p;
            if (d->d_tag == DT_GNU_HASH) gnu = (const uint32_t*)p;
        }
    }
    if (!symbols || !strings || !gnu) return 1;
    uint32_t buckets = gnu[0], first = gnu[1], bloom = gnu[2], last = 0;
    const uint32_t* bucket = gnu + 4 + bloom * 2;
    const uint32_t* chain = bucket + buckets;
    for (uint32_t i = 0; i < buckets; ++i) last = std::max(last, bucket[i]);
    if (last < first) return 1;
    while (!(chain[last - first] & 1)) ++last;
    static const char* const kWords[] = {"CPad", "CameraMode", "CamControl", "Radio", "GroupControl", "TripSkip",
                                         "Waypoint", "TargetBlip", "MobileMenu", "MapScreen", "GangControl", "SubMission"};
    for (uint32_t i = first; i <= last; ++i) {
        const char* name = strings + symbols[i].st_name;
        for (const char* word : kWords)
            if (strstr(name, word)) {
                fprintf((FILE*)out, "%s\n", name);
                break;
            }
    }
    return 1;
}
void WriteSymbols() {
    if (FILE* out = fopen((g_dir + "symbols.txt").c_str(), "w")) {
        dl_iterate_phdr(ListSymbols, out);
        fclose(out);
    }
}

bool Tick(float step) {
    float dx, dy;
    {
        std::lock_guard<std::mutex> lock(g_mouseMutex);
        dx = g_dx, dy = g_dy;
        g_dx = g_dy = 0;
    }
    void* car = g_findVehicle ? g_findVehicle(-1, false) : nullptr;
    keys::Frame(car != nullptr);
    NoteWidgets();
    if (dx != 0 || dy != 0) g_mouseMovedMs = NowMs();
    g_mouseIsStick = g_held && car && (Flies(car) ? g_flyMouse != 0 : g_steerMouse != 0);
    if (g_mouseIsStick) {
        // the stick stays where the mouse put it and comes back to the middle slowly
        g_stickX = std::clamp(g_stickX * 0.94f + dx * g_sensitivity, -128.0f, 128.0f);
        g_stickY = Flies(car) ? std::clamp(g_stickY * 0.94f + (g_invertY != 0 ? -dy : dy) * g_sensitivity, -128.0f, 128.0f) : 0;
        if (!Flies(car)) dx = 0;
        else dx = dy = 0;
    } else {
        g_stickX = g_stickY = 0;
    }
    keys::Stick(g_mouseIsStick ? (int)g_stickX : 0, g_mouseIsStick ? (int)g_stickY : 0);
    TurnCamera(dx, dy);
    Aim();
    static int64_t last = 0;
    if (NowMs() - last > 5000) {
        last = NowMs();
        int walk, drive, aim;
        keys::Asked(walk, drive, aim);
        if (g_events || walk || drive || aim)
            Log("mouse events %d, camera mode %d, the game asked: walk %d, drive %d, aim %d", g_events,
                g_camera ? *(uint16_t*)(g_camera + 0x178 + (g_camera[0x5F] % 3) * 0x228 + 0x0E) : -1, walk, drive, aim);
        g_events = 0;
    }
    return o_tick(step);
}

jboolean InGame(JNIEnv*, jclass) { return NowMs() - g_hudMs < 300 || InCutscene(); }

// A menu of the game's is open (its own test, as CGame's idle asks it): the pointer belongs to it. Everywhere else,
// the loading screen too, the mouse is held and unseen.
jboolean MenuOpen(JNIEnv*, jclass) {
    if (!g_menu) return !(NowMs() - g_hudMs < 300 || InCutscene());
    return *(int32_t*)(g_menu + 0x24) != 0 || *(void**)(g_menu + 0x30) != nullptr;
}
void Present(JNIEnv*, jclass, jboolean is) { g_present = is; }

jfloat Get(JNIEnv*, jclass, jint i) { return i >= 0 && i < kSettingCount ? g_settingsValue[i] : 0; }
jint Bound(JNIEnv*, jclass, jint page, jint action, jint slot) { return keys::Bound(page, action, slot); }
void Bind(JNIEnv*, jclass, jint page, jint action, jint code) { keys::Bind(page, action, code); }
void Defaults(JNIEnv*, jclass) { keys::Defaults(); }
jint Rows(JNIEnv*, jclass, jint page) { return keys::Count(page); }
jstring Title(JNIEnv* env, jclass, jint page, jint action) { return env->NewStringUTF(keys::Title(page, action)); }
jstring Name(JNIEnv* env, jclass, jint code) { return env->NewStringUTF(keys::Name(code).c_str()); }
void Set(JNIEnv*, jclass, jint i, jfloat value) {
    if (i < 0 || i >= kSettingCount) return;
    g_settingsValue[i] = value;
    SaveSettings();
}

void Mouse(JNIEnv*, jclass, jfloat dx, jfloat dy, jint buttons, jfloat wheel) {
    {
        std::lock_guard<std::mutex> lock(g_mouseMutex);
        g_dx += dx, g_dy += dy;
    }
    ++g_events;
    static int was = 0;
    if (buttons != was) was = buttons, Log("mouse buttons %d", buttons);
    keys::Buttons(buttons);
    if (wheel != 0) keys::Wheel(wheel), Log("mouse wheel %.1f", wheel);
}

void Key(JNIEnv*, jclass, jint code, jboolean down) {
    keys::Set(code, down);
    static int logged = 0;
    if (down && logged < 200) ++logged, Log("key %d", code);
}

void Clear(JNIEnv*, jclass) { keys::Clear(); }

void Captured(JNIEnv*, jclass, jboolean has) { g_held = has; }

void Note(JNIEnv* env, jclass, jstring line) {
    if (const char* s = env->GetStringUTFChars(line, nullptr)) {
        Log("%s", s);
        env->ReleaseStringUTFChars(line, s);
    }
}

bool Failed(JNIEnv* env, const char* what) {
    if (!env->ExceptionCheck()) return false;
    env->ExceptionDescribe();
    env->ExceptionClear();
    Log("Java: %s failed", what);
    return true;
}

// Java can only load a typeface from a file.
void WriteFonts() {
    const std::string folder = g_dir + "fonts/";
    mkdir(folder.c_str(), 0775);
    const struct {
        const char* file;
        const uint8_t *from, *to;
    } fonts[] = {{"sa-gothic.ttf", font_gothic, font_gothic_end},
                 {"sa-menu.ttf", font_menu, font_menu_end},
                 {"sa-text.ttf", font_text, font_text_end}};
    for (const auto& font : fonts)
        if (FILE* out = fopen((folder + font.file).c_str(), "wb")) {
            fwrite(font.from, 1, font.to - font.from, out);
            fclose(out);
        } else {
            Log("could not write %s", font.file);
        }
}

jstring Folder(JNIEnv* env, jclass) { return env->NewStringUTF(g_dir.c_str()); }

// classes.dex from memory, its natives registered, HidView.start(context)
bool StartJava() {
    JNIEnv* env = aml->GetJNIEnvironment();
    jobject context = env ? aml->GetAppContextObject() : nullptr;
    if (!context) {
        Log("no Java environment or context");
        return false;
    }
    jobject buffer = env->NewDirectByteBuffer((void*)hid_dex, hid_dex_end - hid_dex);
    jclass contextClass = env->GetObjectClass(context);
    jmethodID getLoader = env->GetMethodID(contextClass, "getClassLoader", "()Ljava/lang/ClassLoader;");
    jobject parent = env->CallObjectMethod(context, getLoader);
    jclass loaderClass = env->FindClass("dalvik/system/InMemoryDexClassLoader");
    if (Failed(env, "InMemoryDexClassLoader")) return false;
    jmethodID make = env->GetMethodID(loaderClass, "<init>", "(Ljava/nio/ByteBuffer;Ljava/lang/ClassLoader;)V");
    jobject loader = env->NewObject(loaderClass, make, buffer, parent);
    if (Failed(env, "loading the dex")) return false;
    jmethodID load = env->GetMethodID(loaderClass, "loadClass", "(Ljava/lang/String;)Ljava/lang/Class;");
    jclass view = (jclass)env->CallObjectMethod(loader, load, env->NewStringUTF("net.ssxl.hid.HidView"));
    if (Failed(env, "loading HidView")) return false;
    const JNINativeMethod natives[] = {
        {(char*)"inGame", (char*)"()Z", (void*)InGame},
        {(char*)"mouse", (char*)"(FFIF)V", (void*)Mouse},
        {(char*)"key", (char*)"(IZ)V", (void*)Key},
        {(char*)"note", (char*)"(Ljava/lang/String;)V", (void*)Note},
        {(char*)"clear", (char*)"()V", (void*)Clear},
        {(char*)"captured", (char*)"(Z)V", (void*)Captured},
        {(char*)"menuOpen", (char*)"()Z", (void*)MenuOpen},
        {(char*)"present", (char*)"(Z)V", (void*)Present},
        {(char*)"get", (char*)"(I)F", (void*)Get},
        {(char*)"set", (char*)"(IF)V", (void*)Set},
        {(char*)"bound", (char*)"(III)I", (void*)Bound},
        {(char*)"bind", (char*)"(III)V", (void*)Bind},
        {(char*)"defaults", (char*)"()V", (void*)Defaults},
        {(char*)"rows", (char*)"(I)I", (void*)Rows},
        {(char*)"title", (char*)"(II)Ljava/lang/String;", (void*)Title},
        {(char*)"name", (char*)"(I)Ljava/lang/String;", (void*)Name},
        {(char*)"folder", (char*)"()Ljava/lang/String;", (void*)Folder},
    };
    env->RegisterNatives(view, natives, sizeof natives / sizeof natives[0]);
    if (Failed(env, "registering")) return false;
    WriteFonts();
    jmethodID start = env->GetStaticMethodID(view, "start", "(Landroid/content/Context;)V");
    env->CallStaticVoidMethod(view, start, context);
    return !Failed(env, "start");
}

// These jump back into their own first 16 bytes, which an inline hook overwrites: the game then runs the hook's address
// as code and crashes (SIGILL at +8). They are only ever called through the PLT, so their GOT slot is changed instead.
// Offsets are libGame.so 2.11.311 (arm64): the function, and its slot.
struct SlotHook {
    const char* symbol;
    uintptr_t function, slot;
};
constexpr SlotHook kSlotHooks[] = {
    {"_ZN4CPad19GetLookBehindForPedEv", 0x49d5cc, 0x845438},
    {"_ZN4CPad12DuckJustDownEP4CPed", 0x49f018, 0x846890},
    {"_ZN4CPad12JumpJustDownEv", 0x49f318, 0x8468c0},
    {"_ZN4CPad27GroupControlForwardJustDownEb", 0x4a0538, 0x846920},
    {"_ZN4CPad24GroupControlBackJustDownEb", 0x4a0588, 0x846928},
};

// Never falls back to an inline hook: on another build the key is left out rather than crashing the game.
bool HookSlot(const SlotHook& h, uintptr_t at, void* hook, void** original) {
    if (!g_base || at != g_base + h.function) return false;
    void** slot = (void**)(g_base + h.slot);
    if (!*slot) return false;
    // What the slot holds now is the function, or another mod's hook on it, which stays in the chain.
    *original = *slot;
    void* previous = nullptr;
    aml->HookPLT((void*)slot, hook, &previous);
    return *slot == hook;
}

bool Hook(void* game, const char* symbol, void* hook, void** original) {
    uintptr_t at = aml->GetSym(game, symbol);
    for (const SlotHook& h : kSlotHooks)
        if (!strcmp(symbol, h.symbol)) {
            bool done = at && HookSlot(h, at, hook, original);
            Log("hook %s (got): %s", symbol, done ? "ok" : "skipped");
            return done;
        }
    bool ok = at && aml->Hook((void*)at, hook, original) && *original;
    Log("hook %s: %s", symbol, ok ? "ok" : "FAILED");
    return ok;
}

}  // namespace

bool g_ready = false;

// Before the other mods load: our pad hooks are then the innermost ones, and another mod that answers these questions for
// its own peds (SA:COOP's copies of the other players) is asked first.
ON_MOD_PRELOAD() {

    if (const char* files = aml ? aml->GetAndroidDataPath() : nullptr) {
        g_dir = files;
        if (!g_dir.empty() && g_dir.back() != '/') g_dir += '/';
        mkdir((g_dir + "modloader").c_str(), 0775);
        // an older build's folder and files are moved to their new names
        rename((g_dir + "PCControls").c_str(), (g_dir + "modloader/Controls").c_str());
        g_dir += "modloader/Controls/";
        mkdir(g_dir.c_str(), 0775);
        if (FILE* f = fopen((g_dir + "controls.ini").c_str(), "r")) fclose(f);
        else rename((g_dir + "pccontrols.ini").c_str(), (g_dir + "controls.ini").c_str());
        chmod(g_dir.c_str(), 0775);
        g_log = fopen((g_dir + "controls.log").c_str(), "w");
    }
    Log("Controls 0.3.6.1 loaded, built " __DATE__ " " __TIME__);
    if (FILE* f = fopen((g_dir + "controls.ini").c_str(), "r")) {
        char line[64];
        while (fgets(line, sizeof line, f))
            for (int i = 0; i < kSettingCount; ++i) {
                size_t n = strlen(kSettingName[i]);
                if (!strncmp(line, kSettingName[i], n) && line[n] == '=') sscanf(line + n + 1, "%f", &g_settingsValue[i]);
            }
        fclose(f);
    } else {
        SaveSettings();
    }
    if (FILE* f = fopen((g_dir + "keys.ini").c_str(), "r")) fclose(f);
    else rename((g_dir + "pccontrols_keys.ini").c_str(), (g_dir + "keys.ini").c_str());
    keys::Load(g_dir + "keys.ini");
    void* game = aml ? aml->GetLibHandle("libGame.so") : nullptr;
    if (!game) {
        Log("libGame.so is not there: this is for GTA SA 2.11");
        return;
    }
    g_base = aml->GetLib("libGame.so");
    if (g_base) ReadLook();
    if (g_lookKnown) {
        Hook(game, "_ZN4CCam20Process_FollowPed_SAERK7CVectorfffb", (void*)FollowPed, (void**)&o_followPed);
        Hook(game, "_ZN4CCam20Process_FollowCar_SAERK7CVectorfffb", (void*)FollowCar, (void**)&o_followCar);
    }
    g_camera = (uint8_t*)aml->GetSym(game, "TheCamera");
    g_menu = (uint8_t*)aml->GetSym(game, "gMobileMenu");
    Log("gMobileMenu: %s", g_menu ? "yes" : "no");
    Log("TheCamera: %s", g_camera ? "yes" : "no");
    g_widgets = (void**)aml->GetSym(game, "_ZN15CTouchInterface10m_pWidgetsE");
    if (g_widgets) Hook(game, "_ZN15CTouchInterface7DrawAllEb", (void*)DrawButtons, (void**)&o_drawButtons);
    g_findPlayer = (void* (*)(int))aml->GetSym(game, "_Z13FindPlayerPedi");
    g_findVehicle = (void* (*)(int, bool))aml->GetSym(game, "_Z17FindPlayerVehicleib");
    g_getPad = (void* (*)(int))aml->GetSym(game, "_ZN4CPad6GetPadEi");
    g_mobileSettings = (uint8_t*)aml->GetSym(game, "_ZN14MobileSettings8settingsE");
    g_cutscene = (const bool*)aml->GetSym(game, "_ZN12CCutsceneMgr10ms_runningE");
    Log("aim: player %d, vehicle %d, settings %d; cutscene %d", !!g_findPlayer, !!g_findVehicle,
        !!g_mobileSettings, !!g_cutscene);
    Hook(game, "_ZN12CCutsceneMgr32IsCutsceneSkipButtonBeingPressedEv", (void*)SkipAsked, (void**)&o_skip);
    if (g_widgets) Hook(game, "_ZN13CWidgetButton4DrawEv", (void*)DrawButton, (void**)&o_drawButton);
    Hook(game, "_ZN15CTouchInterface13IsJustPressedENS_9WidgetIDsEP9CVector2Di", (void*)Pressed, (void**)&o_pressed);
    Hook(game, "_ZN15CTouchInterface10IsReleasedENS_9WidgetIDsEP9CVector2Di", (void*)Released, (void**)&o_released);
    Hook(game, "_ZN15CTouchInterface9IsTouchedENS_9WidgetIDsEP9CVector2Di", (void*)Touched, (void**)&o_touched);
    Hook(game, "_ZN20CAERadioTrackManager21CheckForStationRetuneEv", (void*)Retune, (void**)&o_retune);
    Hook(game, "_ZN4CHud14SetHelpMessageEPKcPsbbbj", (void*)Help, (void**)&o_help);
    Hook(game, "_ZN9CMessages10AddMessageEPKcPsjtb", (void*)Message, (void**)&o_message);
    Hook(game, "_ZN9CMessages15AddMessageJumpQEPKcPsjtb", (void*)MessageQ, (void**)&o_messageQ);
    WriteSymbols();
    bool ok = Hook(game, "_Z18OS_ApplicationTickf", (void*)Tick, (void**)&o_tick);
    ok &= Hook(game, "_ZN4CHud4DrawEv", (void*)HudDraw, (void**)&o_hud);
    if (ok) keys::Install([game](const char* symbol, void* hook, void** original) { return Hook(game, symbol, hook, original); },
                          (void* (*)(int))aml->GetSym(game, "_ZN4CPad6GetPadEi"));
    g_ready = ok;
}

ON_ALL_MODS_LOAD() {
    if (g_ready) StartJava();  // without the two hooks nothing would tell the game from its menus
}
