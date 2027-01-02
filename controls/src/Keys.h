// The keyboard and the mouse as the game's pad, laid out as the PC's Foot Controls and Vehicle Controls screens.
#pragma once
#include <cstdint>
#include <functional>
#include <string>

namespace keys {

using Hooker = std::function<bool(const char* symbol, void* hook, void** original)>;

// a binding is an Android key code, or one of these for the mouse
enum : int { LMB = 1001, RMB = 1002, MMB = 1003, WHEEL_UP = 1004, WHEEL_DOWN = 1005 };
constexpr int kSlots = 3;

void Install(const Hooker& hook, void* (*getPad)(int));
void Load(const std::string& path);  // the bindings' file (written with the PC's defaults if absent)

int Count(int page);  // page 0 on foot, 1 in a vehicle
const char* Title(int page, int action);
int Bound(int page, int action, int slot);        // 0: empty
void Bind(int page, int action, int code);        // into a free slot, else over the last one; 0 clears the row
void Defaults();
std::string Name(int code);                       // "LCTRL", "MS WHEEL UP"

void Set(int code, bool down);
void Buttons(int state);  // MotionEvent.getButtonState
void Wheel(float notches);
void Clear();
void Stick(int x, int y);     // the mouse as the car's stick (-128..128)
void Frame(bool inVehicle);  // once a frame, before the game's work
bool Aiming();
bool SkipPressed();          // Space or Enter went down this frame
int TakeRadio();             // +1 next station, -1 previous, 0 none
bool StationsAsked();        // the game asks the pad for the radio's buttons itself
void Asked(int& walk, int& drive, int& aim);

// the touch buttons the game asks about by number (CTouchInterface::WidgetIDs)
bool WidgetTouched(int id);
bool WidgetReleased(int id);
bool WidgetPressed(int id);  // CTouchInterface::IsJustPressed
// the key to write in a tip where the phone's text shows the button "widget_..."; empty if there is none
std::string TipKey(const std::string& widget, bool inVehicle);

}  // namespace keys
