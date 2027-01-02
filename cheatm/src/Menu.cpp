#include "Menu.h"

#include <mod/amlmod.h>

#include <algorithm>
#include <utility>
#include <set>
#include <cstdlib>
#include <cstdint>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <functional>
#include <iterator>
#include <mutex>
#include <string>
#include <vector>

#include "Actions.h"
#include <cstring>

#include "Anims.h"
#include "Clothes.h"
#include "Data.h"
#include "Images.h"
#include "PedNames.h"
#include "Places.h"
#include "Test.h"
#include "gui/ImBackend.h"
#include "common/lib/util/Util.h"
#include "shared/game/Game.h"
#include "shared/ui/Ui.h"
#include "shared/ui/widgets/Widgets.h"

namespace coop::cheatmpage {

namespace {

using namespace ui::w;
using cheatm::Act;
using cheatm::Toggle;

// the PC menu's header, three in a row
enum Page { TELEPORT, PLAYER, PED, SCENE, VEHICLE, WEAPON, GAME, VISUAL, MENU, PAGES };
const char* const kPages[PAGES] = {"Teleport", "Player", "Ped", "Scene", "Vehicle", "Weapon", "Game", "Visual", "Menu"};
// each page's tabs, as the PC menu's under its header buttons
const char* const kTabs[PAGES][5] = {{"Teleport", "Locations"},
                                     {"Checkboxes", "Menus", "Appearance"},
                                     {"Checkboxes", "Menus"},
                                     {"Animation"},
                                     {"Checkboxes", "Menus", "Spawn", "Customize", "Handling"},
                                     {"Checkboxes", "Spawn"},
                                     {"Checkboxes", "Menus"},
                                     {"Checkboxes", "Menus"},
                                     {"Config"}};

struct Entry {
    const char* name = "";
    Act act = Act::HEAL;
    int value = 0;
    float x = 0, y = 0, z = 0;
    int toggle = -1;  // a switch's id, -1: an action
};

constexpr Entry Do(const char* n, Act a, int v = 0) { return {n, a, v, 0, 0, 0, -1}; }
constexpr Entry Sw(const char* n, Toggle t) { return {n, Act::HEAL, 0, 0, 0, 0, (int)t}; }
// one of the game's own cheats by the PC's number of it
constexpr Entry Ch(const char* n, int flag) { return {n, Act::HEAL, 0, 0, 0, 0, cheatm::kFlag + flag}; }

// the checkboxes of each page, in the alphabet's order, two columns
const Entry kPlayerChecks[] = {
    Ch("BMX mega jump", 49), Ch("Bounty on me", 15), Sw("Everyone ignores me", Toggle::ALL_IGNORE),
    Ch("Infinite oxygen", 62), Sw("Invincible", Toggle::GOD), Sw("Invisible", Toggle::INVISIBLE),
    Ch("Mega jump", 60), Ch("Mega punch", 67), Ch("Never hungry", 68), Sw("Never tired", Toggle::NO_TIRED),
    Sw("Keep stuff", Toggle::KEEP_STUFF),
    Sw("Never wanted", Toggle::NEVER_WANTED), Sw("Police ignore me", Toggle::POLICE_IGNORE),
    Ch("Max sex appeal", 80),
};
const Entry kPedChecks[] = {
    Sw("Big head", Toggle::BIG_HEAD), Ch("Elvis everywhere", 39), Ch("Everyone armed", 16), Ch("Gangs control", 43), Ch("Gangs everywhere", 42),
    Ch("Peds have rockets", 40), Ch("Peds mayhem", 14), Ch("Riot", 69), Sw("Thin body", Toggle::THIN_BODY),
    Ch("Slut magnet", 45),
};
const Entry kVisualChecks[] = {
    Sw("Darkness filter", Toggle::DARKNESS), Sw("Night vision", Toggle::NIGHT_VISION),
    Sw("Thermal vision", Toggle::THERMAL),
};
const Entry kVehicleChecks[] = {
    Sw("Spawn aircraft on the ground", Toggle::SPAWN_GROUNDED),
    Ch("Aggressive drivers", 31), Ch("Aim while driving", 73), Ch("All cars have nitro", 53), Ch("Boats fly", 35),
    Ch("Cars float away when hit", 54), Ch("Cars fly", 48), Ch("Drive on water", 34), Ch("Green lights", 30),
    Sw("Indestructible vehicle", Toggle::TOUGH_CAR), Ch("Less traffic", 74), Ch("Only wheels visible", 27),
    Ch("Perfect handling", 28), Ch("Tank mode", 52), Ch("Taxis have nitro", 91),
};
const Entry kWeaponChecks[] = {Sw("Fast reload", Toggle::FAST_RELOAD), Ch("Infinite ammo", 72)};
const Entry kGameChecks[] = {Ch("Faster clock", 11), Sw("Freeze clock", Toggle::FREEZE_CLOCK)};

// a collapsing header of a Menus or Customize tab and its buttons
struct Section {
    Page page;
    int tab;
    const char* name;
    int columns;
    std::vector<Entry> list;
};
const Section kSections[] = {
    {PLAYER, 1, "Health and armour", 2, {Do("Full health", Act::HEAL), Do("Full armour", Act::ARMOUR)}},
    {PLAYER, 1, "Money", 2, {Do("+ $10,000", Act::MONEY, 10000), Do("+ $1,000,000", Act::MONEY, 1000000)}},
    {PLAYER, 1, "Wanted level", 4, {Do("Clear", Act::CLEAR_WANTED), Do("1 star", Act::SET_WANTED, 1),
                                    Do("3 stars", Act::SET_WANTED, 3), Do("6 stars", Act::SET_WANTED, 6)}},
    {PLAYER, 1, "Stats", 2, {Do("Max health bar", Act::STATS, 24), Do("Max stamina", Act::STATS, 22),
                             Do("Max lung capacity", Act::STATS, 225), Do("Max weapon skills", Act::STATS, cheatm::kStatsWeapons),
                             Do("Max driving skills", Act::STATS, cheatm::kStatsDriving)}},
    {PLAYER, 1, "Jetpack", 2, {Do("Jetpack", Act::JETPACK)}},
    {PED, 1, "Pedestrians", 2, {Do("No pedestrians", Act::PED_DENSITY, 0), Do("Normal pedestrians", Act::PED_DENSITY, 100)}},
    {VEHICLE, 1, "Doors", 2, {Do("Open", Act::DOORS_OPEN), Do("Close", Act::DOORS_CLOSE),
                              Do("Lock", Act::DOOR_LOCK, 2), Do("Unlock", Act::DOOR_LOCK, 1)}},
    {VEHICLE, 1, "Lights and siren", 2, {Do("Lights on", Act::LIGHTS, 2), Do("Lights normal", Act::LIGHTS, 0),
                                         Do("Siren on", Act::SIREN, 1), Do("Siren off", Act::SIREN, 0)}},
    {VEHICLE, 1, "Destroy", 2, {Do("Blow up vehicle", Act::BLOW_UP)}},
    {VEHICLE, 1, "Set speed", 2, {Do("Instant stop", Act::STOP_CAR), Do("Speed boost", Act::BOOST_CAR)}},
    {VEHICLE, 1, "Traffic", 2, {Do("No traffic", Act::CAR_DENSITY, 0), Do("Normal traffic", Act::CAR_DENSITY, 100)}},
    {VEHICLE, 3, "Color", 3, {Do("Black", Act::PAINT, 0), Do("White", Act::PAINT, 1), Do("Red", Act::PAINT, 3),
                              Do("Yellow", Act::PAINT, 6), Do("Blue", Act::PAINT, 7), Do("Random", Act::PAINT_RANDOM)}},
    {VEHICLE, 3, "Neon", 3, {Do("Red", Act::NEON, 0xFF2020), Do("Green", Act::NEON, 0x20FF40), Do("Blue", Act::NEON, 0x2060FF),
                             Do("Purple", Act::NEON, 0xC020FF), Do("Yellow", Act::NEON, 0xFFD020), Do("White", Act::NEON, 0xF0F0FF),
                             Do("Cyan", Act::NEON, 0x20E0FF), Do("Pink", Act::NEON, 0xFF40A0),
                             Do("Pulsing", Act::NEON, cheatm::kNeonPulse), Do("Rainbow", Act::NEON, cheatm::kNeonRainbow),
                             Do("Off", Act::NEON, 0)}},
    {VEHICLE, 3, "Paintjob", 3, {Do("Paintjob 1", Act::PAINTJOB, 0), Do("Paintjob 2", Act::PAINTJOB, 1),
                                 Do("Paintjob 3", Act::PAINTJOB, 2)}},
    {VEHICLE, 3, "Tune", 2, {Do("Nitro x10", Act::NITRO), Do("Hydraulics", Act::HYDRAULICS)}},
    {GAME, 1, "Set time", 2, {Do("Morning", Act::SET_HOUR, 8), Do("Noon", Act::SET_HOUR, 12),
                              Do("Evening", Act::SET_HOUR, 19), Do("Night", Act::SET_HOUR, 0)}},
    {GAME, 1, "Weather", 2, {Do("Sunny", Act::WEATHER, 1), Do("Cloudy", Act::WEATHER, 4), Do("Rain", Act::WEATHER, 8),
                             Do("Foggy", Act::WEATHER, 9), Do("Sandstorm", Act::WEATHER, 19),
                             Do("Release weather", Act::WEATHER_FREE)}},
    {VISUAL, 1, "Screen", 2, {Do("Hide HUD", Act::HUD, 0), Do("Show HUD", Act::HUD, 1),
                            Do("Hide radar", Act::RADAR, 0), Do("Show radar", Act::RADAR, 1)}},
    {GAME, 1, "Game speed", 3, {Do("50%", Act::GAME_SPEED, 50), Do("100%", Act::GAME_SPEED, 100), Do("150%", Act::GAME_SPEED, 150)}},
};

// vehicles the grid's pictures have and Data.h's lists do not
constexpr cheatm::Named kMoreNames[] = {
    {430, "Predator"}, {435, "Trailer 1"}, {441, "RC Bandit"}, {446, "Squalo"}, {450, "Trailer 2"}, {452, "Speeder"},
    {453, "Reefer"}, {454, "Tropic"}, {464, "RC Baron"}, {465, "RC Raider"}, {472, "Coastguard"}, {473, "Dinghy"},
    {484, "Marquis"}, {493, "Jetmax"}, {501, "RC Goblin"}, {505, "Rancher (lure)"}, {564, "RC Tiger"}, {577, "AT-400"},
    {584, "Petrol trailer"}, {591, "Trailer 3"}, {592, "Andromada"}, {594, "RC Cam"}, {595, "Launch"},
    {604, "Glendale (wreck)"}, {605, "Sadler (wreck)"}, {606, "Baggage trailer A"}, {607, "Baggage trailer B"},
    {608, "Tug stairs"}, {610, "Farm trailer"}, {611, "Utility trailer"},
};

std::string VehicleName(int id) {
    for (const auto& g : cheatm::kGroups)
        for (int i = 0; i < g.count; ++i)
            if (g.list[i].id == id) return g.list[i].name;
    for (const auto& n : kMoreNames)
        if (n.id == id) return n.name;
    return "Model " + std::to_string(id);
}

std::string PictureName(cheatm::images::Set set, int id) {
    if (set == cheatm::images::VEHICLES) return VehicleName(id);
    if (set == cheatm::images::CLOTHES)
        return id >= 0 && id < (int)std::size(cheatm::kClothes) ? cheatm::kClothes[id].texture : "";
    if (set == cheatm::images::WEAPONS) {
        for (const auto& w : cheatm::kWeapons)
            if (w.type == id) return w.name;
    } else {
        for (const auto& k : cheatm::kSkins)
            if (k.id == id) return k.name;
        if (id >= 0 && id < (int)std::size(cheatm::kPedNames) && *cheatm::kPedNames[id]) return cheatm::kPedNames[id];
    }
    return std::to_string(id);
}

// not offered: trains (the game cannot make one as a car), the special characters' slots, weapons Data.h lacks
bool Offered(cheatm::images::Set set, int id) {
    if (set == cheatm::images::VEHICLES)
        return id != 569 && id != 570 && id != 590;
    if (set == cheatm::images::PEDS) return id < 290 && id != 74;  // 74: no such model
    for (const auto& w : cheatm::kWeapons)
        if (w.type == id) return true;
    return false;
}

// the PC's cells at 1366 x 768 (100x75, 65x110, 65x65): how many in a row, and a cell's height over its width
constexpr int kColumns[cheatm::images::SETS] = {3, 5, 5, 5};
constexpr float kShape[cheatm::images::SETS] = {0.75f, 110.0f / 65.0f, 1.0f, 1.4f};

bool g_open = false;
bool g_closing = false;
int g_page = PLAYER;
int g_category[PAGES] = {};  // of the grid or the places, 0: all
bool g_place = true;         // the window's saved place is to be set

float g_wx = 0, g_wy = 0, g_ww = 0, g_wh = 0;  // kept in cheatmenu_window.txt

std::vector<Entry> g_picked;  // tapped this frame

void SaveWindow() {
    if (FILE* f = fopen((cheatm::Dir() + "cheatmenu_window.txt").c_str(), "w")) {
        fprintf(f, "%.0f %.0f %.0f %.0f\n", g_wx, g_wy, g_ww, g_wh);
        fclose(f);
    }
}

// the original's: a quarter of the screen wide, the screen's height / 1.2
void ResetWindow() {
    float SW = ui::ScreenW(), SH = ui::ScreenH();
    g_ww = std::max(SW / 4.0f, SH * 0.6f), g_wh = SH / 1.2f;
    g_wx = SH * 0.03f, g_wy = SH * 0.03f;
    g_place = true;
}

void Close() {
    g_open = false;
    ui::w::SetCapture(false);
    SaveWindow();
}

// The boxes typed into: the phone's own dialog (AML 1.5.0), which answers on Java's thread
enum Field { FIELD_ID, FIELD_PLATE, FIELD_SEARCH, FIELDS };
std::string g_text[FIELDS];
std::mutex g_typedMutex;
std::vector<std::pair<int, std::string>> g_typed;

void Typed(const char* text, void* data) {
    if (!text) return;
    std::lock_guard<std::mutex> lock(g_typedMutex);
    g_typed.emplace_back((int)(intptr_t)data, text);
}

bool CanType() { return aml && aml->HasModOfBiggerVersion("net.rusjj.aml", "1.4.99"); }

// what was typed since the last frame
void TakeTyped() {
    std::vector<std::pair<int, std::string>> typed;
    {
        std::lock_guard<std::mutex> lock(g_typedMutex);
        typed.swap(g_typed);
    }
    for (const auto& [field, text] : typed) {
        g_text[field] = text;
        if (field == FIELD_PLATE) cheatm::SetPlate(text);
        if (field == FIELD_ID) {
            int id = atoi(text.c_str());
            if (id >= 400 && id <= 611 && Offered(cheatm::images::VEHICLES, id) && cheatm::Blocked().empty())
                cheatm::Ask(Act::SPAWN, id);
            g_text[field].clear();
        }
    }
}

std::string Lower(std::string s) {
    for (char& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

// Favourites: (set, id), put in and taken out by holding a picture
std::set<std::pair<int, int>> g_favourites;
bool g_favouritesRead = false;

void ReadFavourites() {
    if (g_favouritesRead) return;
    g_favouritesRead = true;
    if (FILE* f = fopen((cheatm::Dir() + "cheatmenu_favourites.txt").c_str(), "r")) {
        int set, id;
        while (fscanf(f, "%d %d", &set, &id) == 2) g_favourites.emplace(set, id);
        fclose(f);
    }
}

void ToggleFavourite(int set, int id) {
    if (!g_favourites.erase({set, id})) g_favourites.emplace(set, id);
    if (FILE* f = fopen((cheatm::Dir() + "cheatmenu_favourites.txt").c_str(), "w")) {
        for (const auto& [s, i] : g_favourites) fprintf(f, "%d %d\n", s, i);
        fclose(f);
    }
}

// ---- the PC menu's widgets (its utils/widget.cpp), in ImGui

// Widget::CalcSize: `count` across the room, the frame's height
ImVec2 CalcSize(int count, bool spacing = true) {
    const ImGuiStyle& st = ImGui::GetStyle();
    float w = ImGui::GetContentRegionAvail().x;
    w = count > 1 && spacing ? (w - st.ItemSpacing.x * (count - 1)) / count : w / count;
    return {std::floor(w), ImGui::GetFrameHeight() * 1.3f};
}

// a button that a slide of the list does not press
bool Button(const char* label, const ImVec2& size) { return ImGui::Button(label, size) && !cheatm::gui::Dragged(); }

void Buttons(const std::vector<Entry>& list, int columns) {
    ImVec2 size = CalcSize(columns);
    for (size_t i = 0; i < list.size(); ++i) {
        if (i % columns) ImGui::SameLine();
        ImGui::PushID((int)i);
        if (Button(list[i].name, size)) g_picked.push_back(list[i]);
        ImGui::PopID();
    }
}

void Checks(const Entry* list, size_t n) {
    ImGui::Spacing();
    ImGui::Columns(2, nullptr, false);
    for (size_t i = 0; i < n; ++i) {
        // down the first column, then the second, as the PC menu lays them
        if (i == (n + 1) / 2) ImGui::NextColumn();
        bool on = cheatm::On(list[i].toggle);
        if (ImGui::Checkbox(list[i].name, &on) && !cheatm::gui::Dragged()) g_picked.push_back(list[i]);
    }
    ImGui::Columns(1);
}

void Sections(int tab) {
    int id = 0;
    for (const Section& sec : kSections) {
        ++id;
        if (sec.page != g_page || sec.tab != tab) continue;
        ImGui::PushID(id);
        if (ImGui::CollapsingHeader(sec.name)) {
            ImGui::Spacing();
            Buttons(sec.list, sec.columns);
            ImGui::Spacing();
            ImGui::Separator();
        }
        ImGui::PopID();
    }
}

// a box that opens the phone's dialog, looking as ImGui's text field
void TextField(const char* hint, Field field, float width) {
    const bool empty = g_text[field].empty();
    const std::string text = !CanType() ? "Needs AML 1.5" : empty ? hint : g_text[field];
    ImGui::PushID(field);
    ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_FrameBg));
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(empty ? ImGuiCol_TextDisabled : ImGuiCol_Text));
    ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, {0.03f, 0.5f});
    if (Button((text + "###field").c_str(), {width, 0}) && CanType())
        aml->ShowInputDialog(hint, g_text[field].c_str(), Typed, (void*)(intptr_t)field, nullptr, field == FIELD_ID ? 2 : 0);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(2);
    ImGui::PopID();
}

