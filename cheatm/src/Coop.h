#pragma once
// What libCheatMenu asks libcoop, when it is installed beside it. Without libcoop everything is allowed.
namespace coop_link {

bool Installed();
bool Slot(float rect[4]);  // where the button goes; false while the co-op button is not shown
bool CheatsAllowed();      // false: the host has turned cheat codes off

}  // namespace coop_link
