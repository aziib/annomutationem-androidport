// Anno: Mutationem specifics that the shared graphics layer asks for. Frame generation is not used in this port.
#include "framegen.h"
#include "rt.h"
#include <atomic>
#include <cstdlib>
#include <cstring>
std::atomic<int> g_fpsCap{60}, g_hz{60}, g_swapN{1};  // cap, the screen's refresh rate, screen refreshes per shown frame
int game_fps() { return g_fpsCap; }
bool fg_check(const std::string&) { return false; }
void fg_set(int, float, const std::string&) {}
int fg_cap(int fps) { return fps; }
bool fg_on() { return false; }
bool fg_frame(unsigned, int, int, const FgCam&, const std::function<void(unsigned)>&) { return false; }
void fg_pace() {}
bool player_where(u64, float*) { return false; }
u64 player_turn() { return 0; }
// "cap 60 up 1 far 1" from the start screen or the Back menu: frame rate cap, upscaler (0 off, 1 FSR, 2 SGSR), draw distance (0 far, 1 medium, 2 near)
void up_set(int m); void up_adjust(int gamma, int hdr); static int g_gam = 100, g_hdrOn = 1; extern std::atomic<int> g_far;
void game_options(const char* s) {
  for (const char* p = s; p && *p;) {
    while (*p == ' ') p++; const char* k = p; while (*p && *p != ' ') p++; size_t n = (size_t)(p - k); while (*p == ' ') p++; int v = atoi(p); while (*p && *p != ' ') p++;
    if (n == 3 && !strncmp(k, "cap", 3)) g_fpsCap = v >= 20 && v <= 240 ? v : 60;
    else if (n == 2 && !strncmp(k, "hz", 2)) { if (v >= 30 && v <= 240) g_hz = v; }
    else if (n == 2 && !strncmp(k, "up", 2)) up_set(v);
    else if (n == 3 && !strncmp(k, "gam", 3)) up_adjust(g_gam = v, g_hdrOn);
    else if (n == 3 && !strncmp(k, "hdr", 3)) up_adjust(g_gam, g_hdrOn = v);
    else if (n == 3 && !strncmp(k, "far", 3)) g_far = v < 0 ? 0 : v > 2 ? 2 : v;
  }
  int cap = g_fpsCap, hz = g_hz; g_swapN = cap < hz && hz % cap == 0 ? hz / cap : 1;  // an even share of the screen's refreshes is the smoothest cap
  rlog("options: %s (screen %d Hz, every %d. refresh)", s ? s : "", hz, (int)g_swapN);
}
