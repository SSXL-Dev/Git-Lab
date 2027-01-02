#pragma once
// "Test All Features": each one run in turn, what came of it written to cheatmenu_test.log. Game thread.
#include <string>

namespace coop::cheattest {

void Start();
void Stop();
bool Running();
std::string Status();  // the line on the screen: the step now, or the end's count
void Update();

}  // namespace coop::cheattest