bool Category(int count, const std::function<std::string(int)>& name, float width) {
    int& c = g_category[g_page];
    c = std::clamp(c, 0, count);
    ImGui::SetNextItemWidth(width);
    bool changed = false;
    if (ImGui::BeginCombo("##Categories", c ? name(c - 1).c_str() : "All")) {
        for (int i = 0; i <= count; ++i) {
            const std::string text = i ? name(i - 1) : "All";
            if (ImGui::Selectable(text.c_str(), i == c) && !cheatm::gui::Dragged()) c = i, changed = true;
        }
        ImGui::EndCombo();
    }
    return changed;
}

// Widget::DrawClippedImages: the pictures, their names while a finger rests on one
void Pictures(cheatm::images::Set set, Act act, bool favourites) {
    using namespace cheatm::images;
    const ImGuiStyle& st = ImGui::GetStyle();
    ImGui::Spacing();
    const float half = (ImGui::GetContentRegionAvail().x - st.ItemSpacing.x) / 2;
    Category(Categories(set), [set](int c) { return CategoryName(set, c); }, half);
    ImGui::SameLine();
    TextField("Search", FIELD_SEARCH, half);
    ImGui::Spacing();

    const int only = g_category[g_page] - 1;
    const std::string wanted = Lower(g_text[FIELD_SEARCH]);
    std::vector<int> list;
    for (int i = 0; i < Count(set); ++i) {
        int id = Id(set, i);
        if (!Offered(set, id) || (only >= 0 && ::coop::cheatm::images::Category(set, i) != only)) continue;
        if (favourites && !g_favourites.count({set, id})) continue;
        if (!wanted.empty() && Lower(PictureName(set, id)).find(wanted) == std::string::npos) continue;
        list.push_back(i);
    }

    ImGui::BeginChild("Pictures", {0, -ImGui::GetTextLineHeightWithSpacing() * 1.5f});
    if (list.empty()) ImGui::TextDisabled(favourites ? "Hold a picture to add it here" : "Nothing found");
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {3, 3});
    const int columns = kColumns[set];
    const float w = std::floor((ImGui::GetContentRegionAvail().x - 3 * (columns - 1)) / columns), h = w * kShape[set];
    static int held = -1;  // the picture a long press already took: its lifting spawns nothing
    ImGuiListClipper clipper;
    clipper.Begin((int)(list.size() + columns - 1) / columns, h + 3);
    while (clipper.Step())
        for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row)
            for (int k = 0; k < columns && row * columns + k < (int)list.size(); ++k) {
                const int at = list[row * columns + k], id = Id(set, at), key = set * 10000 + id;
                if (k) ImGui::SameLine();
                ImGui::PushID(key);
                const bool tapped = ImGui::InvisibleButton("##picture", {w, h});
                const bool down = ImGui::IsItemActive(), over = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
                const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
                ImDrawList* draw = ImGui::GetWindowDrawList();
                draw->AddRectFilled(a, b, ImGui::GetColorU32(down ? ImGuiCol_ButtonActive : ImGuiCol_Button), st.FrameRounding);
                if (void* texture = Texture(set, at))
                    draw->AddImage((ImTextureID)texture, {a.x + 3, a.y + 3}, {b.x - 3, b.y - 3});
                if (g_favourites.count({set, id}))
                    draw->AddCircleFilled({a.x + w * 0.1f, a.y + w * 0.1f}, w * 0.045f, 0xFF40D0FF);
                if (down && !ImGui::IsMouseDragging(0) && ImGui::GetIO().MouseDownDuration[0] > 0.45f && held != key) {
                    held = key;
                    ToggleFavourite(set, id);
                }
                if (over && down) ImGui::SetTooltip("%s", PictureName(set, id).c_str());
                if (tapped && !cheatm::gui::Dragged()) {
                    if (held != key) g_picked.push_back(Do("", act, id));
                    held = -1;
                }
                ImGui::PopID();
            }
    ImGui::PopStyleVar();
    ImGui::EndChild();
}

