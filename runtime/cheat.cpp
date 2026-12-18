// Cheats for the start screen and the Android Back menu. They work at the same places of the game as the 3DM trainer for
// Anno: Mutationem (read from the trainer's file, never run): a few spots in the translated code ask here first (Recomp::hooks),
// only while their cheat is on. A spot is left out when the program at that address is not the expected one (another version).
#include "rt.h"
#include "../recomp/recomp.h"
#include <algorithm>
#include <atomic>
#include <cstring>
#include <string>
#include <vector>
enum { HP, AMMO, GAME_SPEED, COUNT };  // the numbers Cheats.java uses
static const int PERCENT = 1 << GAME_SPEED;  // 100 = unchanged
static std::atomic<int> g_val[COUNT];
static bool init = [] { for (int i = 0; i < COUNT; i++) g_val[i] = PERCENT >> i & 1 ? 100 : 0; return true; }();

// ---- spots in the program: module, address in it, the bytes that must be there
enum { H_HP, H_AMMO, H_SPEED, H_COUNT };
struct Spot { const char* mod; u32 rva; const char* bytes; int n; };
static const Spot SPOTS[H_COUNT] = {
  {"gameassembly.dll", 0xddecd3, "\x44\x0f\x2f\x48\x28\x0f\x82", 7},        // comiss xmm9,[rax+28h]: the player's health at +28h, the most at +20h
  {"gameassembly.dll", 0x9f6e39, "\x8b\x50\x10\x45\x33\xc0\x2b\xd6", 8},    // edx = bullets in the gun at rax+10h, before a shot takes some
  {"unityplayer.dll", 0x61d943, "\xf3\x0f\x10\x98\xfc\x00\x00\x00", 8},     // Unity's time scale at rax+0fch
};
alignas(64) static u32 g_on[64];  // read by translated code: one switch per spot
static u32 g_found;
static std::atomic<bool> g_speedBack;  // time scale has to go back to 1 once

static void update() {
  u32 on[H_COUNT] = {};
  on[H_HP] = g_val[HP] != 0;
  on[H_AMMO] = g_val[AMMO] != 0;
  on[H_SPEED] = g_val[GAME_SPEED] != 100 || g_speedBack;
  for (int i = 0; i < H_COUNT; i++) ((volatile u32*)g_on)[i] = g_found >> i & 1 ? on[i] : 0;
}
u32* cheat_flags() { return g_on; }

static bool findSpot(int i, const u8* code) { const Spot& s = SPOTS[i]; return !memcmp(code, s.bytes, s.n); }
void cheat_hooks(Recomp& r) {  // before the translation
  for (int i = 0; i < H_COUNT; i++)
    for (auto& m : r.mods) if (m.name == SPOTS[i].mod) {
      u32 a = m.rva + SPOTS[i].rva;
      if (a + SPOTS[i].n <= r.image.size() && findSpot(i, &r.image[a])) { r.hooks.push_back({a, (u32)i}); g_found |= 1u << i; }
      else rlog("cheats: spot %s+%x is different in this version of the game", SPOTS[i].mod, SPOTS[i].rva);
    }
  update();
}
void cheat_module(const std::string&, u64) { }
// PC test host, where the game runs natively: the spots of a module that just loaded, {address, number}
std::vector<std::pair<u64, u32>> cheat_native(const std::string& name, u64 base) {
  std::vector<std::pair<u64, u32>> o;
  for (int i = 0; i < H_COUNT; i++) if (name == SPOTS[i].mod) { if (findSpot(i, (const u8*)base + SPOTS[i].rva)) { o.push_back({base + SPOTS[i].rva, (u32)i}); g_found |= 1u << i; } else rlog("cheats: spot %s+%x is different", SPOTS[i].mod, SPOTS[i].rva); }
  update(); return o;
}

template <class T> static T& at(u64 a) { return *(T*)a; }
static bool usable(u64 a) { return a >= 0x10000 && a < (1ull << 48); }
enum { RAX_ = 0 };
void cheat_hook(Ctx* c, u32 id) {
  static std::atomic<int> seen[H_COUNT]; if (id < H_COUNT && !seen[id]++) rlog("cheats: spot %u reached", id);
  u64 a = c->gpr[RAX_]; if (!usable(a)) return;
  switch (id) {
  case H_HP: at<u32>(a + 0x28) = at<u32>(a + 0x20); break;
  case H_AMMO: at<u32>(a + 0x10) = 0x18; break;
  case H_SPEED: {
    float& f = at<float>(a + 0xfc); if (!(f > 0)) break;
    int v = g_val[GAME_SPEED]; if (v != 100) { static bool once; if (!once) { once = true; rlog("cheats: time scale %.2f -> %.2f", f, v / 100.f); } f = f * 0 + v / 100.f; }
    else if (g_speedBack.exchange(false)) { f = 1; update(); }
    break;
  }
  }
}

void cheat_set(int id, int v) {
  if (id < 0 || id >= COUNT) return;
  if (id == GAME_SPEED && v == 100 && g_val[id] != 100) g_speedBack = true;
  g_val[id] = v; update();
  rlog("cheat %d = %d", id, v);
}
int cheat_get(int id) { return id < 0 || id >= COUNT ? 0 : g_val[id].load(); }
void cheat_start(const char* s) {  // "number:value,number:value" from the start screen
  while (s && *s) { int id = atoi(s); const char* c = strchr(s, ':'); if (!c) break; cheat_set(id, atoi(c + 1)); s = strchr(c, ','); if (s) s++; }
}
std::string cheat_dump() { return ""; }
