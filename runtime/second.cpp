// The second screen for Anno: Mutationem: no game state is mirrored, the Java side draws its own panel.
#include "second.h"
#include <atomic>
static std::atomic<bool> g_typing;
u64 second_proc(const char*, u64 real) { return real; }
std::string second_text() { return g_typing ? "typing 1\n" : ""; }
bool second_picture(const std::string&, const std::string&, int&, int&, std::vector<u32>&) { return false; }
bool second_typing() { return g_typing; }
void second_set_typing(bool on) { g_typing = on; }