// Widget::ImageList: Search and Favourites
void ImageList(cheatm::images::Set set, Act act) {
    if (!ImGui::BeginTabBar("MYTABS")) return;
    if (ImGui::BeginTabItem("Search")) {
        Pictures(set, act, false);
        ImGui::EndTabItem();
    }
    if (ImGui::BeginTabItem("Favourites")) {
        Pictures(set, act, true);
        ImGui::EndTabItem();
    }
    ImGui::EndTabBar();
}

// ---- the pages

void Locations() {
    const float half = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) / 2;
    Category((int)std::size(cheatm::kPlaceGroups), [](int c) { return std::string(cheatm::kPlaceGroups[c]); }, half);
    ImGui::SameLine();
    TextField("Search", FIELD_SEARCH, half);
    ImGui::Spacing();
    const int only = g_category[g_page] - 1;
    const std::string wanted = Lower(g_text[FIELD_SEARCH]);
    ImGui::BeginChild("Locations", {0, -ImGui::GetTextLineHeightWithSpacing() * 1.5f});
    int n = 0;
    for (const auto& p : cheatm::kPlaces) {
        ++n;
        if (only >= 0 && p.group != only) continue;
        if (!wanted.empty() && Lower(p.name).find(wanted) == std::string::npos) continue;
        ImGui::PushID(n);
        if (ImGui::Selectable(p.name) && !cheatm::gui::Dragged())
            g_picked.push_back({p.name, Act::TELEPORT, 0, p.x, p.y, p.z, -1});
        ImGui::PopID();
    }
    ImGui::EndChild();
}

