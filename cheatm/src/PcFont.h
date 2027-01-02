#pragma once
// The PC Cheat Menu's own two fonts (resource/common/fonts of user-grinch/Cheat-Menu), put into the library at build time.
// Android draws their letters into one texture of the game's at the first use. Game thread, inside the frame's 2D.
#include <cstdint>
#include <string>

namespace coop::cheatm::pcfont {

enum Face { TEXT, TITLE, FACES };

bool Ready();  // false: the fonts could not be made, use the mod's usual text
// px: the line's height in pixels; align 0 left, 1 centre, 2 right. Latin letters only: others show as '?'
void Text(float x, float y, const std::string& text, float px, uint32_t argb, int align, Face face = TEXT);
float Width(const std::string& text, float px, Face face = TEXT);

}  // namespace coop::cheatm::pcfont
