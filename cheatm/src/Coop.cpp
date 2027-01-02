#include "Coop.h"

#include "shared/platform/elf/Elf.h"

namespace coop_link {

namespace {

struct Link {
    bool installed = false;
    bool (*slot)(float*) = nullptr;
    bool (*allowed)() = nullptr;
};

// looked up at first use: every mod is loaded by then
const Link& Get() {
    static const Link link = [] {
        Link l;
        coop::elf::Library lib;
        if (!coop::elf::Find("libcoop.so", lib)) return l;
        l.installed = true;
        l.slot = (bool (*)(float*))coop::elf::Symbol(lib, "coop_cheatm_slot");
        l.allowed = (bool (*)())coop::elf::Symbol(lib, "coop_cheats_allowed");
        return l;
    }();
    return link;
}

}  // namespace

bool Installed() { return Get().slot != nullptr; }
bool Slot(float rect[4]) { return Get().slot && Get().slot(rect); }
bool CheatsAllowed() { return !Get().allowed || Get().allowed(); }

}  // namespace coop_link