// the PC menu's Scene page: its animations by file, run once or in a loop, over the whole body or the upper only
void Animations() {
    static bool loop = false, upper = false;
    static std::vector<const char*> files;
    if (files.empty())
        for (const auto& a : cheatm::kAnims)
            if (files.empty() || strcmp(files.back(), a.block) != 0) files.push_back(a.block);
    ImGui::Checkbox("Loop", &loop);
    ImGui::SameLine();
    ImGui::Checkbox("Secondary", &upper);
    if (Button("Stop animation", CalcSize(1))) g_picked.push_back({"Stop animation", Act::ANIM_STOP, 0, 0, 0, 0, -1});
    const float half = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) / 2;
    Category((int)files.size(), [](int c) { return std::string(files[c]); }, half);
    ImGui::SameLine();
    TextField("Search", FIELD_SEARCH, half);
    ImGui::Spacing();
    const int only = g_category[g_page] - 1;
    const std::string wanted = Lower(g_text[FIELD_SEARCH]);
    std::vector<int> shown;
    for (int i = 0; i < (int)std::size(cheatm::kAnims); ++i) {
        const auto& a = cheatm::kAnims[i];
        if (only >= 0 && strcmp(files[only], a.block) != 0) continue;
        if (!wanted.empty() && Lower(a.name).find(wanted) == std::string::npos) continue;
        shown.push_back(i);
    }
    ImGui::BeginChild("Animations", {0, -ImGui::GetTextLineHeightWithSpacing() * 1.5f});
    ImGuiListClipper clip;
    clip.Begin((int)shown.size());
    while (clip.Step())
        for (int n = clip.DisplayStart; n < clip.DisplayEnd; ++n) {
            const int i = shown[n];
            ImGui::PushID(i);
            if (ImGui::Selectable(cheatm::kAnims[i].name) && !cheatm::gui::Dragged())
                g_picked.push_back({cheatm::kAnims[i].name, Act::ANIM, i, loop ? 1.0f : 0.0f, upper ? 1.0f : 0.0f, 0, -1});
            ImGui::PopID();
        }
    ImGui::EndChild();
}

