#pragma once
// The pictures of the original menu (its vehicles.txd, peds.txd, weapons.txd, clothes.txd), inside the library.
#include <string>

namespace coop::cheatm::images {

enum Set { VEHICLES, PEDS, WEAPONS, CLOTHES, SETS };

int Count(Set set);
int Id(Set set, int i);          // the model (vehicles, peds) or the weapon's type
int Category(Set set, int i);
int Categories(Set set);
std::string CategoryName(Set set, int c);
void* Texture(Set set, int i);   // an RwTexture, made at its first use; null until then
void* NeonTexture();  // render thread
void NewFrame();                 // only a few are made in one frame

}  // namespace coop::cheatm::images
