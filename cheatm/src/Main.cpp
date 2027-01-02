// libCheatMenu.so: the CHEAT button and its window. An AML mod of its own, beside libcoop.so or without it.
#include <jni.h>
#include <mod/amlmod.h>
#include <sys/stat.h>
#include <cstdio>

#include <algorithm>
#include <atomic>
#include <string>

#include "Actions.h"
#include "Coop.h"
#include "Menu.h"
#include "Test.h"
#include "common/lib/log/Log.h"
#include "common/lib/util/Util.h"
#include "shared/game/Game.h"
#include "shared/game/Script.h"
#include "shared/ui/Dialogs.h"
#include "shared/ui/Ui.h"
#include "shared/ui/widgets/Widgets.h"

static ModInfo modinfoLocal("net.ssxl.cheatm", "Cheat-M", "0.3.6.1", "SSXL-Dev");
ModInfo* modinfo = &modinfoLocal;
extern "C" JNIEXPORT ModInfo* __GetModInfo() { return modinfo; }
IAML* aml = nullptr;
struct AMLInitStub {
    AMLInitStub() { aml = (IAML*)GetInterface("AMLInterface"); }
};
AMLInitStub amlStub __attribute__((init_priority(101)));
NEEDGAME(com.rockstargames.gtasa)

// the window has no text boxes: nothing opens a dialog
namespace coop::ui {
bool DialogsAvailable() { return false; }
void AskText(const std::string&, const std::string&, const std::string&, bool, std::function<void(const std::string*)>) {}
}  // namespace coop::ui

namespace {

using namespace coop;

void (*o_hud)() = nullptr;
bool (*o_tick)(float) = nullptr;
void (*o_touch)(int, int, int, int) = nullptr;

// the button: its place as last drawn (game thread writes, the UI thread reads)
std::atomic<float> g_x0{0}, g_y0{0}, g_x1{0}, g_y1{0};
std::atomic<bool> g_shown{false}, g_asked{false};
int g_finger = -1;  // UI thread
constexpr uint32_t kGreen = 0xFF46C72F;

void Button() {
    float r[4];
    bool show = !cheatmpage::IsOpen() && !ui::w::Capturing();
    if (show && coop_link::Installed()) {
        show = coop_link::Slot(r);
    } else if (show) {
        float h = ui::ScreenH() * 0.062f, w = h * 3.2f;
        r[0] = (ui::ScreenW() - w) * 0.5f, r[1] = ui::ScreenH() * 0.012f, r[2] = r[0] + w, r[3] = r[1] + h;
    }
    g_shown = show;
    if (!show) return;
    g_x0 = r[0], g_y0 = r[1], g_x1 = r[2], g_y1 = r[3];
    // the frame, the lines and the letters of SA:COOP's MENU pill beside it, in the green of the menu's logo
    bool down = g_finger >= 0;
    float x0 = r[0], y0 = r[1], w = r[2] - r[0], h = r[3] - r[1], H = ui::ScreenH();
    constexpr float kText = 0.031f;
    ui::w::RoundedFrame(x0, y0, w, h, h * 0.28f, std::max(2.0f, H * 0.0028f), down ? 0xFFA6F097 : kGreen,
                        down ? 0xFF16340F : 0xFF0C131D);
    float icon = H * 0.040f, x = x0 + (w - icon - ui::TextWidth("CHEAT", kText)) * 0.5f;
    float lw = H * 0.026f, lh = std::max(2.0f, H * 0.0038f), mid = y0 + h * 0.5f;
    for (int i = -1; i <= 1; ++i) ui::Rect(x, mid + i * lh * 2.2f - lh * 0.5f, x + lw, mid + i * lh * 2.2f + lh * 0.5f, kGreen);
    ui::Text(x + icon, y0 + (h - ui::LineHeight(kText)) * 0.5f, "CHEAT", kText, 0xFFFFFFFF);
}

void HudDraw() {
    o_hud();
    // the frame of a photo (the camera weapon): nothing of ours in it
    static auto* takingPhoto = (const uint8_t*)game::Addr("_ZN7CWeapon13ms_bTakePhotoE");
    if (takingPhoto && (*takingPhoto & 1)) return;
    ui::NoteDrawn();
    if (g_asked.exchange(false)) cheatmpage::Open();
    cheatmpage::Draw();
    // the test's line stays off other windows: ours, and SA:COOP's (its button's place is not given while one is open)
    float slot[4];
    const bool covered = cheatmpage::IsOpen() || ui::w::Capturing() || (coop_link::Installed() && !coop_link::Slot(slot));
    if (std::string line = cheattest::Status(); !line.empty() && !covered)
        ui::Text(ui::ScreenW() * 0.5f, ui::ScreenH() * 0.1f, line, 0.032f, 0xFFFFFFFF, ui::CENTER);
    Button();
}

// OS_ApplicationTick's answer is the game's "go on": lost, the game quits
bool Tick(float step) {
    bool goOn = o_tick(step);
    cheatm::Update();
    return goOn;
}

void TouchEvent(int type, int id, int x, int y) {
    ui::NoteTouch(type, id);
    // nothing of ours on the screen (the pause menu, a loading screen): every touch is the game's
    if (ui::Shown()) {
        float fx = (float)x, fy = (float)y;
        bool inside = g_shown && fx >= g_x0 && fx <= g_x1 && fy >= 0 && fy <= g_y1 + ui::ScreenH() * 0.02f;
        if (type == 2 && ui::TouchDown() && g_finger < 0 && inside) {
            g_finger = id;
            return;
        }
        if (id == g_finger) {
            if (type == 1) {
                g_finger = -1;
                if (inside) g_asked = true;
            }
            return;
        }
        if (cheatmpage::IsOpen()) cheatmpage::Finger(type, id, x, y);
        if (ui::w::Touch(type, id, fx, fy)) return;
    }
    o_touch(type, id, x, y);
}

// The script commands a mod runs from a script object of its own (ours and libcoop's) leave their requests (a model,
// an animation) in the game's list, owned by that object. A save writes the owner as its place in the game's 96
// scripts, which it has none; after a load the owner is a wild pointer and the next save crashed (31.12, Save()+0x54).
// Before each save, the entries whose owner is not one of the 96 are dropped: a save already holding one is mended too.
void (*o_saveResources)(void*) = nullptr;
void SaveResources(void* manager) {
    static auto* scripts = (const uint8_t*)game::Addr("_ZN11CTheScripts12ScriptsArrayE");
    auto* entry = (uint8_t*)manager;
    int dropped = 0;
    for (int i = 0; scripts && entry && i < 75; ++i, entry += 0x18) {  // id +0, owner +8, type +0x10
        uint16_t& type = *(uint16_t*)(entry + 0x10);
        if (!type) continue;
        uintptr_t at = *(uintptr_t*)(entry + 8) - (uintptr_t)scripts;  // below the array wraps to a huge number
        if (at < 96 * 0x130 && at % 0x130 == 0) continue;
        *(int32_t*)entry = -1;  // as CScriptResourceManager::Initialise leaves a free one
        *(uintptr_t*)(entry + 8) = 0;
        type = 0;
        ++dropped;
    }
    if (dropped) LOGI("save: %d script requests with no script of the game dropped", dropped);
    o_saveResources(manager);
}

}  // namespace