// The PC menu's handling editor, with buttons for the phone: each value as a part of the model's own
void HandlingEditor() {
    using cheatm::Preset;
    const cheatm::HandlingView& view = cheatm::Handling();
    ImGui::Spacing();
    if (!view.car) {
        ImGui::TextDisabled("Get into a vehicle");
        return;
    }
    static const char* const kNames[] = {"Engine power", "Top speed", "Brakes", "Grip", "Traction loss", "Steering angle",
                                         "Engine inertia"};
    const float side = ImGui::GetFrameHeight() * 1.6f;
    for (int i = 0; i < (int)cheatm::Tune::COUNT; ++i) {
        ImGui::PushID(i);
        if (Button("-", {side, 0})) g_picked.push_back(Do("", Act::HANDLING, i * 2));
        ImGui::SameLine();
        if (Button("+", {side, 0})) g_picked.push_back(Do("", Act::HANDLING, i * 2 + 1));
        ImGui::SameLine();
        ImGui::AlignTextToFramePadding();
        ImGui::Text("%s  %d%%", kNames[i], view.percent[i]);
        ImGui::PopID();
    }
    ImGui::Spacing();
    ImGui::Text("Drive: %s", view.drive == 'F' ? "front wheels" : view.drive == 'R' ? "rear wheels" : "four wheels");
    Buttons({Do("Front drive", Act::HANDLING_PRESET, (int)Preset::FWD), Do("Rear drive", Act::HANDLING_PRESET, (int)Preset::RWD),
             Do("4x4", Act::HANDLING_PRESET, (int)Preset::AWD)}, 3);
    ImGui::Spacing();
    ImGui::TextUnformatted("Ready settings");
    Buttons({Do("Race", Act::HANDLING_PRESET, (int)Preset::RACE), Do("Drag", Act::HANDLING_PRESET, (int)Preset::DRAG),
             Do("Drift", Act::HANDLING_PRESET, (int)Preset::DRIFT), Do("Off road", Act::HANDLING_PRESET, (int)Preset::OFFROAD)}, 2);
    Buttons({Do("Reset this model", Act::HANDLING_PRESET, (int)Preset::RESET)}, 1);
    ImGui::TextDisabled("Changes every vehicle of this model");
}

