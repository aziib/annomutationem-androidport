// What the second screen shows. Anno: Mutationem has no DS bottom screen, so this only reports a few facts (fps, typing).
#pragma once
#include "rt.h"
#include <string>
#include <vector>
u64 second_proc(const char* name, u64 real);  // exports asked by name: given back unchanged
std::string second_text();
bool second_picture(const std::string& bundles, const std::string& name, int& w, int& h, std::vector<u32>& px);
bool second_typing();
void second_set_typing(bool on);
u64 player_turn();                        // frame generation only (not used here)
bool player_where(u64 turn, float* at);