// after every mod's own load: these hooks go over libcoop's, so the window is drawn on top and gets the touches first
ON_ALL_MODS_LOAD() {
    // our own folder, Android/data/com.rockstargames.gtasa/files/modloader/CheatMenu: the logs and the saved places
    if (const char* files = aml ? aml->GetAndroidDataPath() : nullptr) {
        std::string dir = files;
        if (!dir.empty() && dir.back() != '/') dir += '/';
        mkdir((dir + "modloader").c_str(), 0775);
        // an older build's folder is moved here with all it holds
        rename((dir + "CheatMenu").c_str(), (dir + "modloader/CheatMenu").c_str());
        dir += "modloader/CheatMenu/";
        mkdir(dir.c_str(), 0775);
        chmod(dir.c_str(), 0775);  // the app's umask would shut a file manager out
        log::Open(Utf8ToWide(dir + "cheatmenu.log"));
        cheatm::SetDir(dir);
    }
    if (!game::Bind()) return;
    if (!game::InitScripts() || !ui::Init()) {
        LOGE("Cheat-M: a part of the game is missing, off");
        return;
    }
    ui::w::InstallHooks();
    cheatm::InstallNeon();
    cheatm::InstallBigHead();
    cheatm::InstallAnimGuard();
    bool ok = game::Hook("_Z18OS_ApplicationTickf", (void*)Tick, (void**)&o_tick);
    ok &= game::Hook("_ZN4CHud4DrawEv", (void*)HudDraw, (void**)&o_hud);
    ok &= game::Hook("_Z14AND_TouchEventiiii", (void*)TouchEvent, (void**)&o_touch);
    ok &= game::Hook("_ZN22CScriptResourceManager4SaveEv", (void*)SaveResources, (void**)&o_saveResources);
    if (!ok) LOGE("Cheat-M: a hook failed");
    LOGI("Cheat-M 0.3.6.1 loaded, built " __DATE__ " " __TIME__);
}