void TabContent(int tab) {
    const std::string name = kTabs[g_page][tab];
    if (g_page == VEHICLE && name == "Spawn") {
        const float half = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) / 2;
        TextField("Spawn with ID (Enter)", FIELD_ID, half);
        ImGui::SameLine();
        TextField("License plate text", FIELD_PLATE, half);
        ImGui::Spacing();
        ImageList(cheatm::images::VEHICLES, Act::SPAWN);
    } else if (g_page == VEHICLE && name == "Handling") {
        HandlingEditor();
    } else if (g_page == PLAYER && name == "Appearance") {
        // the PC menu's: CJ's clothes, and everyone's skins
        if (ImGui::BeginTabBar("Looks")) {
            if (ImGui::BeginTabItem("Clothes")) {
                static int kind = 0;  // its own list of kinds, not the skins'
                std::swap(kind, g_category[g_page]);
                if (g_category[g_page] > 0)
                    Buttons({Do("Take off all", Act::UNDRESS, -1), Do("Take off this kind", Act::UNDRESS, g_category[g_page] - 1)}, 2);
                else
                    Buttons({Do("Take off all", Act::UNDRESS, -1)}, 1);
                ImageList(cheatm::images::CLOTHES, Act::CLOTHES);
                std::swap(kind, g_category[g_page]);
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Ped skins")) {
                ImageList(cheatm::images::PEDS, Act::SKIN);
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
    } else if (g_page == WEAPON && name == "Spawn") {
        ImageList(cheatm::images::WEAPONS, Act::WEAPON);
    } else if (g_page == TELEPORT && tab == 0) {
        ImGui::Spacing();
        Buttons({Do("To map marker", Act::TP_MARKER)}, 1);
        ImGui::Spacing();
        static const char* const kSave[] = {"Save place 1", "Save place 2", "Save place 3"};
        static const char* const kLoad[] = {"Go to place 1", "Go to place 2", "Go to place 3"};
        for (int i = 0; i < 3; ++i) Buttons({Do(kSave[i], Act::SAVE_PLACE, i), Do(kLoad[i], Act::LOAD_PLACE, i)}, 2);
    } else if (g_page == TELEPORT) {
        Locations();
    } else if (name == "Checkboxes") {
        switch (g_page) {
            case PLAYER: Checks(kPlayerChecks, std::size(kPlayerChecks)); break;
            case PED: Checks(kPedChecks, std::size(kPedChecks)); break;
            case VEHICLE: Checks(kVehicleChecks, std::size(kVehicleChecks)); break;
            case WEAPON: Checks(kWeaponChecks, std::size(kWeaponChecks)); break;
            case GAME: Checks(kGameChecks, std::size(kGameChecks)); break;
            case VISUAL: Checks(kVisualChecks, std::size(kVisualChecks)); break;
            default: break;
        }
    } else if (g_page == MENU) {
        ImGui::Spacing();
        if (Button("Reset size", CalcSize(1))) ResetWindow(), SaveWindow();
        if (Button(cheattest::Running() ? "Stop the test" : "Test All Features", CalcSize(1))) {
            if (cheattest::Running()) {
                cheattest::Stop();
            } else if (cheatm::Blocked().empty()) {
                cheattest::Start();
                g_closing = true;  // the game in view while it runs
            }
        }
    } else if (g_page == SCENE) {
        Animations();
    } else {
        ImGui::Spacing();
        Sections(tab);
    }
}

// CheatMenuMgr::Draw, its title and PageHandler::DrawPages
void Build() {
    ImGuiStyle& st = ImGui::GetStyle();
    ImGui::SetNextWindowSizeConstraints({ui::ScreenH() * 0.5f, ui::ScreenH() * 0.55f}, {ui::ScreenW(), ui::ScreenH()});
    if (g_place) {
        ImGui::SetNextWindowPos({g_wx, g_wy});
        ImGui::SetNextWindowSize({g_ww, g_wh});
        g_place = false;
    }
    if (!ImGui::Begin("Cheat Menu", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse)) {
        ImGui::End();
        return;
    }
    g_wx = ImGui::GetWindowPos().x, g_wy = ImGui::GetWindowPos().y;
    g_ww = ImGui::GetWindowSize().x, g_wh = ImGui::GetWindowSize().y;

    ImGui::PushFont(cheatm::gui::TitleFont());
    const char* title = "Cheat Menu v0.3.6.1";
    const float room = ImGui::GetContentRegionAvail().x, th = ImGui::GetFontSize();
    ImGui::SetCursorPosX(st.WindowPadding.x + (room - ImGui::CalcTextSize(title).x) / 2);
    ImGui::TextUnformatted(title);
    ImGui::PopFont();
    const ImVec2 below = ImGui::GetCursorPos();
    ImGui::SetCursorPos({st.WindowPadding.x + room - th, st.WindowPadding.y});
    if (ImGui::InvisibleButton("close", {th, th})) g_closing = true;
    ImGui::GetWindowDrawList()->AddText(
        {ImGui::GetItemRectMin().x + th * 0.3f, ImGui::GetItemRectMin().y + th * 0.2f},
        ImGui::IsItemActive() ? IM_COL32(204, 0, 0, 255) : IM_COL32(204, 204, 204, 255), "X");
    ImGui::SetCursorPos(below);
    ImGui::Spacing();

    // the header: one block of three in a row, only its outer corners rounded
    const ImVec2 cell = CalcSize(3, false);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {0, 0});
    for (int i = 0; i < PAGES; ++i) {
        if (ImGui::InvisibleButton(kPages[i], cell) && !cheatm::gui::Dragged()) g_page = i;
        const ImDrawFlags corner = i == 0 ? ImDrawFlags_RoundCornersTopLeft
                                 : i == 2 ? ImDrawFlags_RoundCornersTopRight
                                 : i == 6 ? ImDrawFlags_RoundCornersBottomLeft
                                 : i == 8 ? ImDrawFlags_RoundCornersBottomRight
                                          : ImDrawFlags_RoundCornersNone;
        const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax(), size = ImGui::CalcTextSize(kPages[i]);
        const ImGuiCol colour = ImGui::IsItemActive() || i == g_page ? ImGuiCol_ButtonActive
                              : ImGui::IsItemHovered()               ? ImGuiCol_ButtonHovered
                                                                     : ImGuiCol_Button;
        ImGui::GetWindowDrawList()->AddRectFilled(a, b, ImGui::GetColorU32(colour), st.FrameRounding, corner);
        ImGui::GetWindowDrawList()->AddText({(a.x + b.x - size.x) / 2, (a.y + b.y - size.y) / 2},
                                            ImGui::GetColorU32(ImGuiCol_Text), kPages[i]);
        if (i % 3 != 2) ImGui::SameLine();
    }
    ImGui::PopStyleVar();
    ImGui::Dummy({0, st.ItemSpacing.y});

    // the page's own buttons above its tabs
    if (g_page == PLAYER) Buttons({Do("Copy coordinates", Act::COPY_COORDS), Do("Suicide", Act::KILL)}, 2);
    if (g_page == VEHICLE)
        Buttons({Do("Blow up cars", Act::BLOW_ALL), Do("Fix vehicle", Act::FIX_CAR), Do("Flip vehicle", Act::FLIP_CAR)}, 3);
    if (g_page == WEAPON) Buttons({Do("Drop weapons", Act::REMOVE_WEAPONS)}, 1);
    ImGui::Spacing();

    ImGui::PushID(g_page);
    if (ImGui::BeginTabBar("Tabs", ImGuiTabBarFlags_NoTooltip | ImGuiTabBarFlags_FittingPolicyScroll)) {
        for (int i = 0; i < 5 && kTabs[g_page][i]; ++i)
            if (ImGui::BeginTabItem(kTabs[g_page][i])) {
                ImGui::BeginChild("Page");
                TabContent(i);
                const std::string why = cheatm::Blocked();
                const std::string line = why.empty() ? std::string(cheatm::Result()) : why;
                ImGui::Spacing();
                if (!line.empty())
                    ImGui::TextColored(why.empty() ? ImVec4(0.3f, 0.8f, 0.3f, 1) : ImVec4(0.9f, 0.26f, 0.2f, 1), "%s", line.c_str());
                ImGui::EndChild();
                ImGui::EndTabItem();
            }
        ImGui::EndTabBar();
    }
    ImGui::PopID();
    ImGui::End();
}

}  // namespace

