#pragma once
// Dear ImGui (cheatm/imgui, the PC menu's library) drawn with the game's RenderWare 2D and fed with the touches.
#include "imgui.h"

namespace coop::cheatm::gui {

// Game thread, inside the HUD draw. Makes the context at the first call: the PC menu's style and its two fonts
// at the PC's sizes for this screen. False: it cannot draw (logged), the older window is used.
bool Init();
// One frame: the touches since the last one, NewFrame, build(), Render, drawn. Game thread.
void Frame(void (*build)());
void Touch(int type, int id, float x, float y);  // UI thread (type 2: down or moved, 1: up)
void Reset();  // the window opened: fingers and ImGui's input forgotten
bool Dragged();  // this finger slid the list: its lifting presses nothing
ImFont* TextFont();
ImFont* TitleFont();
// an RwTexture* of the game's (images::Texture) goes to ImGui::Image as it is: ImTextureID = the pointer

}  // namespace coop::cheatm::gui
