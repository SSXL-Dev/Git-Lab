#pragma once
// The Cheat-M window, opened by the button at the top of the screen. Drawn inside CHud::Draw.
namespace coop::cheatmpage {

void Open();
void Draw();
bool IsOpen();
void Finger(int type, int id, int x, int y);  // Android's UI thread: moves, sizes, slides

}  // namespace coop::cheatmpage