void Open() {
    if (g_ww <= 0) {
        ResetWindow();
        if (FILE* f = fopen((cheatm::Dir() + "cheatmenu_window.txt").c_str(), "r")) {
            float x, y, w, h;
            if (fscanf(f, "%f %f %f %f", &x, &y, &w, &h) == 4) g_wx = x, g_wy = y, g_ww = w, g_wh = h;
            fclose(f);
        }
    }
    if (!cheatm::gui::Init()) return;  // logged; no window rather than a broken one
    cheatm::gui::Reset();
    // on the screen whatever was saved
    g_ww = std::min(g_ww, ui::ScreenW()), g_wh = std::min(g_wh, ui::ScreenH());
    g_wx = std::clamp(g_wx, 0.0f, ui::ScreenW() - g_ww), g_wy = std::clamp(g_wy, 0.0f, ui::ScreenH() - g_wh);
    g_place = true, g_closing = false;
    g_open = true;
    ui::w::SetCapture(true);
}

bool IsOpen() { return g_open; }

void Finger(int type, int id, int x, int y) { cheatm::gui::Touch(type, id, (float)x, (float)y); }

void Draw() {
    if (!g_open) return;
    ui::w::BeginFrame();  // the mod's own taps are taken and dropped
    cheatm::images::NewFrame();
    TakeTyped();
    ReadFavourites();
    g_picked.clear();
    cheatm::gui::Frame(Build);
    ui::w::EndFrame();

    const bool blocked = !cheatm::Blocked().empty();
    for (const Entry& e : g_picked) {
        if (blocked) break;
        if (e.toggle >= 0)
            cheatm::Flip(e.toggle);
        else
            cheatm::Ask(e.act, e.value, e.x, e.y, e.z);
    }
    if (g_closing) Close();
}

}  // namespace coop::cheatmpage
